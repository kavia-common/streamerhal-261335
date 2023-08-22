/*
* Copyright 2020 Comcast Cable Communications Management, LLC
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
*     http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*
* SPDX-License-Identifier: Apache-2.0
*/

#include "xaudioapi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <sys/signal.h>
#include <sys/time.h>
#include <thread>
#include <alsa/asoundlib.h>
#ifdef S5L
#include "new_aac_audio_dec.h"
#include "new_aac_audio_enc.h"
#else
#include "aac_audio_dec.h"
#include "aac_audio_enc.h"
#endif
#include "logger.h"
#include "g711.h"

#include "telemetry_busmessage_sender.h"

#ifndef USE_ALSA_G711_DECODE
#define USE_ALSA_G711_DECODE 0
#endif
#ifndef SPAWN_PLAYBACK_THREAD
#define SPAWN_PLAYBACK_THREAD 0
#endif

#include <memory>
#include <mutex>
#include <condition_variable>
#include <atomic>
class AudioCodec;
class AudioDevice;

bool g_debug_enabled = false;
#ifdef XCAM2
int16_t amp_counter = 0;
#endif

struct rdkc_xaudio_
{
  rdkc_xaOpenMode mode;

  rdkc_xaConfig config;

  AudioCodec* codec;

  AudioDevice* device;

  int16_t* pcm_buffer;
  size_t pcm_buffer_size;

  std::thread* capture_thread;
  std::mutex playbackMutex_;
  FILE* dump_file;
};

const char* getAmbaDecStatusMessage(s32 code)
{
  switch(code)
  {
    case AAC_DECODE_OK: return "OK";
    case AAC_DECODE_UNSUPPORTED_FORMAT: return "AAC_DECODE_UNSUPPORTED_FORMAT";
    case AAC_DECODE_DECODE_FRAME_ERROR: return "AAC_DECODE_DECODE_FRAME_ERROR";
    case AAC_DECODE_CRC_CHECK_ERROR: return "AAC_DECODE_CRC_CHECK_ERROR";
    case AAC_DECODE_INVALID_CODE_BOOK: return "AAC_DECODE_INVALID_CODE_BOOK";
    case AAC_DECODE_UNSUPPORTED_WINOW_SHAPE: return "AAC_DECODE_UNSUPPORTED_WINOW_SHAPE";
    case AAC_DECODE_PREDICTION_NOT_SUPPORTED_IN_LC_AAC: return "AAC_DECODE_PREDICTION_NOT_SUPPORTED_IN_LC_AAC";
    case AAC_DECODE_UNIMPLEMENTED_CCE: return "AAC_DECODE_UNIMPLEMENTED_CCE";
    case AAC_DECODE_UNIMPLEMENTED_GAIN_CONTROL_DATA: return "AAC_DECODE_UNIMPLEMENTED_GAIN_CONTROL_DATA";
    case AAC_DECODE_UNIMPLEMENTED_EP_SPECIFIC_CONFIG_PARSE: return "AAC_DECODE_UNIMPLEMENTED_EP_SPECIFIC_CONFIG_PARSE";
    case AAC_DECODE_UNIMPLEMENTED_CELP_SPECIFIC_CONFIG_PARSE: return "AAC_DECODE_UNIMPLEMENTED_CELP_SPECIFIC_CONFIG_PARSE";
    case AAC_DECODE_UNIMPLEMENTED_HVXC_SPECIFIC_CONFIG_PARSE: return "AAC_DECODE_UNIMPLEMENTED_HVXC_SPECIFIC_CONFIG_PARSE";
    case AAC_DECODE_OVERWRITE_BITS_IN_INPUT_BUFFER: return "AAC_DECODE_OVERWRITE_BITS_IN_INPUT_BUFFER";
    case AAC_DECODE_CANNOT_REACH_BUFFER_FULLNESS: return "AAC_DECODE_CANNOT_REACH_BUFFER_FULLNESS";
    case AAC_DECODE_TNS_RANGE_ERROR: return "AAC_DECODE_TNS_RANGE_ERROR";
    default: return "UNKNOWN";
  };
  return "UNKNOWN";
}

const char* getAmbaEncStatusMessage(s32 code)
{
  switch(code)
  {
    case AAC_ENCODE_OK: return "ENCODE_OK";
    case AAC_ENCODE_INVALID_POINTER: return "ENCODE_INVALID_POINTER";
    case AAC_ENCODE_FAILED: return "ENCODE_FAILED";
    case AAC_ENCODE_UNSUPPORTED_SAMPLE_RATE: return "ENCODE_UNSUPPORTED_SAMPLE_RATE";
    case AAC_ENCODE_UNSUPPORTED_CH_CFG: return "ENCODE_UNSUPPORTED_CH_CFG";
    case AAC_ENCODE_UNSUPPORTED_BIT_RATE: return "ENCODE_UNSUPPORTED_BIT_RATE";
    case AAC_ENCODE_UNSUPPORTED_MODE: return "ENCODE_UNSUPPORTED_MODE";
    default: return "UNKNOWN";
  };
  return "UNKNOWN";
}

