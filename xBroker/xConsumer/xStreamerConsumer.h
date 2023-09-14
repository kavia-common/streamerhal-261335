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

#ifndef _XCONSUMER_H_
#define _XCONSUMER_H_

#ifdef __cplusplus
extern "C"{
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <unistd.h>
#include <semaphore.h>

#ifdef __cplusplus
}
#endif

#include <iostream>
#include <semaphore.h>
#include "xStreamerAgent.h"

#define H264_FRAME_SIZE                           300*1024
#define YUV_FRAME_SIZE_1280_720                   1280*720
#define YUV_FRAME_SIZE_320_240                    320*240
#define AUDIO_FRAME_SIZE                          2*1024

#define FORMAT_YUV                                0
#define FORMAT_H264                               1

#define XSTREAM_STREAM_TYPE_PCM 3
#define XSTREAM_STREAM_TYPE_AAC 10

typedef struct curlInfo
{
    CURL *curl_handle;
    curl_socket_t sockfd;

} curlInfo;


/*Consumer class is inherited from the streamer agent class which communicates
  with the prodcer class to read buffer/stream info from camera*/
class XStreamerConsumer: public XStreamerAgent
{
private:

#ifdef OPTIMIZED_PARSER
    static u8 *frameBuffer;
    u32 frameBufferSize;
    u32 receivedFrameSize;

    static u8 *audioFrameBuffer;
    u32 audioFrameBufferSize;
    u32 audioReceivedFrameSize;

    static u8 *configBuffer;
    u32 configBufferSize;
    u32 receivedSize;
    u32 cpybitrateConfigIndex;
    u32 audiobufferIndex;
#else
    static frameInfoH264 *frameInfo; //for h264
    u32 _encConsumerFrameSize;
    static frameInfoH264 *frameInfoAudio; //for audio
    u32 _encConsumerFrameSizeAudio;
#endif

    frameInfoYUV  *frameInfoYuv; //for YUV

    streamConfig *strmConfig; // for stream configuration
    streamBitrateConfig strmBitrateConfig; //for stream bitrate configuration
    stream_hal_audio_config* strmAudioConfig; // for audio stream configuration

    u32 readIndex; // pointing to the structure element which is going to read
    u32 remLength; // remaining length of current structure element
    u32 cpyIndex; // Buffer index of the structure variable

    u32 bitrateConfigIndex;// pointing to the structure element which is going to read
    u32 rembitrateConfigLength;// remaining length of current structure element

    u32 yuvReadIndex; // pointing to the yuv structure element which is going to read
    u32 yuvRemLength; // remaining length of current yuv structure element
    u32 yuvCpyIndex; //  buffer index of  the yuv structure variable

    u32 readBufferIndex;
    u32 remBufferLength;

    u32 readBitrateIndex;
    u32 remBitrateLength;

    u32 readZoomIndex;
    u32 remZoomLength;

    //static streamBitrateConfig* strmBitrateConfig;

    //static u32 strmRemLength;

    u32 width;
    u32 height;

    u32 xOffset;
    u32 yOffset;

    u32 remConfigLength;
    u32 readConfigIndex;
    u32 cpyConfigIndex;

    u32 bitrate;

    u32 audioIndex;
    u32 remaudioLength;

    //u32 prevFrameNumber;
    u32 prevYuvFrameNum;

    u32 _encInterFrameSize;
    u32 _encAppFrameSize;
    u32 _yuvFrameSize;
    u32 _yuvFrameHeight;
    u32 _yuvFrameWidth;

    //to synchnoze the app thread and A/V threads
    static sem_t _waitForVideoThread;
    static sem_t _waitForAudioThread;

    //static sem_t waitForYUV;
    //static sem_t waitForReader;
    //static sem_t waitForH264;

    frameInfoH264 *intermediateFrameInfo;
    bool _isH264FrameReady;

    frameInfoYUV *intermediateFrameInfoYUV;
    bool _isYUVFrameReady;

    frameInfoH264 *appFrameInfo;
    frameInfoYUV  *appYUVFrameInfo;

    stream_hal_raw_info rawframeInfo;

    //to store two ends of pipe
    s32 pfd[2];

    frameInfoH264 *intermediateFrameInfoAudio;
    bool _isAudioFrameReady;

