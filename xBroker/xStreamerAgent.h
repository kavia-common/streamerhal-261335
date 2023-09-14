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

/**
* HISTORY:
* Author: Abhilash Sivan
* Date	: 22 Aug 2019
*
**/

#ifndef _XSTREAMER_AGENT_H_
#define _XSTREAMER_AGENT_H_

#define OPTIMIZED_PARSER

extern "C"
{
#include "stream_hal_api.h"
}
#include "rdk_debug.h"

#ifdef S2L35M
#define STREAM_MAX_INDEX 2
#define BUFFER_MAX_INDEX 3
#else
#define STREAM_MAX_INDEX 4
#define BUFFER_MAX_INDEX 4
#endif
#define AUDIO_MAX_INDEX 2
#define TRUE 1
#define FALSE 0

typedef enum
{
    X_AUDIO_CODEC_G711_ALAW,
    X_AUDIO_CODEC_G711_ULAW,
    X_AUDIO_CODEC_G726,
    X_AUDIO_CODEC_LPCM,
    X_AUDIO_CODEC_AMR,
    X_AUDIO_CODEC_AAC = 10,
    X_AUDIO_CODEC_MP3,
    X_AUDIO_CODEC_MAX
} XAudioCodecType;

//Definitions for audio support
#define AUDIO_DEFAULT_SAMPLE_RATE 16000
#define AUDIO_SAMPLE_RATE_16K 16000
#define AUDIO_SAMPLE_RATE_8K 8000
#define XSTREAM_FORMAT_PCM 0
#define XSTREAM_FORMAT_AAC 1
#define PCMAUDIO_CONFIG_FILE_PATH "/opt/usr_config/audio_pcm.conf"
#define AACAUDIO_CONFIG_FILE_PATH "/opt/usr_config/audio_aac.conf"
#define XSTREAM_VIDEO_FLAG  0x01
#define XSTREAM_AUDIO_FLAG  0x02
#define XSTREAM_AV_FLAG_MASK (XSTREAM_VIDEO_FLAG | XSTREAM_AUDIO_FLAG)
#define CHANNEL_COUNT_MONO 1

typedef enum XSTREAMER_ERROR_t
{
    XSTREAMER_FAILURE = -1,
    XSTREAMER_SUCCESS = 0,
    XSTREAMER_FRAME_NOT_READY=1,
    XSTREAMER_INVALID_PARAM,
    XSTREAMER_OPERATION_NOT_SUPPORTED,
    XSTREAMER_UNKNOWN,
} xstreamerErr_t;

typedef struct xStreamer_consumer_info
{
    u16 consumer_id;
    u16 stream_id;
    u16 audio_id;
    u16 port;
    u16 av_flag;
    int socket_fd;
    bool is_active;
} xStreamer_consumer_info;

typedef unsigned char           u8;     /**< UNSIGNED  8-bit data type */
typedef unsigned short          u16;    /**< UNSIGNED 16-bit data type */
typedef unsigned int            u32;    /**< UNSIGNED 32-bit data type */
typedef unsigned long long      u64;    /**< UNSIGNED 64-bit data type */
typedef signed char             s8;     /**<   SIGNED  8-bit data type */
typedef signed short            s16;    /**<   SIGNED 16-bit data type */
typedef signed int              s32;    /**<   SIGNED 32-bit data type */
typedef signed long long        s64;    /**<   SIGNED 64-bit data type */

//Holds the frame details read
typedef struct frameInfoH264
{
    s16 stream_id;                   // -1~3, -1 means read all stream frames
    u16 stream_type;                 // refer to enum iav_stream_type
    u32 pic_type;                    // refer to enum iav_pic_type
    u8 *frame_ptr;                   // the frame buffer pointer
    u32 frame_num;
    u32 frame_size;
    u32 jpeg_quality;
    u32 width;
    u32 height;
    u32 frame_timestamp;            // Frame timestamp, in milliseconds
    u64 arm_pts;
    u64 dsp_pts;
} frameInfoH264;

typedef struct frameInfoYUV
{
    u8 *y_addr;                                     // YUV420: Must allocate buffer with size width * height
    u8 *uv_addr;                                    // YUV420: Must allocate buffer with size width * height / 2
    u32 width;
    u32 height;
    u32 pitch;
    u32 seq_num;
    u32 format;                                     // only for YUV frame
    u32 flag;                                       // VCA buffer flag
    u64 dsp_pts;
    u64 mono_pts;
} frameInfoYUV;

typedef struct streamConfig
{
    u16 stream_type;    // 1=H264, 2=MJPEG
    u32 width;          // unit is pixel
    u32 height;         // unit is pixel
    u32 frame_rate;     // 1~30
    u32 gov_length;     // 2~150
    u32 profile;        // 66=Baseline 77=Main 100=High
    u32 quality_type;   // 0=Constant bit rate(default) 1=Fix quality, variable bit rate 2=ABR
    u32 quality_level;  // 1=Very low 2=Low 3=Normal 4=High 5=Very high
    u32 bit_rate;       // unit is Kbps (64,128,256,384,512,768,1000,2000)
    int map_buffer_id;  //0->main_buffer,1->second_buffer,2->third_buffer,3->forth_buffer
} streamConfig;