//covert from 32 bit pcm to 16 bit pcm
static void fc32ito16i(s32 *bufin, s16 *bufout, s32 ch, s32 proc_size)
{
	s32 i, j;
	s32 *bufin_ptr;
	s16 *bufout_ptr;

	bufin_ptr = bufin;
	bufout_ptr = bufout;
	for (i = 0; i < proc_size; i++) {
		for(j = 0; j < ch; j++) {
			*bufout_ptr = (*bufin_ptr) >> 16;
			bufin_ptr++;
			bufout_ptr++;
		}
	}
}

/*
* Uses code from https://github.com/embeddedartistry/embedded-resources which is
* licensed under the CC0 1.0 Universal License
*/
class RingBuffer {
public:
	explicit RingBuffer(uint32_t size) :
		buf_(new uint8_t[size]),
		max_size_(size)
	{

	}

	~RingBuffer()
	{
		LOG_DEBUG("~RingBuffer called");		
		if(buf_)
		{
			delete[] buf_;
			buf_= NULL;
		}
	}

	void put(uint8_t item)
	{
		//std::lock_guard<std::mutex> lock(mutex_);

		buf_[head_] = item;

		if(full_)
		{
			tail_ = (tail_ + 1) % max_size_;
		}

		head_ = (head_ + 1) % max_size_;

		full_ = head_ == tail_;
	}
	
	void put(uint8_t* data,uint32_t size)
	{
		std::lock_guard<std::mutex> lock(mutex_);
		
		for(int i=0; i< size ;i++)
		{
			put(data[i]);
		}
	}
	
     	int get(uint8_t* data,uint32_t size)
        {
                std::lock_guard<std::mutex> lock(mutex_);

                if(empty())
                {
                        return uint8_t();
                }
                int noOfBytes = 0;
		
		while(!empty())
		{
			if(noOfBytes >= size )
			{
				break;
			}
			data[noOfBytes] = get();
			noOfBytes++;
		}
                return noOfBytes;
        }

	uint8_t get()
	{
	//	std::lock_guard<std::mutex> lock(mutex_);

		if(empty())
		{
			return uint8_t();
		}

		//Read data and advance the tail (we now have a free space)
		auto val = buf_[tail_];
		full_ = false;
		tail_ = (tail_ + 1) % max_size_;

		return val;
	}

	void reset()
	{
		std::lock_guard<std::mutex> lock(mutex_);
		head_ = tail_;
		full_ = false;
	}

	bool empty() const
	{
		//if head and tail are equal, we are empty
		return (!full_ && (head_ == tail_));
	}

	bool full() const
	{
		//If tail is ahead the head by 1, we are full
		return full_;
	}

	uint32_t capacity() const
	{
		return max_size_;
	}

	uint32_t size() const
	{
		uint32_t size = max_size_;

		if(!full_)
		{
			if(head_ >= tail_)
			{
				size = head_ - tail_;
			}
			else
			{
				size = max_size_ + head_ - tail_;
			}
		}

		return size;
	}
private:
	std::mutex mutex_;
	uint8_t *buf_;
	uint32_t head_ = 0;
	uint32_t tail_ = 0;
	const uint32_t max_size_;
	bool full_ = 0;
};

class AudioCodec
{
public:
  AudioCodec(rdkc_xaudio_* p) : pxa(p)
  {
  }

  virtual ~AudioCodec()
  {
  }

  virtual void open() = 0;

  virtual void close() = 0;

  virtual size_t decode(uint8_t* input_buffer, size_t input_size, 
                        int16_t* output_buffer, size_t output_size) = 0;

  virtual size_t encode(int16_t* input_buffer, size_t input_size, 
                        uint8_t* output_buffer, size_t output_size) = 0;

protected:

  rdkc_xaudio_* pxa;

};

class AACCodec : public AudioCodec
{
public:
  AACCodec(rdkc_xaudio_* p) : AudioCodec(p)
  {
    memset(&au_confdec, 0, sizeof(au_aacdec_config_t));
    memset(&au_confenc, 0, sizeof(au_aacenc_config_t));
  }

  ~AACCodec()
  {
    close();
  }