    u32 audioReadIndex; // points to the structure element which it will read
    u32 audioRemLength; // remaining length of current structure element
    u32 audioCpyIndex; // Buffer index of the structure variable

    u32 _encInterFrameSizeAudio;

    s32 _avFlag;
    static bool _isVideoThreadActive;
    static bool _isAudioThreadActive;

private:

    //wrapper methods to synchnoze the app thread and A/V threads
    bool SyncInit(int av_flag = XSTREAM_VIDEO_FLAG);
    bool SyncClose(int av_flag = XSTREAM_VIDEO_FLAG);
    static bool SyncPost(int av_flag = XSTREAM_VIDEO_FLAG);
    bool SyncWait(int av_flag = XSTREAM_VIDEO_FLAG);
    bool SyncTimedWait(time_t nTimeMilliseconds, int av_flag = XSTREAM_VIDEO_FLAG);

    static bool ReleaseConsumerResources(bool isAudio =false);
    static xstreamerErr_t AllocateConsumerResources(bool isAudio = false);
    bool ReleaseResources(int av_flag);
    bool IsConsumerThreadsActive();
    int GetActiveSocket( s32 stream_id,int format, int av_flag );
#if 0
    xstreamerErr_t StartStream( CURL *curl_handle );
#endif
    xstreamerErr_t StartStream( s32 stream_id, int format, int av_flag, s32 appID );
    CURL* SetStreamConfigInitCurl( u16 stream_id, stream_hal_stream_config *pconf);
    xstreamerErr_t PerformRequestedOperation(CURL *curl_handle);

#if 0
    static xstreamerErr_t GetFrame( CURL *curl_handle );
#endif
    static xstreamerErr_t GetFrame( s32 stream_id, int format, s32 appId, void* objConsumer );
    static xstreamerErr_t GetFrameAudio( s32 stream_id, s32 appId, void* objConsumer );

    static size_t EncodedStreamCB(char *contents, size_t size, size_t nmemb, void *userp);
    static size_t EncodedStreamAudioCB(u8 *contents, size_t size, size_t nmemb, void *userp);
    size_t ParseH264Data(char *contents, size_t size, size_t nmemb,void *userp );
    size_t ParseAudioData(u8 *contents, size_t size, size_t nmemb,void *userp );

    static size_t RAWStreamCB(char *contents, size_t size, size_t nmemb, void *userp);
    size_t ParseRawYuvData( char  *contents, size_t size, size_t nmemb, void *userp);

    static size_t StreamConfigDataCB(char *contents, size_t size, size_t nmemb, void *userp);
    size_t ParseStreamConfigData(char *contents, size_t size, size_t nmemb, void *userp);
    CURL* GetStreamConfigInitCurl(u16 stream_id);

    static size_t StreamBitrateCB(char *contents, size_t size, size_t nmemb, void *userp);
    static size_t StreamBitrateConfigCB(char *contents, size_t size, size_t nmemb, void *userp);
    size_t ParseStreamBitrateConfig(char *contents, size_t size, size_t nmemb,void *userp);
    size_t ParseStreamBitrate(char *contents, size_t size, size_t nmemb, void *userp);
    CURL* GetStreamBitrateConfigInitCurl( u16 stream_id);

    static size_t SourceBufferResolutionCB(char *contents, size_t size, size_t nmemb,void *userp);
    size_t ParseSourceBufferResolution(char *contents, size_t size, size_t nmemb,void *userp);

    static size_t AudioStreamConfigDataCB(char *contents, size_t size, size_t nmemb,void *userp);
    size_t ParseAudioStreamConfigData(char *contents, size_t size, size_t nmemb,void *userp);

    static size_t ZoomCB(char *contents, size_t size, size_t nmemb, void *userp);
    size_t ParseZoom(char *contents, size_t size, size_t nmemb, void *userp);
    CURL* GetZoomConfigInitCurl(u16 buffer_id);

    CURL* SetHDRModeInitCurl( u16 hdr_mode);

    xstreamerErr_t CurlCleanUp( CURL *curl_handle );

