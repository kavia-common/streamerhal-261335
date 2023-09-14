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

#ifndef _XSTREAMER_PRODUCER_H_
#define _XSTREAMER_PRODUCER_H_

#define STREAM_AVG_BITRATE 1000000
#define VIN_FRAMERATE 30
#define DEFAULT_FRAME_RATE 10
#define BUFFER_SIZE_PCM 1024

#include "xStreamerAgent.h"
#include <fileUtils.h>
#include <fstream>
#include <string>
#include "xaudioapi.h"
#include "telemetry_busmessage_sender.h"

extern "C" {
#include <cstring>
}
#ifdef S5L
#define DEFAULT_CONFIG "/etc/stream_config_s5l_4_3_medium.ini"
#else
#ifdef S2L35M
#define DEFAULT_CONFIG "/etc/stream_config_s2l35m_medium.ini"
#else
#define DEFAULT_CONFIG "/etc/stream_config_s3l_medium.ini"
#endif
#endif
//Source buffer configuration parameters
typedef enum SOURCE_BUFFER_CONFIG
{
#ifdef S5L
    BUFFER_RECT_WIDTH = 2592,
    BUFFER_RECT_HEIGHT = 1944,
    BUFFER_0_WIDTH = 1600,
    BUFFER_0_HEIGHT = 1200,
    BUFFER_1_WIDTH = 640,
    BUFFER_1_HEIGHT = 480,
    BUFFER_2_WIDTH = 960,
    BUFFER_2_HEIGHT = 720,
    BUFFER_3_WIDTH = 320,
    BUFFER_3_HEIGHT = 240,
    BUFFER_RECT_X = 0,
    BUFFER_RECT_Y = 0,

#elif defined(S2L35M)
    BUFFER_RECT_WIDTH = 1920,
    BUFFER_RECT_HEIGHT = 1080,
    BUFFER_0_WIDTH = 1920,
    BUFFER_0_HEIGHT = 1080,
    BUFFER_1_WIDTH = 320,
    BUFFER_1_HEIGHT = 240,
    BUFFER_2_WIDTH = 1280,
    BUFFER_2_HEIGHT = 720,
    BUFFER_RECT_X = 0,
    BUFFER_RECT_Y = 0,
#else
    BUFFER_RECT_WIDTH = 2560,
    BUFFER_RECT_HEIGHT = 1440,
    BUFFER_0_WIDTH = 1920,
    BUFFER_0_HEIGHT = 1080,
    BUFFER_1_WIDTH = 640,
    BUFFER_1_HEIGHT = 360,
    BUFFER_2_WIDTH = 1280,
    BUFFER_2_HEIGHT = 720,
    BUFFER_3_WIDTH = 320,
    BUFFER_3_HEIGHT = 240,
    BUFFER_RECT_X = 64,
    BUFFER_RECT_Y = 40,
#endif
#ifdef S2L35M
    MAX_NUM_SOURCE_BUFFER = 3,
#else
    MAX_NUM_SOURCE_BUFFER = 4,
#endif
    PADDING_WIDTH = 256,
    BUFFER_START_INDEX = 0,
    BUFFER_END_INDEX= 3
} source_buffer_confg_t;