  void open()
  {
    if(pxa->mode == rdkc_xaOpenMode_Playback)
    {
      memset(&au_confdec, 0, sizeof(au_aacdec_config_t));

      au_confdec.bsFormat              = pxa->config.format;
      au_confdec.outNumCh              = pxa->config.channel_count;
      au_confdec.codec_lib_mem_size    = aacdec_get_mem_size(6);
      au_confdec.codec_lib_mem_addr    = (u32*)malloc(au_confdec.codec_lib_mem_size);

      aacdec_setup(&au_confdec);
      if(au_confdec.ErrorStatus)
      {
        LOG_ERROR("aacdec_setup failed error=(%d) %s", au_confdec.ErrorStatus, getAmbaDecStatusMessage(au_confdec.ErrorStatus));
      }

      aacdec_open(&au_confdec);
      if(au_confdec.ErrorStatus)
      {
        LOG_ERROR("aacdec_open failed error=(%d) %s", au_confdec.ErrorStatus, getAmbaDecStatusMessage(au_confdec.ErrorStatus));
      }
    }
    else
    {
      memset(&au_confenc, 0, sizeof(au_aacenc_config_t));
      au_confenc.enc_mode              = AACPLAIN;// 0: AAC; 1: AAC_PLUS; 3: AACPLUS_PS;
      au_confenc.sample_freq           = 16000;//pxa->config.sample_rate;
      au_confenc.coreSampleRate        = 48000;
      au_confenc.Src_numCh             = 1;//this is the source/microphone which on the cams is mono
      au_confenc.tns                   = 1;
      if(pxa->config.format == rdkc_xaAACFormat_ADTS)
        au_confenc.ffType              = 't';
      else if(pxa->config.format == rdkc_xaAACFormat_ADIF)
        au_confenc.ffType              = 'a';
      else if(pxa->config.format == rdkc_xaAACFormat_LOAS)
        au_confenc.ffType              = 'l';
      else if(pxa->config.format == rdkc_xaAACFormat_RAW)
        au_confenc.ffType              = 'r';
      else
        au_confenc.ffType              = 't';
      if(pxa->config.sample_rate == 8000) {
        au_confenc.sample_freq         = pxa->config.sample_rate;
        au_confenc.bitRate             = 12000; //With Hydra for sample rate 8Khz, 12000 was bitRate. Using the same value for xstreamer
      }
      else{
        au_confenc.bitRate             = 64000;//128000; // AAC: 128000; AAC_PLUS: 64000; AACPLUS_PS: 40000;
      }
      LOG_DEBUG("RDKC-XS sample_rate = %d", pxa->config.sample_rate);
      au_confenc.quantizerQuality      = 2; //0=low, 1=high, 2=highest
#if 0
      au_confenc.original_copy = 0;
      au_confenc.copyright_identification_bit = 0;
      au_confenc.copyright_identification_start = 0;
      au_confenc.perceptual_mode = AAC_ENCODE_NORMAL;
      au_confenc.channelMode = 0;
      au_confenc.sendSbrHeader = 0;
#endif
      au_confenc.codec_lib_mem_size    = aacenc_get_mem_size(au_confenc.Src_numCh, au_confenc.sample_freq, au_confenc.bitRate, au_confenc.enc_mode);
      au_confenc.codec_lib_mem_adr     = (u32 *)malloc(au_confenc.codec_lib_mem_size);


      aacenc_setup(&au_confenc);
      if(au_confenc.ErrorStatus != AAC_ENCODE_OK)
      {
        LOG_ERROR("aacenc_setup failed error=(%d) %s", au_confenc.ErrorStatus, getAmbaEncStatusMessage(au_confenc.ErrorStatus));
      }

      aacenc_open(&au_confenc);
      if(au_confenc.ErrorStatus != AAC_ENCODE_OK)
      {
        LOG_ERROR("aacenc_open failed error=(%d) %s", au_confenc.ErrorStatus, getAmbaEncStatusMessage(au_confenc.ErrorStatus));
      }
      LOG_INFO("aac encoder settings: \tmode(%d), sfreq(%d), coresfreq(%d), bitrate(%d), srcch(%d), quality(%d), bitrate(%d)\n",
                   au_confenc.enc_mode, 
                   au_confenc.sample_freq,
                   au_confenc.coreSampleRate,
                   au_confenc.bitRate,
                   au_confenc.Src_numCh,
                   au_confenc.quantizerQuality,
       au_confenc.bitRate);

    }
  }

  void close()
  {
    //aacdec_close(); //TODO this is in header file but not in sample code -- is this needed ???
    if (au_confenc.codec_lib_mem_adr)
      free(au_confenc.codec_lib_mem_adr);
    if (au_confdec.codec_lib_mem_addr)
      free(au_confdec.codec_lib_mem_addr);
  }

  size_t decode(uint8_t* input_buffer, size_t input_size, int16_t* output_buffer, size_t output_size)
  {
    int output_index = 0;
    //s32 output_buf[sizeof(s32)*2*SAMPLES_PER_FRAME];
    s32 output_buf[sizeof(s32)*2*4096];
    u32 interBufSize = 0;

	  au_confdec.dec_rptr = input_buf;
	  au_confdec.dec_wptr = output_buf;

    if(INPUT_BUF_SIZE - interBufSize > input_size)
    {
      memcpy(au_confdec.dec_rptr + interBufSize, input_buffer, input_size);
      interBufSize += input_size;
    }
    else
    {
      LOG_WARN("Unexpected not enough space");
      return 0;
    }

    do
    {
	    aacdec_decode(&au_confdec);

      if(au_confdec.consumedByte > 0 && !au_confdec.ErrorStatus)
      {
        au_confdec.dec_rptr = input_buf;

        if (interBufSize >= au_confdec.consumedByte)
        {
          interBufSize -= au_confdec.consumedByte;
        }
        else
        {
          interBufSize = 0;
        }

		    memmove(au_confdec.dec_rptr, 
                au_confdec.dec_rptr + au_confdec.consumedByte, 
                interBufSize);

		    au_confdec.consumedByte = 0;

        fc32ito16i(au_confdec.dec_wptr,
                   &output_buffer[output_index],
                   au_confdec.outNumCh,
                   au_confdec.frameSize);
        //Note that when tested:
        // SAMPLES_PER_FRAME = 4096
        //  au_confdec.frameSize = 1024
        output_index += au_confdec.outNumCh * au_confdec.frameSize;

        if(output_index >= (int)output_size && !au_confdec.ErrorStatus)
        {
          LOG_WARN("output_buffer too small");
        }
      }

    } while(!au_confdec.ErrorStatus && output_index < (int)output_size);

    return output_index / au_confdec.outNumCh;
  }