    xstreamerErr_t ReadRAWFrame( u16 buffer_id, u16 data_type, stream_hal_raw_info *raw_info, bool bypass_gdmacopy = false );
#ifdef OPTIMIZED_PARSER
    xstreamerErr_t CopyToIntermediateBuffer( size_t size );
    xstreamerErr_t CopyToIntermediateAudioBuffer( size_t size );
#endif

#ifdef OPTIMIZED_PARSER
    xstreamerErr_t ExtractVideoConfigBuffer(size_t size);
    xstreamerErr_t ExtractAudioConfigBuffer(size_t size);
    xstreamerErr_t ExtractBitrateConfigBuffer(size_t size);
#endif

public:

    // Constructor
    XStreamerConsumer();

    // Destructor
    ~XStreamerConsumer();

    frameInfoH264* GetH264FrameContainer() { return appFrameInfo; }
    frameInfoYUV* GetRAWFrameContainer() { return appYUVFrameInfo; }

    xstreamerErr_t ForceKeyFrame( u16 consumer_id );
    xstreamerErr_t SetStreamFPS( u16 consumer_id, u32 fps );
    xstreamerErr_t SetStreamGOP( u16 consumer_id, u32 gop );
    xstreamerErr_t GetStreamBitRate( u16 stream_id, u32 &bitrate );
    xstreamerErr_t SetStreamBitRate( u16 consumer_id, u32 bitrate );
    xstreamerErr_t GetSourceBufferResolution( u16 buffer_id, u32 &bufferwidth, u32 &bufferheight );
    xstreamerErr_t SetSourceBufferResolution(u16 buffer_id, u32 width, u32 height);
    xstreamerErr_t GetStreamConfig( u16 consumer_id, stream_hal_stream_config *pconf );
    xstreamerErr_t SetStreamConfig( u16 stream_id, stream_hal_stream_config *pconf );
    xstreamerErr_t GetAudioStreamConfig(u16 consumer_id, stream_hal_audio_config *pconf);
    xstreamerErr_t SetAudioStreamConfig(u16 consumer_id, stream_hal_audio_config *pconf);
    xstreamerErr_t GetStreamBitrateConfig( u16 consumer_id, stream_hal_bitrate_config* pbitrateConf);
    xstreamerErr_t SetStreamBitrateConfig( u16 consumer_id, stream_hal_bitrate_config* pbitrateConf);
    xstreamerErr_t DynamicLogging( const char *moduleName, const char *loggingLevel);
    xstreamerErr_t SetZoom(u16 buffer_id, u32 width, u32 height, u32 xOffset, u32 yOffset);
    xstreamerErr_t GetZoom(u16 buffer_id, stream_hal_zoom_info *pconf);
    xstreamerErr_t SetPan(u16 buffer_id, int xShift, int yShift);
    xstreamerErr_t ResetZoom(u16 buffer_id);

#if 0
    curlInfo StreamInit( int stream_id, int format, int av_flag );
#endif
    s32 StreamInit( int stream_id, int format, int av_flag );
    xstreamerErr_t ReadFrame( int streamId, int format, frameInfoH264 *readFrameInfo );
#if 0
    xstreamerErr_t  StreamClose( CURL *curl_handle );
#endif
    xstreamerErr_t  StreamClose( s32 pfd, int av_flag = XSTREAM_VIDEO_FLAG);

    //methods to retrieve raw frame using handler
    xstreamerErr_t RAWInit(u16 buffer_id, bool bypass_gdmacopy = false);
    xstreamerErr_t RAWClose();
    xstreamerErr_t ReadRAWFrame( u16 buffer_id, u16 data_type, frameInfoYUV *readFrameInfo, bool bypass_gdmacopy = false ); // Even if GDMA_COPY_ENABLE flag is defined, if application wants memory copy, then bypass_gdmacopy param can be called with true by the application.

    //methods to retrieve raw frame over socket
    xstreamerErr_t RAWInit( int buffer_id, int format, int av_flag );
    xstreamerErr_t RAWClose(CURL *curl_handle);
    xstreamerErr_t ReadRAWFrame( int buffer_id, int format, frameInfoYUV *readFrameInfo );

    //APIs for overlay
    xstreamerErr_t InitOverlay();
    xstreamerErr_t SetOverlay(overlayInfo *overlay_Info);
    xstreamerErr_t DisableOverlay(overlayStreamID streamId, overlayAreaID areaId);

    //APIs to set/reset HDR mode
    xstreamerErr_t SetHDRMode( u16 hdr_mode );

};

#endif