//Encoder and stream configuration parameters
typedef enum STREAM_ENCODER_CONFIG
{
#ifdef S5L
    DEF_STREAM_WIDTH = 1600,
    DEF_STREAM_HEIGHT = 1200,
    ENCODER_0_WIDTH = 1600,
    ENCODER_0_HEIGHT = 1200,
    ENCODER_1_WIDTH = 960,
    ENCODER_1_HEIGHT = 720,
    ENCODER_2_WIDTH = 640,
    ENCODER_2_HEIGHT = 480,
    ENCODER_3_WIDTH = 320,
    ENCODER_3_HEIGHT = 240,
#elif defined(S2L35M)
    DEF_STREAM_WIDTH = 1920,
    DEF_STREAM_HEIGHT = 1080,
    ENCODER_0_WIDTH = 1920,
    ENCODER_0_HEIGHT = 1080,
    ENCODER_1_WIDTH = 1280,
    ENCODER_1_HEIGHT = 720,
    ENCODER_2_WIDTH = 320,
    ENCODER_2_HEIGHT = 240,
#else
    DEF_STREAM_WIDTH = 1920,
    DEF_STREAM_HEIGHT = 1080,
    ENCODER_0_WIDTH = 1920,
    ENCODER_0_HEIGHT = 1080,
    ENCODER_1_WIDTH = 1280,
    ENCODER_1_HEIGHT = 720,
    ENCODER_2_WIDTH = 640,
    ENCODER_2_HEIGHT = 360,
    ENCODER_3_WIDTH = 320,
    ENCODER_3_HEIGHT = 240,
#endif
    ENCODER_WINDOW_X = 0,
    ENCODER_WINDOW_Y = 0,
    ENCODER_M = 1,
    ENCODER_N = 30,
    ENCODER_WP_MODE = 3,
    ENCODER_Q_LEVEL = 50,
    STREAM_MAX_N = 255,
    STREAM_MAX_M = 1,
    MAX_NUM_STREAMS = 3,
    STREAM_START_INDEX = 0,
#ifdef S2L35M
    ENCODER_DUMMY_LATENCY = 2,  //4,
    MAX_NUM_ENCODER = 2,
    STREAM_END_INDEX = 1
#else
    ENCODER_DUMMY_LATENCY = 4,
    MAX_NUM_ENCODER = 4,
    STREAM_END_INDEX = 3
#endif
} stream_encoder_cnfg_t;

//Stream bitrate configuration
typedef enum BITRATE_CONFIG
{
    BITRATE_CNFG_QP_MIN = 1,
    BITRATE_CNFG_QP_MAX = 51
} bitrate_cnfg_t;

typedef enum BUFFER_STRM_INDEX
{
    SRC_BUFFER_0 = 0,
    SRC_BUFFER_1 = 1,
    SRC_BUFFER_2 = 2,
    SRC_BUFFER_3 = 3,
    ENCODER_STRM_0 = 0,
    ENCODER_STRM_1 = 1,
    ENCODER_STRM_2 = 2,
    ENCODER_STRM_3 = 3
} buffer_strmIdx_t;
//aspect ratio
typedef enum ASPECT_RATIO
{
    ASPECT_RATIO_4_3  = 1,
    ASPECT_RATIO_16_9 = 2
} aspect_ratio_t;

/* Class inherited from XStreamerAgent class which uses IOCTL via streamerhal to
   connect to camera device and receive configurations and frames(h264 and YUV) */
class XStreamerProducer : public XStreamerAgent
{
    private:

    stream_hal_vin_param vin_param;
    stream_hal_system_resource_limit system_resource_limit;
    stream_hal_source_buffer_setup source_buffer_setup;
    stream_hal_encoder_param encoder_param;
    stream_hal_bitrate_config bitrate_config;
    FileUtils     m_settings;
    int m_maxStreams;
    int m_hdr_mode;

    private:

    /* prepare all the camera resorces */
    xstreamerErr_t PrepareVIN();
    xstreamerErr_t PrepareSystemResourceLimit(int hdr_mode);
    xstreamerErr_t PrepareSourceBuffer();
    xstreamerErr_t PrepareDSP();
    xstreamerErr_t PrepareEncoderConfig(int index);
    xstreamerErr_t PrepareBitrateConfig(int index);

    /* DSP and Encoder Initialization */
    xstreamerErr_t InitializeDSP();
    xstreamerErr_t InitializeEncoderConfig();
    xstreamerErr_t InitializeBitrateConfig();
    xstreamerErr_t InitializeDummyStreamLatency();

    /* APIs to process audio configuration file */
    std::vector<std::string> Tokenize(std::string strLine, char delim);
    xstreamerErr_t ReadAudioConfigFile(u16 audioType, stream_hal_audio_config* paudioconf);
    xstreamerErr_t WriteAudioConfigFile(u16 audioType, stream_hal_audio_config* paudioconf);

    xstreamerErr_t CheckStreamState(int stream_id);
    xstreamerErr_t CheckSourceBuffersState();

    public:

    XStreamerProducer();
    xstreamerErr_t Init(const char* configuration);
    xstreamerErr_t Close();
    xstreamerErr_t StartEncode();
    xstreamerErr_t StopEncode();