typedef struct audioConfig
{
    u16 audio_enable_flag; // 0= Disable, 1= Enable Audio
    u16 stream_type;       // 1= G.711, 2=G.726, 3=LPCM, 5=AAC
    u32 sample_rate;       //Audio sample rate e.g:Supported rates - 8000 and 16000
} audioConfig;

typedef struct streamBitrateConfig
{
    u32 average_bitrate;
    u8  vbr_setting;
    u8  qp_min_on_I;
    u8  qp_max_on_I;
    u8  qp_min_on_P;
    u8  qp_max_on_P;
    u8  qp_min_on_B;
    u8  qp_max_on_B;
    u8  i_qp_reduce; //1-10
    u8  p_qp_reduce; //1-10
    u8  adapt_qp; //0-4
    u8  skip_flag; //bit 0-2
    u8  q_qp_reduce;
    u8  qp_min_on_Q;
    u8  qp_max_on_Q;
    u8  log_q_num_minus_1;
    u32 max_i_size_KB;
    u8  qp_min_on_C;
    u8  qp_max_on_C;
    u8  qp_min_on_D;
    u8  qp_max_on_D;
    u8  b_qp_reduce;
    u8  c_qp_reduce;
    u16 svbr_ness;
    u8  cbr_stable_br_fluctuation;
    u32 vbr_min_bitrate;
    u32 vbr_max_bitrate;
} streamBitrateConfig;

/* Stream ID for Overlay */
typedef enum overlayStreamID
{
    STREAM_1 = 0,
    STREAM_2 = 1,
    STREAM_3 = 2,
    STREAM_4 = 3,
    MAX_STREAM_NUM = 4
} overlayStreamID;

/* Area ID for Overlay */
typedef enum overlayAreaID
{
    AREA_1 = 0,
    AREA_2 = 1,
    AREA_3 = 2,
    AREA_4 = 3,
    MAX_AREA_NUM = 4
} overlayAreaID;

/* Overlay Info structure */
typedef struct overlayInfo
{
    overlayStreamID streamID;
    overlayAreaID areaID;
    int x;
    int y;
    char BMPfilename[1024];
    int alpha;
} overlayInfo;

/* Stream ID */
typedef enum streamID
{
    STREAM_A = 0,
    STREAM_B = 1,
    STREAM_C = 2,
    STREAM_D = 3,
    MAX_STREAM = 4
} StreamID;

/* XStreamerAgent is the base class where for both Producer and Consumer class inherits */
class XStreamerAgent
{
    public:

    XStreamerAgent();

    virtual xstreamerErr_t ForceKeyFrame(u16 consumer_id) =0;
    virtual xstreamerErr_t GetStreamBitRate(u16 stream_id, u32 &bitrate) =0;
    virtual xstreamerErr_t GetSourceBufferResolution(u16 buffer_id, u32 &width, u32 &height) =0;
    virtual xstreamerErr_t SetSourceBufferResolution(u16 buffer_id, u32 width, u32 height) =0;
    virtual xstreamerErr_t GetStreamConfig(u16 consumer_id, stream_hal_stream_config *pconf) =0;
    virtual xstreamerErr_t GetAudioStreamConfig(u16 consumer_id, stream_hal_audio_config *pconf) =0;

    virtual xstreamerErr_t SetStreamFPS(u16 consumer_id, u32 fps) =0;
    virtual xstreamerErr_t SetStreamGOP(u16 consumer_id, u32 gop) =0;
    virtual xstreamerErr_t SetStreamBitRate(u16 consumer_id, u32 bitrate) =0;
    //virtual xstreamerErr_t SetStreamABR(u16 consumer_id, u32 abr) =0;
    virtual xstreamerErr_t SetStreamConfig(u16 consumer_id, stream_hal_stream_config *pconf) =0;
    virtual xstreamerErr_t SetAudioStreamConfig(u16 consumer_id, stream_hal_audio_config *pconf) =0;

    xstreamerErr_t RAWInit(u16 buffer_id, bool bypass_gdmacopy = false);
    xstreamerErr_t RAWClose();
    xstreamerErr_t ReadRAWFrame(u16 buffer_id, u16 data_type, stream_hal_raw_info *raw_info, bool bypass_gdmacopy = false);

    //Overlay APIs
    virtual xstreamerErr_t InitOverlay() =0;
    virtual xstreamerErr_t SetOverlay(overlayInfo *overlay_Info) =0;
    virtual xstreamerErr_t DisableOverlay(overlayStreamID streamId, overlayAreaID areaId) =0;

    virtual xstreamerErr_t SetHDRMode(u16 hdr_mode) =0;

    /* Digital Pan/Tilt/Zoom APIss */

    virtual xstreamerErr_t SetZoom(u16 buffer_id, u32 width, u32 height, u32 xOffset, u32 yOffset) =0;
    virtual xstreamerErr_t GetZoom(u16 buffer_id, stream_hal_zoom_info *p_zoom_info) =0;
    virtual xstreamerErr_t SetPan(u16 buffer_id, int xShift, int yShift) =0; //panning does not need width or height, just the offset for window shifting
    virtual xstreamerErr_t ResetZoom(u16 buffer_id) =0;

    virtual ~XStreamerAgent(){};
};

#endif /* _XSTREAMER_AGENT_H_ */