  size_t encode(int16_t* input_buffer, size_t input_size, 
                uint8_t* output_buffer, size_t output_size)
  {
    (void)output_size;
    //i need to take batch_size number of frames and since a frame is 2 bytes(int16_t), this will be batch_size*2 bytes
    size_t batch_size = 1024 * au_confenc.sample_freq * au_confenc.Src_numCh/au_confenc.coreSampleRate;
    size_t encoded_bytes = 0;
    LOG_DEBUG("encode input_size=%lu, batch_size=%lu nBitsInRawDataBlock=%d", input_size, batch_size, au_confenc.nBitsInRawDataBlock);
    for(size_t batch = 0; batch < input_size / batch_size; ++batch)//TODO -- we pray that input_size is equally divisible by batch_size
    {
//    LOG_WARN("%d: au_confenc.nBitsInRawDataBlock=%d", (int)batch, au_confenc.nBitsInRawDataBlock);
		  au_confenc.enc_rptr = (s32*)(input_buffer + batch * batch_size);
		  au_confenc.enc_wptr = output_buffer + encoded_bytes;
      aacenc_encode(&au_confenc);
      encoded_bytes += ((au_confenc.nBitsInRawDataBlock + 7) >> 3);
    }
    LOG_DEBUG("encoded_bytes = %lu", encoded_bytes);
    return encoded_bytes;
  }
private:

  static const int SHARED_BUF_SIZE = 25000;
  static const int INPUT_BUF_SIZE = 16384;

  u32 shared_buf[SHARED_BUF_SIZE];
  u8 input_buf[INPUT_BUF_SIZE];

  au_aacdec_config_t au_confdec;
  au_aacenc_config_t au_confenc;
};


class G711Codec : public AudioCodec
{
public:
  G711Codec(rdkc_xaudio_* p) : AudioCodec(p)
  {
  }

  ~G711Codec()
  {
    close();
  }

  void open()
  {
  }

  void close()
  {
  }

  size_t decode(uint8_t* input_buffer, size_t input_size, 
                int16_t* output_buffer, size_t output_size)
  {
    if(input_size > output_size)
    { 
      LOG_ERROR("g711 input buffer too small");
      exit(0);
    }

    for(size_t i = 0; i < input_size; ++i)
    {         
      output_buffer[i] = ulaw_to_linear(input_buffer[i]);
    }

    return input_size / pxa->config.channel_count;
  }

  size_t encode(int16_t* input_buffer, size_t input_size, 
                uint8_t* output_buffer, size_t output_size)
  {
    if(input_size > output_size)
    { 
      LOG_ERROR("g711 input buffer too small");
      exit(0);
    }

    for(size_t i = 0; i < input_size; ++i)
    {         
      output_buffer[i] = linear_to_ulaw(input_buffer[i]);
    }

    return input_size / pxa->config.channel_count;
  }
};


class AudioDevice
{
public:
  AudioDevice(rdkc_xaudio_* p) : pxa(p)
  {
  }

  virtual ~AudioDevice()
  {
  }

  virtual void open() = 0;

  virtual void close() = 0;

  virtual void write(uint8_t* pcm_buffer, size_t num_frames) = 0;

  virtual void read(uint8_t* pcm_buffer, size_t num_frames) = 0;
  
  virtual int  xrun(snd_pcm_stream_t pcm_stream) = 0;
#if SPAWN_PLAYBACK_THREAD
  virtual bool isPlaying() =0;
  virtual bool waitForPlayBackNotif() =0;
  virtual void signalPlayback(bool status) =0;
  virtual void playback()=0;
  virtual void stopPlayback()=0;
  virtual void put(uint8_t* pcm_buffer, size_t num_frames) =0;
#endif
protected:

  rdkc_xaudio_* pxa;

};