    xstreamerErr_t GetHWTime(u64 *hw_time);

    /* H264 encoded Stream */
    xstreamerErr_t StreamInit(int streamId);
    xstreamerErr_t StreamClose();
    xstreamerErr_t ReadFrame(u16 stream_id, stream_hal_frame_info* p_frame_info);
    xstreamerErr_t ForceKeyFrame(u16 stream_id);


    /* YUV RAW frames */
    xstreamerErr_t RAWInit(u16 buffer_id);
    xstreamerErr_t ReadRAWFrame(u16 buffer_id, u16 data_type, stream_hal_raw_info* p_rawdata_frame_info);
    xstreamerErr_t RAWClose();

    /* Get configuration */
    xstreamerErr_t GetStreamBitRate(u16 GetStreamBitRate, u32 &bitrate);
    xstreamerErr_t GetSourceBufferResolution(u16 buffer_id, u32 &width, u32 &height);
    xstreamerErr_t GetStreamConfig(u16 stream_id, stream_hal_stream_config* p_stream_config);
    xstreamerErr_t GetAudioStreamConfig(u16 consumer_id, stream_hal_audio_config *pconf);
    xstreamerErr_t GetStreamBitRateConfig(u16 video_id, stream_hal_bitrate_config *bitrate_config);
    xstreamerErr_t GetEncoderConfig(u16 video_id, stream_hal_encoder_param* encoder_param);
    xstreamerErr_t GetSourceBufferConfig(stream_hal_source_buffer_setup source_buf_info[]);
    //TODO:xstreamerErr_t GetImageConfig(stream_hal_image_config *pconf);

    /* Set configuration */
    xstreamerErr_t SetStreamDummyLatency(u16 stream_id, u32 streamLatency);
    xstreamerErr_t SetStreamFPS(u16 stream_id, u32 fps);
    xstreamerErr_t SetStreamGOP(u16 stream_id, u32 gop);
    xstreamerErr_t SetStreamBitRate(u16 consumer_id, u32 bitrate);
    xstreamerErr_t SetStreamConfig(u16 stream_id, stream_hal_stream_config *p_stream_config);
    xstreamerErr_t SetAudioStreamConfig(u16 consumer_id, stream_hal_audio_config *pconf);
    xstreamerErr_t SetSourceBufferResolution(u16 buffer_id, u32 width, u32 height);
    xstreamerErr_t SetStreamBitRateConfig(u16 video_id, stream_hal_bitrate_config *bitrate_config);
    xstreamerErr_t SetEncoderConfig(u16 video_id, stream_hal_encoder_param *encoder_param);
    xstreamerErr_t QuerySourceBufferInfo(stream_hal_YUV_buffer_info* p_YUV_buffer_info);

    /* Audio APIs */
    rdkc_xaudio* AudioInit(u16 audio_id);
    xstreamerErr_t ReadAudioFrame(u8** pPCMBuffer, u8** pEncodedBuffer, s32* PCMBufferSize, s32* encodedBufferSize, rdkc_xaudio* pxa);
    xstreamerErr_t AudioClose(rdkc_xaudio* pxa);

    /* Overlay APIs */
    xstreamerErr_t InitOverlay();
    xstreamerErr_t SetOverlay(overlayInfo *overlay_Info);
    xstreamerErr_t DisableOverlay(overlayStreamID streamId, overlayAreaID areaId);

    /* HDR APIs */
    xstreamerErr_t SetHDRMode( u16 hdr_mode );

    /* Digital Pan/Tilt/Zoom APIs s*/

    xstreamerErr_t SetZoom(u16 buffer_id, u32 width, u32 height, u32 xOffset, u32 yOffset);
    xstreamerErr_t GetZoom(u16 buffer_id, stream_hal_zoom_info *p_zoom_info);
    xstreamerErr_t SetPan(u16 buffer_id, int xShift, int yShift); //panning does not need width or height, just the offset for the window shift
    xstreamerErr_t ResetZoom(u16 buffer_id);

    /*API to get the hardware time */
    unsigned long GetTime();

    xstreamerErr_t CheckDeviceDriverState();

    virtual ~XStreamerProducer(){};

};

#endif /* _XStreamer_PRODUCER_H_ */