#define ALSA_CHK_1(FUNC) \
  if ((err = FUNC) < 0) { \
    LOG_ERROR("%s: %s", #FUNC, snd_strerror(err)); \
    exit(1); \
  } else { \
    LOG_INFO("%s: ok", #FUNC); \
  }

class AlsaDevice : public AudioDevice
{
public:
  AlsaDevice(rdkc_xaudio_* p) : AudioDevice(p), pcm(NULL)
  {
#if SPAWN_PLAYBACK_THREAD
    ring = NULL;
    if(pxa->mode == rdkc_xaOpenMode_Playback)
    {
	playing = false;
        m_termFlag = false;
        ring = new RingBuffer(1024*128);
        std::thread playbackThread([this] {playback();});
        auto handle = playbackThread.native_handle();
        pthread_setname_np(handle,"PlaybackThread");
        playbackThread.detach();
    }
#endif
  }

  ~AlsaDevice()
  {
    close();
  }

  void open()
  {
    int err;
    snd_pcm_hw_params_t* params;
    snd_pcm_sw_params_t *swparams;
    snd_pcm_uframes_t start_threshold;
    snd_pcm_uframes_t buffer_size;
    snd_pcm_uframes_t chunk_size = 0;
    format=SND_PCM_FORMAT_S16_LE;

    if(pxa->mode == rdkc_xaOpenMode_Playback)
    {
      channel_count = pxa->config.channel_count;
      sample_rate = pxa->config.sample_rate;
    }
    else
    {
      channel_count = 1;
      sample_rate = 22050;//16000;
      sample_rate = pxa->config.sample_rate;
    }

    if(pxa->config.period_size == 0)
    {
      period_size = 1024; //1024 working good so far

    }
    else
    {
      period_size = pxa->config.period_size;
    }

    //TODO support SND_PCM_NONBLOCK | SND_PCM_ASYNC
    if(pxa->mode == rdkc_xaOpenMode_Playback)
    {
      ALSA_CHK_1( snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) );
    }
    else
    {
      ALSA_CHK_1( snd_pcm_open(&pcm, "mixin", SND_PCM_STREAM_CAPTURE, 0) );
    }

    ALSA_CHK_1( snd_pcm_hw_params_malloc(&params) );
    snd_pcm_sw_params_malloc(&swparams);
    ALSA_CHK_1( snd_pcm_hw_params_any(pcm, params) );
#if USE_ALSA_G711_DECODE
    if(pxa->config.codec == rdkx_xaAudoCodec_G711)
    {
      frame_size = 1;
      if(pxa->config.format == rdkc_xaG711Format_ALAW)
      {
        ALSA_CHK_1( snd_pcm_hw_params_set_format(pcm, params, SND_PCM_FORMAT_A_LAW) );
	format=SND_PCM_FORMAT_A_LAW;
      }
      else if(pxa->config.format == rdkc_xaG711Format_ULAW)
      {
        ALSA_CHK_1( snd_pcm_hw_params_set_format(pcm, params, SND_PCM_FORMAT_MU_LAW) );
	format=SND_PCM_FORMAT_MU_LAW;
      }
      else if(pxa->config.format == rdkc_xaG711Format_S16_LE)
      {
        ALSA_CHK_1( snd_pcm_hw_params_set_format(pcm, params, SND_PCM_FORMAT_S16_LE) );
	format=SND_PCM_FORMAT_S16_LE;
      }
      else
      {
        LOG_ERROR("unexpected g711 format %d", pxa->config.format);
      }
    }
    else
#endif
    {
      ALSA_CHK_1( snd_pcm_hw_params_set_format(pcm, params, format) );
      frame_size = 2;
    }

    ALSA_CHK_1( snd_pcm_hw_params_set_access(pcm, params, SND_PCM_ACCESS_RW_INTERLEAVED) );
    ALSA_CHK_1( snd_pcm_hw_params_set_period_size_near(pcm, params, &period_size, 0) );
    ALSA_CHK_1( snd_pcm_hw_params_set_rate_near(pcm, params, &sample_rate, 0));
    ALSA_CHK_1( snd_pcm_hw_params_set_channels(pcm, params, channel_count) );
    ALSA_CHK_1( snd_pcm_hw_params(pcm, params) );

    snd_pcm_hw_params_get_period_size(params, &period_size, 0);
    snd_pcm_hw_params_get_buffer_size(params, &buffer_size);
    ALSA_CHK_1(snd_pcm_sw_params_current(pcm, swparams));
    ALSA_CHK_1(snd_pcm_sw_params_set_avail_min(pcm, swparams, period_size));
    if(pxa->mode == rdkc_xaOpenMode_Playback)
	start_threshold = (buffer_size / period_size) * period_size;
    else
       start_threshold = 1;
    ALSA_CHK_1(snd_pcm_sw_params_set_start_threshold(pcm, swparams, start_threshold));

    ALSA_CHK_1(snd_pcm_sw_params_set_stop_threshold(pcm, swparams, buffer_size));
    bits_per_sample = snd_pcm_format_physical_width(format);
    bits_per_frame = bits_per_sample * channel_count;

    ALSA_CHK_1( snd_pcm_prepare(pcm) );
    snd_pcm_hw_params_free(params);
    snd_pcm_sw_params_free(swparams);
    LOG_INFO("alsa configured with format=%s period_size=%lu buffer_size=%lu bits_per_sample=%lu bits_per_frame=%lu sample_rate=%u. pcm_handler=0x%x",snd_pcm_format_name(format),period_size, buffer_size,bits_per_sample,bits_per_frame,sample_rate, pcm);
  }

  void close()
  {
    int err;
#if SPAWN_PLAYBACK_THREAD
    playing = false;
    if(ring)
    {
	delete ring;
	ring = NULL;
    }
#endif
    if(pcm)
    {
      //snd_pcm_drain(pcm);TODO
      ALSA_CHK_1( snd_pcm_close(pcm) );
      LOG_INFO("alsa closed for pcm_handler=0x%x", pcm);
      pcm = NULL;
    }
  }

  void write(uint8_t* pcm_buffer, size_t num_frames)
  {
      int frames = num_frames;
      if(!pcm)
      {
        LOG_ERROR("Invalid alsa handle!!");
        return;
      }

      #if SPAWN_PLAYBACK_THREAD
      std::lock_guard<std::mutex> lock(pxa->playbackMutex_);

      if (frames < period_size) {
        LOG_DEBUG("No of frame %d is less than period_size %d", frames,period_size);
	snd_pcm_format_set_silence(format, pcm_buffer + frames * bits_per_frame / 8, (period_size - frames) * 1);
	frames = period_size;
      }

      #endif

      while(frames > 0)
      {
        snd_pcm_sframes_t  ret = snd_pcm_writei(pcm, pcm_buffer, frames);

	if (ret == -EAGAIN || (ret >= 0 && ret < frames))
	{
		snd_pcm_wait(pcm, 1000);
	}
	else if (ret == -EPIPE)
	{
		LOG_DEBUG("write error[-EPIPE]: %s\n", snd_strerror(ret));
        	xrun(SND_PCM_STREAM_PLAYBACK);
        }
      	else if(ret < 0)
      	{
		LOG_DEBUG("write error: %s\n", snd_strerror(ret));

        	if(ret == -EIO)
		{
            		LOG_ERROR("-EIO error!\n");
		}
        	else if(ret == -EINVAL)
		{
            		LOG_ERROR("-EINVAL error!\n");
		}
        	else
		{
        		LOG_WARN("snd_pcm_writei error %lu so recovering", ret);
        		snd_pcm_recover(pcm, ret, 0);
		}
		break;
      	}

	if (ret > 0)
	{
                        frames -= ret;
                        pcm_buffer += ret * bits_per_frame / 8;
        }
      }
  }

  void read(uint8_t* pcm_buffer, size_t num_frames)
  {
    int remaining = num_frames % period_size;
    int num_batches = num_frames / period_size;
    LOG_DEBUG("read frames=%d period=%lu batches=%d remaining=%d channels=%u framesz=%u", num_frames, period_size, num_batches, remaining, channel_count, frame_size);

    for(int batch = 0; batch < num_batches; ++batch)
    {
      int offset = (batch * period_size) * channel_count * frame_size;
      int frames = period_size;

      snd_pcm_sframes_t ret = snd_pcm_readi(pcm, pcm_buffer + offset, frames);
      if(ret < 0)//error case
      {
          LOG_WARN("snd_pcm_readi error %lu so recovering", ret);
          t2_event_d("XS_ERR_PCMRead", 1);
          snd_pcm_recover(pcm, ret, 0);
      }
      else if (ret != static_cast<snd_pcm_sframes_t>(frames))
      {
        LOG_ERROR("snd_pcm_readi frame count %lu does not match %d", ret, frames);
      }
    }
  }

  /* retrieve pcm state and trigger recovery if needed */
  int xrun(snd_pcm_stream_t pcm_stream)
  {
	int retVal = 0;
        snd_pcm_status_t *status;
        int ret;

        snd_pcm_status_alloca(&status);
        if ((ret = snd_pcm_status(pcm, status))<0) {
                LOG_ERROR("status error: %s\n", snd_strerror(ret));
		return retVal;
        }
        if (snd_pcm_status_get_state(status) == SND_PCM_STATE_XRUN) {
                struct timeval current, delta, timestamp;
                gettimeofday(&current, 0);
                snd_pcm_status_get_trigger_tstamp(status, &timestamp);
                timersub(&current, &timestamp, &delta);
		#ifdef DEBUG
                if (pcm_stream == SND_PCM_STREAM_PLAYBACK) {
                        fprintf(stderr, "underrun (around %f milli seconds long)\n",
                            delta.tv_sec * 1000 + diff.tv_usec / 1000.0);

                }
                else {
                        fprintf(stderr, "overrun (around %f milli seconds long)\n",
                            delta.tv_sec * 1000 + diff.tv_usec / 1000.0);
                }
		#endif
                if ((ret = snd_pcm_prepare(pcm))<0) {
                        LOG_ERROR("xrun: pcm prepare error: %s\n", snd_strerror(ret));
			return retVal;
                }
		retVal = 1;
                return retVal;         /* data should be received one more time */
        } if (snd_pcm_status_get_state(status) == SND_PCM_STATE_DRAINING) {
                LOG_INFO("draining!!!\n");
                if (pcm_stream == SND_PCM_STREAM_CAPTURE) {
                        fprintf(stderr, "capture pcm stream format changed, triggering recover...\n");
                        if ((ret = snd_pcm_prepare(pcm))<0) {
                                LOG_ERROR("xrun(DRAINING): pcm prepare error: %s", snd_strerror(ret));
                                return retVal;
                        }
			retVal=1;
                        return retVal;
                }
        }

        return retVal;
  }
#if SPAWN_PLAYBACK_THREAD
  bool isPlaying()
  {
	return playing;
  }

  void put(uint8_t* pcm_buffer, size_t num_frames)
  {
	ring->put(pcm_buffer,num_frames);
  }

  bool waitForPlayBackNotif()
  {
    bool status = false;
    {
        std::unique_lock<std::mutex> lock(playbackMutex);
        m_cv.wait(lock, [this] {return (playing == true) || (m_termFlag == true);});

        if(playing) {
            LOG_INFO("Got the playback notification");
            status = playing;
        }
	if(m_termFlag){
		LOG_INFO("Got the playback thread termination notification");
	}
        lock.unlock();
    }
    return status;
  }

  void signalPlayback(bool status)
  {

    {
        std::unique_lock<std::mutex> lock(playbackMutex);
        playing = status;
        lock.unlock();
    }

    m_cv.notify_one();
    return ;
  }


  void playback()
  {
    LOG_INFO("PlayBackThread::Waiting for playback notification");
    waitForPlayBackNotif();
    LOG_INFO("PlayBackThread::Got the playback notification");

    while(!m_termFlag)
    {
        if(ring == NULL)
        {
           LOG_INFO("PlayBackThread::exiting");
           break;
        }
#if 0
        if(pxa->ring->empty())
        {
           LOG_DEBUG("PlayBackThread::ring buffer is empty");
           usleep(100);
           continue;
        }
#endif
        uint8_t buffer[period_size];
	int bytesRead = ring->get(buffer,period_size);
        write(buffer, bytesRead);
        /*Reverting back the below changes(i.e) bytesRead to period_size
         as of now for 2-way audio feature issue since
         it's causing gun noise on starting and closing the xaudio*/
        //write(buffer, period_size);
   }
   LOG_INFO("PlayBackThread::Done with the playback");
   return;
 }

 void stopPlayback()
 {
   LOG_INFO("Sending signal to stop playback thread!");
   m_termFlag = true;
   signalPlayback(false);
   playing = false;
 }
#endif

private:
  snd_pcm_t* pcm;
  snd_pcm_uframes_t period_size;
  snd_pcm_format_t format;
  unsigned int channel_count;
  unsigned int sample_rate;
  unsigned int frame_size;
  unsigned int bits_per_sample;
  unsigned int bits_per_frame;
#if SPAWN_PLAYBACK_THREAD
  std::atomic<bool> playing;
  std::atomic<bool> m_termFlag;
  std::mutex playbackMutex;
  std::condition_variable m_cv;
  RingBuffer *ring;
#endif
};

void capture_thread_func(rdkc_xaudio_* pxa)
{
  (void)pxa;
}

rdkc_xaudio_* xaudio_open(rdkc_xaConfig* config, rdkc_xaOpenMode mode)
{
  if(g_debug_enabled)
  {
    rdkc_logger_init("LOG.RDK.XAUDIO", false, RDK_LOG_DEBUG, true);
  }
  else
  {
    rdkc_logger_init("LOG.RDK.XAUDIO");
  }

  rdkc_xaudio_* pxa = new rdkc_xaudio_;
  
  memset(pxa, 0, sizeof(rdkc_xaudio_));

  memcpy(&pxa->config, config, sizeof(rdkc_xaConfig));

  pxa->mode = mode;

  if(pxa->config.codec == rdkx_xaAudoCodec_AAC)
  {
    pxa->codec = new AACCodec(pxa);
    pxa->codec->open();
  }
#if !USE_ALSA_G711_DECODE
  else if(pxa->config.codec == rdkx_xaAudoCodec_G711)
  {
    pxa->codec = new G711Codec(pxa);
    pxa->codec->open();
  }
#endif
  else
  {
      LOG_INFO("No codec set in config,means PCM is requested");
  }

  pxa->device = new AlsaDevice(pxa);

  if(mode == rdkc_xaOpenMode_Capture)
  {
	pxa->pcm_buffer = new int16_t[pxa->pcm_buffer_size = 1024*128];//TODO better estimate what we really need	
  }
  else
  {
#ifdef XCAM2
    amp_counter++;
    LOG_INFO("Turning on the camera amplifier. mode %d amp_counter %d", mode, amp_counter);
    system("zl38063_test 2 0x02DA 0x0008");
#endif
#if !SPAWN_PLAYBACK_THREAD
  	pxa->pcm_buffer = new int16_t[pxa->pcm_buffer_size = 1024*128];//TODO better estimate what we really need
#endif
  }
  pxa->device->open();

  if(mode == rdkc_xaOpenMode_Capture)
  {
    //pxa->capture_thread = new std::thread(capture_thread_func, pxa);
  }

  if(pxa->config.dump_file[0])
  {
    pxa->dump_file = fopen(pxa->config.dump_file, "w+b");

    if(!pxa->dump_file)
    {
      LOG_ERROR("Failed to open dump file %s", pxa->config.dump_file);
    }
  }

  return pxa;
}

size_t xaudio_playback(uint8_t* buffer, size_t size, rdkc_xaudio* xa)
{
  rdkc_xaudio_* pxa = (rdkc_xaudio_*)xa;
  size_t num_frames;
#if SPAWN_PLAYBACK_THREAD
  if(pxa->config.codec != NULL)
  {
#if USE_ALSA_G711_DECODE
     pxa->device->put(buffer, size);
#else
     num_frames = pxa->codec->decode(buffer, size, pxa->pcm_buffer, pxa->pcm_buffer_size);
     pxa->device->put((uint8_t*)pxa->pcm_buffer, num_frames);
#endif

     //if not playing already send the signal to start playing
     if(!pxa->device->isPlaying())
     {
	LOG_INFO("Sending signal to playback");
	pxa->device->signalPlayback(true);
     }
     return size;
 }
#endif

#if USE_ALSA_G711_DECODE
  if(pxa->config.codec == rdkx_xaAudoCodec_G711)
  {
    pxa->device->write(buffer, size / pxa->config.channel_count);
    return size;
  }
#endif
  if(pxa->config.codec == rdkx_xaAudoCodec_AAC || pxa->config.codec == rdkx_xaAudoCodec_G711)
  {

    num_frames = pxa->codec->decode(buffer, size, pxa->pcm_buffer, pxa->pcm_buffer_size);

    pxa->device->write((uint8_t*)pxa->pcm_buffer, num_frames);

    if(pxa->dump_file)
    {
     fwrite(pxa->pcm_buffer, sizeof(int16_t) * pxa->config.channel_count, num_frames, pxa->dump_file);
    }

    return num_frames;
  }
  //TODO PCM playback support
  return size;
}
//If no codec is specified,it captures the PCM buffer and rturns 0 encoded bytes. 
size_t xaudio_capture(uint8_t** encodedAudioBuffer, uint8_t** pcmbuffer,/*uint32_t miliseconds, */rdkc_xaudio* xa)
{
  
  size_t encoded_bytes =0;
  rdkc_xaudio_* pxa = (rdkc_xaudio_*)xa;

  size_t num_frames = 1024;

  pxa->device->read((uint8_t*)pxa->pcm_buffer, num_frames);
  *pcmbuffer = (uint8_t*)pxa->pcm_buffer; // Copy the PCM data
  
  if(pxa->config.codec == rdkx_xaAudoCodec_AAC || pxa->config.codec == rdkx_xaAudoCodec_G711)
  {
  	static uint8_t* output_buffer = new uint8_t[1024*16];
  	*encodedAudioBuffer = output_buffer; //Copy the encoded data
  
  	encoded_bytes = pxa->codec->encode(pxa->pcm_buffer, num_frames, output_buffer, 1024*16);

  	if(pxa->dump_file)
  	{
    		fwrite(output_buffer, sizeof(int8_t), encoded_bytes, pxa->dump_file);
  	}
  }
  return encoded_bytes;
}

void xaudio_close(rdkc_xaudio* xa)
{
  rdkc_xaudio_* pxa = (rdkc_xaudio_*)xa;

#ifdef XCAM2
  if(pxa->mode == rdkc_xaOpenMode_Playback)
  {
    amp_counter--;

    if(amp_counter <= 0)
    {
      LOG_INFO("Turning off the camera amplifier. mode %d amp_counter %d", pxa->mode, amp_counter);
      amp_counter = 0;
      system("zl38063_test 2 0x02DA 0x0000");
    }
    else
    {
      LOG_INFO("Not turning off the camera amplifier. mode %d amp_counter %d", pxa->mode, amp_counter);
    }
  }
#endif
  #if SPAWN_PLAYBACK_THREAD
  pxa->device->stopPlayback();
   //block until pxa->device->write writes off all the data
  std::lock_guard<std::mutex> lock(pxa->playbackMutex_);
  #endif
  if(pxa->pcm_buffer)
  {
    delete [] pxa->pcm_buffer;
    pxa->pcm_buffer = NULL;
  }

  if(pxa->codec)
  {
    delete pxa->codec;
    pxa->codec = NULL;
  }

  if(pxa->device)
  {
    delete pxa->device;
    pxa->device = NULL;
  }

  if(pxa->dump_file)
  {
    fclose(pxa->dump_file);
    pxa->dump_file = NULL;
  }
}

void xaudio_enable_debug(bool debug)
{
  g_debug_enabled = debug;
  rdkc_logger_init("LOG.RDK.XAUDIO", false, RDK_LOG_DEBUG, true);
}

