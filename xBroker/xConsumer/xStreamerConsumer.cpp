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

#include <thread>
#include <mutex>
#include "xStreamerConsumer.h"
#include <fcntl.h>

#ifdef OPTIMIZED_PARSER
u8* XStreamerConsumer::frameBuffer = NULL;
u8* XStreamerConsumer::audioFrameBuffer = NULL;
u8* XStreamerConsumer::configBuffer = NULL;
#else
frameInfoH264* XStreamerConsumer::frameInfo =NULL;
frameInfoH264* XStreamerConsumer::frameInfoAudio =NULL;
#endif

bool XStreamerConsumer:: _isVideoThreadActive =false;
bool XStreamerConsumer:: _isAudioThreadActive =false;

sem_t XStreamerConsumer::_waitForVideoThread;
sem_t XStreamerConsumer::_waitForAudioThread;

//sem_t XStreamerConsumer::waitForReader;
struct timespec tm /*= {0, 500000000}*/;

std::mutex mtxFrameInfo;
std::mutex mtxYUVFrameInfo;

//Static variables initialization for H264

//streamBitrateConfig* XStreamerConsumer::strmBitrateConfig =NULL;
//u32 XStreamerConsumer::strmRemLength =0;


/*
 * @brief       : Constructor
 * @param      : void
 * @ret        : NA
*/
XStreamerConsumer::XStreamerConsumer()
{
#ifdef OPTIMIZED_PARSER
    frameBuffer = NULL; //TODO: already assigned
    frameBufferSize = 0;
    receivedFrameSize = 0;
    audioFrameBuffer = NULL; //TODO: already assigned
    audioFrameBufferSize = 0;
    audioReceivedFrameSize = 0;
    configBufferSize = 0;
    receivedSize = 0;
    cpybitrateConfigIndex = 0;
#else
    frameInfo =NULL;
    _encConsumerFrameSize =0;
    _encConsumerFrameSizeAudio = 0;
#endif

    intermediateFrameInfo =NULL;

    frameInfoYuv =NULL;
    intermediateFrameInfoYUV =NULL;

    readIndex =0;
    remLength =0;
    cpyIndex =0;

    yuvReadIndex =0;
    yuvRemLength =0;
    yuvCpyIndex =0;

    bitrateConfigIndex =0;
    rembitrateConfigLength =0;

    strmConfig =NULL;
    strmAudioConfig = NULL;

    readBufferIndex =0;
    remBufferLength =0;

    readBitrateIndex =0;
    remBitrateLength =0;

    width =0;
    height =0;

    remConfigLength =0;
    readConfigIndex =0;
    cpyConfigIndex =0;

    bitrate =0;

    audioIndex =0;
    remaudioLength =0;

    //prevFrameNumber =0;
    prevYuvFrameNum =0;

    _encInterFrameSize =0;
    _encAppFrameSize =0;

    _yuvFrameSize =0;
    _yuvFrameHeight =0;
    _yuvFrameWidth =0;

    _isH264FrameReady =false;
    _isYUVFrameReady =false;

    appFrameInfo =NULL;
    appYUVFrameInfo =NULL;

    memset(&rawframeInfo, 0, sizeof(rawframeInfo));
    memset (pfd, -1, 2 *sizeof(s32));

    intermediateFrameInfoAudio = NULL;
    _isAudioFrameReady = false;

    audioReadIndex = 0;
    audioRemLength = 0;
    audioCpyIndex = 0;
    _encInterFrameSizeAudio = 0;

    _avFlag = 0;
}

/*
 * @brief       : Destructor
 * @param      : NA
 * @ret        : NA
*/
XStreamerConsumer::~XStreamerConsumer()
{

}

/*
@desc       : API to force keyframe of the specific video stream profile
@param      : Flag used to identify video stream profile, valid range is 0~3
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerConsumer::ForceKeyFrame(u16 stream_id)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :ForceKeyFrame called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/ForceKeyFrame&keyvalue=%d", stream_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return XSTREAMER_FAILURE;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - ForceKeyFrame\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :ForceKeyFrame end\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to initialize CURL
@param      : Stream ID
@ret        : CURL handle
*/
CURL* XStreamerConsumer::GetStreamBitrateConfigInitCurl( u16 stream_id)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :GetStreamBitrateConfigInitCurl called\n",__FILE__, __LINE__);

    CURL *curl_handle = NULL;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/GetStreamBitrateConfig&keyvalue=%d&", stream_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return curl_handle;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::StreamBitrateConfigCB); //registering callback function for reading the buffer
    curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, this);
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :GetStreamBitrateConfigInitCurl end\n",__FILE__, __LINE__);
    return curl_handle;
}

/*
@desc       : API to read the bitrate of the specific video stream profile
@param      : stream_id used to identify video stream profile, valid range is 0~3
            : bitrate to be set to the video stream profile
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::GetStreamBitRate(u16 stream_id, u32 &strmbitrate)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamBitRateConfig called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/GetStreamBitrate&keyvalue=%d&", stream_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }

    // Initialize CURL for reading the stream configuration
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::StreamBitrateCB); //registering callback function for reading the buffer
    curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, this);
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - GetStreamBitRate\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    // Return back the stream bitrate read from the Xstreamer
    strmbitrate = bitrate;

    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamBitRateConfig done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc   : API to read the source buffer resolution of specified buffer id
@param  : Flag used to identify buffer, valid range is 0~3
        : Flag to read the width
        : Flag to read the height
@ret    :  0: XSTREAMER_SUCCESS
        : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::GetSourceBufferResolution(u16 buffer_id, u32 &bufferwidth, u32 &bufferheight)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :GetSourceBufferResolution called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/GetSourceBufferResolution&keyvalue=%d&", buffer_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    /*the server is responding with an HTTP/0.9 response, which is a very old version of the HTTP protocol. By default, curl is set to only allow HTTP/1.0 and above.
    To allow curl to handle HTTP/0.9 responses, use the --http0.9 [CURLOPT_HTTP09_ALLOWED] option.*/
    curl_easy_setopt( curl_handle, CURLOPT_HTTP09_ALLOWED, 1L);
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::SourceBufferResolutionCB); //registering callback function for reading the buffer
    curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, this);
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - GetSourceBufferResolution\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Return the read values back
    bufferwidth = width;
    bufferheight = height;

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetSourceBufferResolution done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to set the source buffer resolution of specified buffer id
@param      : Flag used to identify buffer, valid range is 0~3
            : width
            : height
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetSourceBufferResolution(u16 buffer_id, u32 width, u32 height)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetSourceBufferResolution called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetSourceBufferResolution&keyvalue=%d&width=%lu&height=%lu&", buffer_id, width, height);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
#if (defined S5L) || (defined S2L35M)
    // Since libcurl 7.66.0, requires option CURLOPT_HTTP09_ALLOWED set to 1L to allow HTTP/0.9 responses.
    curl_easy_setopt( curl_handle, CURLOPT_HTTP09_ALLOWED, 1L);
#endif
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - Get stream config\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetSourceBufferResolution done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to initialize the CURL for reading stream configuration
@param      : Flag used to identify buffer, valid range is 0~3
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
CURL* XStreamerConsumer::GetStreamConfigInitCurl( u16 stream_id)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :GetStreamConfigInitCurl called\n",__FILE__, __LINE__);

    CURL *curl_handle = NULL;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/GetStreamConfig&keyvalue=%d&", stream_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init( );
    if(curl_handle ==  NULL) {
        return curl_handle;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt(curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::StreamConfigDataCB); //registering callback function for reading the buffer
    curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, this);
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamConfigInitCurl done\n",__FILE__, __LINE__);
    return curl_handle;
}

/*
@desc       : API to perfom the requested operation via CURL
@param      : Curl handle
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::PerformRequestedOperation(CURL *curl_handle)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : PerformRequestedOperation called\n",__FILE__, __LINE__);

    int res =0;
    res = curl_easy_perform( curl_handle );
    if ( CURLE_OK != res ) {
        fprintf( stderr, "curl_easy_perform() failed: %s\n",
        curl_easy_strerror( res ) );
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : PerformRequestedOperation done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to read the stream configuration of specified stream id
@param      : Flag used to identify buffer, valid range is 0~3
            : Stream configuration
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::GetStreamConfig(u16 consumer_id, stream_hal_stream_config *pconf)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamConfig called\n",__FILE__, __LINE__);

    CURL *curl_handle;

    // Initialize CURL for reading the stream configuration
    curl_handle = GetStreamConfigInitCurl(consumer_id);
    if( curl_handle == NULL ) {
        return XSTREAMER_FAILURE;
    }

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - Get stream config\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    // Return back the config data read from the Xstreamer
    if(NULL != pconf && NULL != strmConfig ) {
        pconf->stream_type = strmConfig->stream_type;
        pconf->width = strmConfig->width;
        pconf->height = strmConfig->height;
        pconf->frame_rate = strmConfig->frame_rate;
        pconf->gov_length = strmConfig->gov_length;
        pconf->profile = strmConfig->profile;
        pconf->quality_type = strmConfig->quality_type;
        pconf->quality_level = strmConfig->quality_level;
        pconf->bit_rate = strmConfig->bit_rate;
        pconf->map_buffer_id = strmConfig->map_buffer_id;
    }
    if( NULL != strmConfig) {
        free(strmConfig);
        strmConfig = NULL;
    }
#ifdef OPTIMIZED_PARSER
    if (NULL != configBuffer) {
        free(configBuffer);
        configBuffer = NULL;
	}
    //reset the buffer size
    configBufferSize = 0;
#endif

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) : GetStreamConfig done %d*%d fps %d\n", __FILE__, __LINE__, pconf->width, pconf->height, pconf->frame_rate);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to adjust the fps of the specific video stream profile
@param      : Flag used to identify video stream profile, valid range is 0~3
            : Frame rate to be set to the video stream profile
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerConsumer::SetStreamFPS(u16 stream_id, u32 fps)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetStreamFPS called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetStreamFPS&keyvalue=%d&FPS=%lu", stream_id, fps);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetStreamFPS\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamFPS done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to adjust the GOP of the specific video stream profile
@param      : Flag used to identify video stream profile, valid range is 0~3
            : GOP to be set to the video stream profile
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetStreamGOP(u16 stream_id, u32 gop)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetStreamGOP called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetStreamGOP&keyvalue=%d&GOP=%lu&", stream_id, gop);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetStreamGOP\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamGOP done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to initialize the CURL for updating the stream configuration
@param      : Flag used to identify buffer, valid range is 0~3
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
CURL* XStreamerConsumer::SetStreamConfigInitCurl(u16 stream_id, stream_hal_stream_config *pconf)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetStreamConfigInitCurl\n",__FILE__, __LINE__);

    CURL *curl_handle = NULL;
    CURLcode res;
    char startRequest[500];
    if(NULL == pconf) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) :SetStreamConfigInitCurl failed due to invalid configuration\n",__FILE__, __LINE__);
        return NULL;
    }
    sprintf( startRequest, "127.0.0.1:8010/SetStreamConfig&keyvalue=%d&streamtype=%d&width=%lu&height=%lu&framerate=%lu&govlength=%lu&profile=%lu&qualitytype=%lu&qualitylevel=%lu&bitrate=%lu&bufferId=%lu",
                                                                        stream_id,
                                                                        pconf->stream_type,
                                                                        pconf->width,
                                                                        pconf->height,
                                                                        pconf->frame_rate,
                                                                        pconf->gov_length,
                                                                        pconf->profile,
                                                                        pconf->quality_type,
                                                                        pconf->quality_level,
                                                                        pconf->bit_rate,
                                                                        pconf->map_buffer_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );

    //Empty CURL handle
    if( curl_handle ==  NULL ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) :SetStreamConfigInitCurl failed due to invalid curl handle\n",__FILE__, __LINE__);
        return curl_handle;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );


    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamConfigInitCurl done\n",__FILE__, __LINE__);
    return curl_handle;
}

/*
@desc       : API to set the stream configuration of the specific video stream profile
@param      : Flag used to identify video stream profile, valid range is 0~3
            : Stream Configuration
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetStreamConfig(u16 stream_id, stream_hal_stream_config *pconf)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamConfig called\n",__FILE__, __LINE__);

    CURL *curl_handle;

    // Initialize CURL for reading the stream configuration
    curl_handle = SetStreamConfigInitCurl(stream_id, pconf);
    if( curl_handle == NULL ) {
        return XSTREAMER_FAILURE;
    }

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetStreamConfig\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamConfig done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to initialize the CURL for updating the HDR mode
@param      : hdr mode to be set
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
CURL* XStreamerConsumer::SetHDRModeInitCurl(u16 hdr_mode )
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetHDRModeInitCurl\n",__FILE__, __LINE__);

    CURL *curl_handle = NULL;
    CURLcode res;
    char startRequest[500];

    sprintf( startRequest, "127.0.0.1:8010/SetHDRMode&keyvalue=%d", hdr_mode);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );

    //Empty CURL handle
    if( curl_handle ==  NULL ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) :SetHDRMode failed due to invalid curl handle\n",__FILE__, __LINE__);
        return curl_handle;
    }

    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );


    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetHDRModeInitCurl done\n",__FILE__, __LINE__);
    return curl_handle;
}

/*
@desc       : API to set the HDR mode in the device
@param      : hdr mode to be set
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetHDRMode(u16 hdr_mode)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetHRMode called\n",__FILE__, __LINE__);

    CURL *curl_handle;

    // Initialize CURL for reading the stream configuration
    curl_handle = SetHDRModeInitCurl(hdr_mode);
    if( curl_handle == NULL ) {
        return XSTREAMER_FAILURE;
    }

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetStreamConfig\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetHDRMode done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to set the bitrate of the specific video stream profile
@param      : Flag used to identify video stream profile, valid range is 0~3
            : Bitrate to be set to the video stream profile
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetStreamBitRate(u16 stream_id, u32 bitrate)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetStreamBitRate called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetStreamBitRate&keyvalue=%d&bitrate=%lu&", stream_id, bitrate);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetStreamBitRate\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamBitRate done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to get the audio stream configuration
@param      : Flag used to identify audio stream profile
            : Audio stream configuration
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::GetAudioStreamConfig(u16 stream_id, stream_hal_audio_config *pconf)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :GetAudioStreamConfig called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/GetAudioStreamConfig&keyvalue=%d&", stream_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init( );
    if(curl_handle ==  NULL) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::AudioStreamConfigDataCB); //registering callback function for reading the buffer
    curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, this);
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - GetAudioStreamConfig\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    // Return back the config data read from the Xstreamer
    if(NULL != pconf && NULL != strmAudioConfig) {
        pconf->audio_enable_flag = strmAudioConfig->audio_enable_flag;
        pconf->stream_type = strmAudioConfig->stream_type;
        pconf->sample_rate = strmAudioConfig->sample_rate;
    }

    if(NULL != strmAudioConfig) {
        free(strmAudioConfig);
        strmAudioConfig = NULL;
    }

#ifdef OPTIMIZED_PARSER
    if (NULL != configBuffer) {
        free(configBuffer);
        configBuffer = NULL;
    }
    //reset the buffer size
    configBufferSize = 0;
#endif

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetAudioStreamConfig done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to set the audio stream configuration
@param      : Flag used to identify audio stream profile
            : Audio stream configuration
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetAudioStreamConfig(u16 stream_id, stream_hal_audio_config *pconf)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetAudioStreamConfig called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetAudioStreamConfig&keyvalue=%d&audioenableflag=%d&streamtype=%d&samplerate=%lu",
                            stream_id,
                            pconf->audio_enable_flag,
                            pconf->stream_type,
                            pconf->sample_rate);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init( );
    if(curl_handle ==  NULL) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetAudioStreamConfig\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetAudioStreamConfig done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to get the stream bitrate configuration
@param      : Stream id
            : Stream bitrate configuration
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::GetStreamBitrateConfig( u16 consumer_id, stream_hal_bitrate_config* pbitrateConf)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetStreamBitrateConfig\n",__FILE__, __LINE__);

    //Set up the connection to xstreamer
    CURL* curl_handle = GetStreamBitrateConfigInitCurl(consumer_id);
    if(NULL == curl_handle) {
        return -1;
    }

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - GetAudioStreamConfig\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Copy the bitrate confgi data
    if( NULL != pbitrateConf ) {
        pbitrateConf->average_bitrate = strmBitrateConfig.average_bitrate;
        pbitrateConf->vbr_setting = strmBitrateConfig.vbr_setting;
        pbitrateConf->qp_min_on_I = strmBitrateConfig.qp_min_on_I;
        pbitrateConf->qp_max_on_I = strmBitrateConfig.qp_max_on_I;
        pbitrateConf->qp_min_on_P = strmBitrateConfig.qp_min_on_P;
        pbitrateConf->qp_max_on_P = strmBitrateConfig.qp_max_on_P;
        pbitrateConf->qp_min_on_B = strmBitrateConfig.qp_min_on_B;
        pbitrateConf->qp_max_on_B = strmBitrateConfig.qp_max_on_B;
        pbitrateConf->i_qp_reduce = strmBitrateConfig.i_qp_reduce; //1-10
        pbitrateConf->p_qp_reduce = strmBitrateConfig.p_qp_reduce; //1-10
        pbitrateConf->adapt_qp = strmBitrateConfig.adapt_qp; //0-4
        pbitrateConf->skip_flag = strmBitrateConfig.skip_flag; //bit 0-2
        pbitrateConf->q_qp_reduce = strmBitrateConfig.q_qp_reduce;
        pbitrateConf->qp_min_on_Q = strmBitrateConfig.qp_min_on_Q;
        pbitrateConf->qp_max_on_Q = strmBitrateConfig.qp_max_on_Q;
        pbitrateConf->log_q_num_minus_1 = strmBitrateConfig.log_q_num_minus_1;
        pbitrateConf->max_i_size_KB = strmBitrateConfig.max_i_size_KB;
        pbitrateConf->qp_min_on_C = strmBitrateConfig.qp_min_on_C;
        pbitrateConf->qp_max_on_C = strmBitrateConfig.qp_max_on_C;
        pbitrateConf->qp_min_on_D = strmBitrateConfig.qp_min_on_D;
        pbitrateConf->qp_max_on_D = strmBitrateConfig.qp_max_on_D;
        pbitrateConf->b_qp_reduce = strmBitrateConfig.b_qp_reduce;
        pbitrateConf->c_qp_reduce = strmBitrateConfig.c_qp_reduce;
        pbitrateConf->svbr_ness = strmBitrateConfig.svbr_ness;
        pbitrateConf->cbr_stable_br_fluctuation = strmBitrateConfig.cbr_stable_br_fluctuation;
        pbitrateConf->vbr_min_bitrate = strmBitrateConfig.vbr_min_bitrate;
        pbitrateConf->vbr_max_bitrate = strmBitrateConfig.vbr_max_bitrate;
    }
#ifdef OPTIMIZED_PARSER
    if (NULL != configBuffer) {
        free(configBuffer);
        configBuffer = NULL;
    }
    //reset the buffer size
    configBufferSize = 0;
#endif
    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamBitrateConfig is success\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to set the stream bitrate configuration
@param      : Stream id
            : Stream bitrate configuration
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetStreamBitrateConfig( u16 consumer_id, stream_hal_bitrate_config* pbitrateConf)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetStreamBitrateConfig\n",__FILE__, __LINE__);

    //Set up the connection to xstreamer
    CURL *curl_handle;
    CURLcode res;
    char startRequest[1000] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetStreamBitrateConfig&keyvalue=%d&average_bitrate=%lu&vbr_setting=%u&qp_min_on_I=%u&qp_max_on_I=%u&qp_min_on_P=%u&qp_max_on_P=%u&qp_min_on_B=%u&qp_max_on_B=%u&i_qp_reduce=%u&p_qp_reduce=%u&adapt_qp=%u&skip_flag=%u&q_qp_reduce=%u&qp_min_on_Q=%u&qp_max_on_Q=%u&log_q_num_minus_1=%u&max_i_size_KB=%u&qp_min_on_C=%u&qp_max_on_C=%u&qp_min_on_D=%u&qp_max_on_D=%u&b_qp_reduce=%u&c_qp_reduce=%u&svbr_ness=%u&cbr_stable_br_fluctuation=%u&vbr_min_bitrate=%u&vbr_max_bitrate=%u&",
                                                                    consumer_id,
                                                                    pbitrateConf->average_bitrate,
                                                                    pbitrateConf->vbr_setting,
                                                                    pbitrateConf->qp_min_on_I,
                                                                    pbitrateConf->qp_max_on_I,
                                                                    pbitrateConf->qp_min_on_P,
                                                                    pbitrateConf->qp_max_on_P,
                                                                    pbitrateConf->qp_min_on_B,
                                                                    pbitrateConf->qp_max_on_B,
                                                                    pbitrateConf->i_qp_reduce,
                                                                    pbitrateConf->p_qp_reduce,
                                                                    pbitrateConf->adapt_qp,
                                                                    pbitrateConf->skip_flag,
                                                                    pbitrateConf->q_qp_reduce,
                                                                    pbitrateConf->qp_min_on_Q,
                                                                    pbitrateConf->qp_max_on_Q,
                                                                    pbitrateConf->log_q_num_minus_1,
                                                                    pbitrateConf->max_i_size_KB,
                                                                    pbitrateConf->qp_min_on_C,
                                                                    pbitrateConf->qp_max_on_C,
                                                                    pbitrateConf->qp_min_on_D,
                                                                    pbitrateConf->qp_max_on_D,
                                                                    pbitrateConf->b_qp_reduce,
                                                                    pbitrateConf->c_qp_reduce,
                                                                    pbitrateConf->svbr_ness,
                                                                    pbitrateConf->cbr_stable_br_fluctuation,
                                                                    pbitrateConf->vbr_min_bitrate,
                                                                    pbitrateConf->vbr_max_bitrate
                                                                    );

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetStreamBitrateConfig\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamBitrateConfig is success\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to initialize the resource before read YUV/ME video frames
@param      : void
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::RAWInit(u16 buffer_id, bool bypass_gdmacopy)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Ivoked RAWInit\n",__FILE__, __LINE__);

    u32 bufferWidth =0;
    u32 bufferHeight =0;

    // Call RAWInit
    if( XSTREAMER_SUCCESS != XStreamerAgent::RAWInit(buffer_id, bypass_gdmacopy)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : RAWInit failed!!! \n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    GetSourceBufferResolution(buffer_id, bufferWidth, bufferHeight );
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Buffer_id %d width %d height %d\n", __FILE__, __LINE__, buffer_id, bufferWidth, bufferHeight);

    _yuvFrameSize   = bufferWidth * bufferHeight;
    _yuvFrameHeight = bufferHeight;
    _yuvFrameWidth  = bufferWidth;

    //Initialize the application YUV buffer
    if(NULL == appYUVFrameInfo) {

        appYUVFrameInfo = (frameInfoYUV *)malloc(1*sizeof(frameInfoYUV));
        if(NULL == appYUVFrameInfo) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
            return XSTREAMER_FAILURE;
        }

    }

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : RAWInit done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to read raw video frames
@param      : Flag used to identify source buffer
            : Flag used to identify data type, 0: YUV data, 1: ME data
@param(out) : structure to save the raw video frame information
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::ReadRAWFrame(u16 buffer_id, u16 data_type, stream_hal_raw_info* p_rawdata_frame_info, bool bypass_gdmacopy)
{
    xstreamerErr_t ret;
    //Check if frameInfoYuv is empty or not
    if (NULL == p_rawdata_frame_info) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : ReadRawFrame() failed. Stream hal raw buffer is NULL\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }
    ret = XStreamerAgent::ReadRAWFrame(buffer_id, data_type, p_rawdata_frame_info, bypass_gdmacopy);
    return ret;
}

#ifdef OPTIMIZED_PARSER
/*
@desc       : API to extract the video configuration buffer
@param      : Size of the config data
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer:: ExtractVideoConfigBuffer(size_t size)
{
    xstreamerErr_t ret = XSTREAMER_SUCCESS;
    u8 *tmpBuffer = configBuffer;

    if (0 == size || NULL == tmpBuffer) {
        RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : Size of config buffer is 0. Cannot extract the buffer !!!\n", __FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    // Extract each video configuration items from the buffer
    //Allocate memory for 'streamConfig'
    if (NULL == strmConfig) {
        strmConfig = (streamConfig*)malloc(1 * sizeof(streamConfig));
        if (NULL == strmConfig) {
            RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : Malloc failed for StreamConfig\n", __FILE__, __LINE__);
            return XSTREAMER_FAILURE;
        }
    }

    //stream_type
    memcpy((u8 *)(&strmConfig->stream_type), tmpBuffer, sizeof(strmConfig->stream_type));
    tmpBuffer += sizeof(strmConfig->stream_type);

    //width
    memcpy((u8 *)(&strmConfig->width), tmpBuffer, sizeof(strmConfig->width));
    tmpBuffer += sizeof(strmConfig->width);

    //height
    memcpy((u8 *)(&strmConfig->height), tmpBuffer, sizeof(strmConfig->height));
    tmpBuffer += sizeof(strmConfig->height);

    //framerate
    memcpy((u8 *)(&strmConfig->frame_rate), tmpBuffer, sizeof(strmConfig->frame_rate));
    tmpBuffer += sizeof(strmConfig->frame_rate);

    //gov length
    memcpy((u8 *)(&strmConfig->gov_length), tmpBuffer, sizeof(strmConfig->gov_length));
    tmpBuffer += sizeof(strmConfig->gov_length);

    //profile
    memcpy((u8 *)(&strmConfig->profile), tmpBuffer, sizeof(strmConfig->profile));
    tmpBuffer += sizeof(strmConfig->profile);

    //quality type
    memcpy((u8 *)(&strmConfig->quality_type), tmpBuffer, sizeof(strmConfig->quality_type));
    tmpBuffer += sizeof(strmConfig->quality_type);

    //quality level
    memcpy((u8 *)(&strmConfig->quality_level), tmpBuffer, sizeof(strmConfig->quality_level));
    tmpBuffer += sizeof(strmConfig->quality_level);

    //bit rate
    memcpy((u8 *)(&strmConfig->bit_rate), tmpBuffer, sizeof(strmConfig->bit_rate));
    tmpBuffer += sizeof(strmConfig->bit_rate);

    //map buffer id
    memcpy((u8 *)(&strmConfig->map_buffer_id), tmpBuffer, sizeof(strmConfig->map_buffer_id));

    return ret;
}

/*
@desc       : API to extract the audio configuration buffer
@param      : Size of the config data
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::ExtractAudioConfigBuffer(size_t size)
{
    xstreamerErr_t ret = XSTREAMER_SUCCESS;
    u8* tmpBuffer = configBuffer;

    if (0 == size || NULL == tmpBuffer) {
        RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : Size of config buffer is 0. Cannot extract the buffer !!!\n", __FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Allocate memory for audio config structure
    if (NULL == strmAudioConfig) {
        strmAudioConfig = (stream_hal_audio_config*)malloc(1 * sizeof(stream_hal_audio_config));
        if (NULL == strmAudioConfig) {
            RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : Malloc failed for strmAudioConfig\n", __FILE__, __LINE__);
            return -1;
        }
    }

    //enable flag
    memcpy((u8 *)(&strmAudioConfig->audio_enable_flag), tmpBuffer, sizeof(strmAudioConfig->audio_enable_flag));
    tmpBuffer += sizeof(strmAudioConfig->audio_enable_flag);

    //type
    memcpy((u8 *)(&strmAudioConfig->stream_type), tmpBuffer, sizeof(strmAudioConfig->stream_type));
    tmpBuffer += sizeof(strmAudioConfig->stream_type);

    //sample rate
    memcpy((u8 *)(&strmAudioConfig->sample_rate), tmpBuffer, sizeof(strmAudioConfig->sample_rate));
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to extract the bitrate configuration buffer
@param      : Size of the config data
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::ExtractBitrateConfigBuffer(size_t size)
{
    xstreamerErr_t ret = XSTREAMER_SUCCESS;
    u8* tmpBuffer = configBuffer;

    if (0 == size || NULL == tmpBuffer) {
        RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : Size of config buffer is 0. Cannot extract the buffer !!!\n", __FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //average bitrate
    memcpy((u8 *)(&strmBitrateConfig.average_bitrate), tmpBuffer, sizeof(strmBitrateConfig.average_bitrate));
    tmpBuffer += sizeof(strmBitrateConfig.average_bitrate);

    //vbr_setting
    memcpy((u8 *)(&strmBitrateConfig.vbr_setting), tmpBuffer, sizeof(strmBitrateConfig.vbr_setting));
    tmpBuffer += sizeof(strmBitrateConfig.vbr_setting);

    //qp_min_on_I
    memcpy((u8 *)(&strmBitrateConfig.qp_min_on_I), tmpBuffer, sizeof(strmBitrateConfig.qp_min_on_I));
    tmpBuffer += sizeof(strmBitrateConfig.qp_min_on_I);

    //qp_max_on_I
    memcpy((u8 *)(&strmBitrateConfig.qp_max_on_I), tmpBuffer, sizeof(strmBitrateConfig.qp_max_on_I));
    tmpBuffer += sizeof(strmBitrateConfig.qp_max_on_I);

    //qp_min_on_P
    memcpy((u8 *)(&strmBitrateConfig.qp_min_on_P), tmpBuffer, sizeof(strmBitrateConfig.qp_min_on_P));
    tmpBuffer += sizeof(strmBitrateConfig.qp_min_on_P);

    //qp_max_on_P
    memcpy((u8 *)(&strmBitrateConfig.qp_max_on_P), tmpBuffer, sizeof(strmBitrateConfig.qp_max_on_P));
    tmpBuffer += sizeof(strmBitrateConfig.qp_max_on_P);

    //qp_min_on_B
    memcpy((u8 *)(&strmBitrateConfig.qp_min_on_B), tmpBuffer, sizeof(strmBitrateConfig.qp_min_on_B));
    tmpBuffer += sizeof(strmBitrateConfig.qp_min_on_B);

    //qp_max_on_B
    memcpy((u8 *)(&strmBitrateConfig.qp_max_on_B), tmpBuffer, sizeof(strmBitrateConfig.qp_max_on_B));
    tmpBuffer += sizeof(strmBitrateConfig.qp_max_on_B);

    //i_qp_reduce
    memcpy((u8 *)(&strmBitrateConfig.i_qp_reduce), tmpBuffer, sizeof(strmBitrateConfig.i_qp_reduce));
    tmpBuffer += sizeof(strmBitrateConfig.i_qp_reduce);

    //p_qp_reduce
    memcpy((u8 *)(&strmBitrateConfig.p_qp_reduce), tmpBuffer, sizeof(strmBitrateConfig.p_qp_reduce));
    tmpBuffer += sizeof(strmBitrateConfig.p_qp_reduce);

    //adapt_qp
    memcpy((u8 *)(&strmBitrateConfig.adapt_qp), tmpBuffer, sizeof(strmBitrateConfig.adapt_qp));
    tmpBuffer += sizeof(strmBitrateConfig.adapt_qp);

    //skip_flag
    memcpy((u8 *)(&strmBitrateConfig.skip_flag), tmpBuffer, sizeof(strmBitrateConfig.skip_flag));
    tmpBuffer += sizeof(strmBitrateConfig.skip_flag);

    //q_qp_reduce
    memcpy((u8 *)(&strmBitrateConfig.q_qp_reduce), tmpBuffer, sizeof(strmBitrateConfig.q_qp_reduce));
    tmpBuffer += sizeof(strmBitrateConfig.q_qp_reduce);

    //qp_min_on_Q
    memcpy((u8 *)(&strmBitrateConfig.qp_min_on_Q), tmpBuffer, sizeof(strmBitrateConfig.qp_min_on_Q));
    tmpBuffer += sizeof(strmBitrateConfig.qp_min_on_Q);

    //qp_max_on_Q
    memcpy((u8 *)(&strmBitrateConfig.qp_max_on_Q), tmpBuffer, sizeof(strmBitrateConfig.qp_max_on_Q));
    tmpBuffer += sizeof(strmBitrateConfig.qp_max_on_Q);

    //log_q_num_minus_1
    memcpy((u8 *)(&strmBitrateConfig.log_q_num_minus_1), tmpBuffer, sizeof(strmBitrateConfig.log_q_num_minus_1));
    tmpBuffer += sizeof(strmBitrateConfig.log_q_num_minus_1);

    //max_i_size_KB
    memcpy((u8 *)(&strmBitrateConfig.max_i_size_KB), tmpBuffer, sizeof(strmBitrateConfig.max_i_size_KB));
    tmpBuffer += sizeof(strmBitrateConfig.max_i_size_KB);

    //qp_min_on_C
    memcpy((u8 *)(&strmBitrateConfig.qp_min_on_C), tmpBuffer, sizeof(strmBitrateConfig.qp_min_on_C));
    tmpBuffer += sizeof(strmBitrateConfig.qp_min_on_C);

    //qp_max_on_C
    memcpy((u8 *)(&strmBitrateConfig.qp_max_on_C), tmpBuffer, sizeof(strmBitrateConfig.qp_max_on_C));
    tmpBuffer += sizeof(strmBitrateConfig.qp_max_on_C);

    //qp_min_on_D
    memcpy((u8 *)(&strmBitrateConfig.qp_min_on_D), tmpBuffer, sizeof(strmBitrateConfig.qp_min_on_D));
    tmpBuffer += sizeof(strmBitrateConfig.qp_min_on_D);

    //qp_max_on_D
    memcpy((u8 *)(&strmBitrateConfig.qp_max_on_D), tmpBuffer, sizeof(strmBitrateConfig.qp_max_on_D));
    tmpBuffer += sizeof(strmBitrateConfig.qp_max_on_D);

    //b_qp_reduce
    memcpy((u8 *)(&strmBitrateConfig.b_qp_reduce), tmpBuffer, sizeof(strmBitrateConfig.b_qp_reduce));
    tmpBuffer += sizeof(strmBitrateConfig.b_qp_reduce);

    //c_qp_reduce
    memcpy((u8 *)(&strmBitrateConfig.c_qp_reduce), tmpBuffer, sizeof(strmBitrateConfig.c_qp_reduce));
    tmpBuffer += sizeof(strmBitrateConfig.c_qp_reduce);

    //svbr_ness
    memcpy((u8 *)(&strmBitrateConfig.svbr_ness), tmpBuffer, sizeof(strmBitrateConfig.svbr_ness));
    tmpBuffer += sizeof(strmBitrateConfig.svbr_ness);

    //cbr_stable_br_fluctuation
    memcpy((u8 *)(&strmBitrateConfig.cbr_stable_br_fluctuation), tmpBuffer, sizeof(strmBitrateConfig.cbr_stable_br_fluctuation));
    tmpBuffer += sizeof(strmBitrateConfig.cbr_stable_br_fluctuation);

    //vbr_min_bitrate
    memcpy((u8 *)(&strmBitrateConfig.vbr_min_bitrate), tmpBuffer, sizeof(strmBitrateConfig.vbr_min_bitrate));
    tmpBuffer += sizeof(strmBitrateConfig.vbr_min_bitrate);

    //vbr_max_bitrate
    memcpy((u8 *)(&strmBitrateConfig.vbr_max_bitrate), tmpBuffer, sizeof(strmBitrateConfig.vbr_max_bitrate));
    return XSTREAMER_SUCCESS;
}

#endif

/*
@desc       : API to read raw video frames
@param      : Flag used to identify source buffer
            : Flag used to identify data type, 0: YUV data, 1: ME data
@param(out) : structure to save the raw video frame information
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::ReadRAWFrame(u16 buffer_id, u16 data_type, frameInfoYUV *readFrameInfo, bool bypass_gdmacopy)
{
    xstreamerErr_t ret;
    //Check if frameInfoYuv is empty or not
    if (NULL == readFrameInfo) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : ReadRawFrame() failed. Application buffer is NULL\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }
    ret = ReadRAWFrame(buffer_id, data_type, &rawframeInfo, bypass_gdmacopy);

    if( ret == XSTREAMER_SUCCESS) {

        // Check if reallocation is need, if so reallocate application buffer
        if( (rawframeInfo.width * rawframeInfo.height) > _yuvFrameSize) {
            _yuvFrameSize = rawframeInfo.width * rawframeInfo.height;
            _yuvFrameHeight = rawframeInfo.width;
            _yuvFrameWidth  = rawframeInfo.height;
        }

        frameInfoYUV *data = (frameInfoYUV*)readFrameInfo;

        data->y_addr = (unsigned char*)rawframeInfo.y_addr;
        data->uv_addr = (unsigned char*)rawframeInfo.uv_addr;
        data->width = rawframeInfo.width;
        data->height = rawframeInfo.height;
        data->pitch = rawframeInfo.pitch;
        data->seq_num = rawframeInfo.seq_num;
        data->format = rawframeInfo.format;
        data->flag = rawframeInfo.flag;
        data->dsp_pts = rawframeInfo.dsp_pts;
        data->mono_pts = rawframeInfo.mono_pts;

        return XSTREAMER_SUCCESS;
    }//End -if check for empty rawframeInfo structure

    else {
        return ret;
    }
}

/*
@desc       : API to close the interface used to read YUV/ME video frames
@param      : void
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::RAWClose()
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked RAWClose\n",__FILE__, __LINE__);

    if( NULL != appYUVFrameInfo ) {
        free(appYUVFrameInfo);
        appYUVFrameInfo = NULL;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : RAWClose done\n",__FILE__, __LINE__);
    return XStreamerAgent::RAWClose();
}

#if 0
/*
@desc           : API to close the interface used to read YUV/ME video frames
@param          : void
@ret            :  0: XSTREAMER_SUCCESS
                : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::RAWClose(CURL * curl_handle)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : RAWClose called\n",__FILE__, __LINE__);

    //Close curl handle
    CurlCleanUp(curl_handle);
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : CurlCleanUp finished\n",__FILE__, __LINE__);

    // Release memory allocated for YUV
    free(frameInfoYuv->y_addr);
    frameInfoYuv->y_addr = NULL;

    free(frameInfoYuv->uv_addr);
    frameInfoYuv->uv_addr = NULL;

    free(frameInfoYuv);
    frameInfoYuv = NULL;

    free(appYUVFrameInfo->y_addr);
    appYUVFrameInfo->y_addr = NULL;

    free(appYUVFrameInfo->uv_addr);
    appYUVFrameInfo->uv_addr = NULL;

    free(appYUVFrameInfo);
    appYUVFrameInfo = NULL;

    free(intermediateFrameInfoYUV->y_addr);
    intermediateFrameInfoYUV->y_addr = NULL;

    free(intermediateFrameInfoYUV->uv_addr);
    intermediateFrameInfoYUV->uv_addr = NULL;

    free(intermediateFrameInfoYUV);
    intermediateFrameInfoYUV = NULL;

    //sem_destroy(&waitForYUV);

    return XSTREAMER_SUCCESS;
}
#endif

/*
@desc       : API to parse the data read from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        :  Size of the data with needed contents
*/
size_t XStreamerConsumer::EncodedStreamCB(char  *contents, size_t size, size_t nmemb, void *userp)
{
    size_t ret = 0;
    ret = static_cast <XStreamerConsumer*>(userp)->ParseH264Data(contents, size, nmemb, userp);
    return ret;
}

#ifdef OPTIMIZED_PARSER
/*
@desc       : API to copy to intermediate buffer
@param      : Size of the data
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::CopyToIntermediateBuffer(size_t size)
{
	u8 *tpframeBuffer = frameBuffer;
	u32 frameSize =0;

	if( (NULL == intermediateFrameInfo) || (NULL == intermediateFrameInfo->frame_ptr) ) {
		RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Intermediate video buffer is not available\n",__FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	// frame size
	memcpy((u8 *)(&frameSize), tpframeBuffer, sizeof(intermediateFrameInfo->frame_size));
	//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : frame size %d sizeof %d \n",__FILE__, __LINE__, frameSize, sizeof(intermediateFrameInfo->frame_size));

	if(frameSize > _encInterFrameSize) {
		u8 *ptr =(u8 *)realloc(intermediateFrameInfo->frame_ptr, sizeof(u8) * frameSize);
		if(NULL == ptr) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the intermediate buffer is failed for %d size\n",__FILE__, __LINE__, frameSize);
			return XSTREAMER_FAILURE;
		}
		else {
			intermediateFrameInfo->frame_ptr = ptr;
			intermediateFrameInfo->frame_size = frameSize;
			 _encInterFrameSize =frameSize;
			memset(intermediateFrameInfo->frame_ptr, 0, _encInterFrameSize);
		}
	}
	else {
		//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Memory already available in intermediate buffer for %d size _encInterFrameSize %d\n",__FILE__, __LINE__, frameSize, _encInterFrameSize);
		intermediateFrameInfo->frame_size = frameSize;
		memset(intermediateFrameInfo->frame_ptr, 0, _encInterFrameSize);
	}

	tpframeBuffer += sizeof(intermediateFrameInfo->frame_size);

	// frame
	memcpy(intermediateFrameInfo->frame_ptr, tpframeBuffer, intermediateFrameInfo->frame_size);
	tpframeBuffer += intermediateFrameInfo->frame_size;

	// stream id
	memcpy((u8 *)(&intermediateFrameInfo->stream_id), tpframeBuffer, sizeof(intermediateFrameInfo->stream_id));
	tpframeBuffer += sizeof(intermediateFrameInfo->stream_id);

	// stream type
	memcpy((u8 *)(&intermediateFrameInfo->stream_type), tpframeBuffer, sizeof(intermediateFrameInfo->stream_type));
	tpframeBuffer += sizeof(intermediateFrameInfo->stream_type);

	// pic type
	memcpy((u8 *)(&intermediateFrameInfo->pic_type), tpframeBuffer, sizeof(intermediateFrameInfo->pic_type));
	tpframeBuffer += sizeof(intermediateFrameInfo->pic_type);

	// frame no:
	memcpy((u8 *)(&intermediateFrameInfo->frame_num), tpframeBuffer, sizeof(intermediateFrameInfo->frame_num));
	tpframeBuffer += sizeof(intermediateFrameInfo->frame_num);

	// jpeg quality
	memcpy((u8 *)(&intermediateFrameInfo->jpeg_quality), tpframeBuffer, sizeof(intermediateFrameInfo->jpeg_quality));
	tpframeBuffer += sizeof(intermediateFrameInfo->jpeg_quality);

	// width
	memcpy((u8 *)(&intermediateFrameInfo->width), tpframeBuffer, sizeof(intermediateFrameInfo->width));
	tpframeBuffer += sizeof(intermediateFrameInfo->width);

	// height
	memcpy((u8 *)(&intermediateFrameInfo->height), tpframeBuffer, sizeof(intermediateFrameInfo->height));
	tpframeBuffer += sizeof(intermediateFrameInfo->height);

	// timestamp
	memcpy((u8 *)(&intermediateFrameInfo->frame_timestamp), tpframeBuffer, sizeof(intermediateFrameInfo->frame_timestamp));
	tpframeBuffer += sizeof(intermediateFrameInfo->frame_timestamp);

	// arm_pts
	memcpy((u8 *)(&intermediateFrameInfo->arm_pts), tpframeBuffer, sizeof(intermediateFrameInfo->arm_pts));
	tpframeBuffer += sizeof(intermediateFrameInfo->arm_pts);

	// dsp_pts
	memcpy((u8 *)(&intermediateFrameInfo->dsp_pts), tpframeBuffer, sizeof(intermediateFrameInfo->dsp_pts));
	//tpframeBuffer += sizeof(intermediateFrameInfo->dsp_pts);

	return XSTREAMER_SUCCESS;
}

/*
@desc       : API to copy to intermediate audio buffer
@param      : Size of the data
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::CopyToIntermediateAudioBuffer(size_t size)
{
	u8 *tpframeBuffer = audioFrameBuffer;
	u32 frameSize =0;

	if( (NULL == intermediateFrameInfoAudio) || (NULL == intermediateFrameInfoAudio->frame_ptr) ) {
		RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Intermediate Audio buffer is not available\n",__FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	// frame size
	memcpy((u8 *)(&frameSize), tpframeBuffer, sizeof(intermediateFrameInfoAudio->frame_size));
	//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : frame size %d sizeof %d \n",__FILE__, __LINE__, frameSize, sizeof(intermediateFrameInfoAudio->frame_size));

	if(frameSize > _encInterFrameSizeAudio) {
		u8 *ptr =(u8 *)realloc(intermediateFrameInfoAudio->frame_ptr, sizeof(u8) * frameSize);
		if(NULL == ptr) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the intermediate buffer is failed for %d size\n",__FILE__, __LINE__, frameSize);
			return XSTREAMER_FAILURE;
		}
		else {
			intermediateFrameInfoAudio->frame_ptr = ptr;
			intermediateFrameInfoAudio->frame_size = frameSize;
			 _encInterFrameSizeAudio =frameSize;
			memset(intermediateFrameInfoAudio->frame_ptr, 0, _encInterFrameSizeAudio);
		}
	}
	else {
		//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Memory already available in intermediate buffer for %d size _encInterFrameSizeAudio %d\n",__FILE__, __LINE__, frameSize, _encInterFrameSizeAudio);
		intermediateFrameInfoAudio->frame_size = frameSize;
		memset(intermediateFrameInfoAudio->frame_ptr, 0, _encInterFrameSizeAudio);
	}

	tpframeBuffer += sizeof(intermediateFrameInfoAudio->frame_size);

	// frame
	memcpy(intermediateFrameInfoAudio->frame_ptr, tpframeBuffer, intermediateFrameInfoAudio->frame_size);
	tpframeBuffer += intermediateFrameInfoAudio->frame_size;

	// stream id
	memcpy((u8 *)(&intermediateFrameInfoAudio->stream_id), tpframeBuffer, sizeof(intermediateFrameInfoAudio->stream_id));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->stream_id);

	// stream type
	memcpy((u8 *)(&intermediateFrameInfoAudio->stream_type), tpframeBuffer, sizeof(intermediateFrameInfoAudio->stream_type));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->stream_type);

	// pic type
	memcpy((u8 *)(&intermediateFrameInfoAudio->pic_type), tpframeBuffer, sizeof(intermediateFrameInfoAudio->pic_type));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->pic_type);

	// frame no:
	memcpy((u8 *)(&intermediateFrameInfoAudio->frame_num), tpframeBuffer, sizeof(intermediateFrameInfoAudio->frame_num));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->frame_num);

	// jpeg_quality
	memcpy((u8 *)(&intermediateFrameInfoAudio->jpeg_quality), tpframeBuffer, sizeof(intermediateFrameInfoAudio->jpeg_quality));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->jpeg_quality);

	// width
	memcpy((u8 *)(&intermediateFrameInfoAudio->width), tpframeBuffer, sizeof(intermediateFrameInfoAudio->width));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->width);

	// height
	memcpy((u8 *)(&intermediateFrameInfoAudio->height), tpframeBuffer, sizeof(intermediateFrameInfoAudio->height));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->height);

	// timestamp
	memcpy((u8 *)(&intermediateFrameInfoAudio->frame_timestamp), tpframeBuffer, sizeof(intermediateFrameInfoAudio->frame_timestamp));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->frame_timestamp);

	// arm_pts
	memcpy((u8 *)(&intermediateFrameInfoAudio->arm_pts), tpframeBuffer, sizeof(intermediateFrameInfoAudio->arm_pts));
	tpframeBuffer += sizeof(intermediateFrameInfoAudio->arm_pts);

	// dsp_pts
	memcpy((u8 *)(&intermediateFrameInfoAudio->dsp_pts), tpframeBuffer, sizeof(intermediateFrameInfoAudio->dsp_pts));
	//tpframeBuffer += sizeof(intermediateFrameInfoAudio->dsp_pts);

	return XSTREAMER_SUCCESS;
}
#endif //end OPTIMIZED_PARSER

/*
@desc       : API to parse the h264 data read from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        :  Size of the data with needed contents
*/
#ifdef OPTIMIZED_PARSER
size_t XStreamerConsumer::ParseH264Data( char  *contents, size_t size, size_t nmemb,
                                   void *userp )
{
	size_t realsize = size * nmemb;
	u32  contentSize = (u32)realsize;
	static int hasReadSize=0;

	//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : contentSize:%ld\n",__FILE__, __LINE__, contentSize);

	while(contentSize != 0 ) {

		switch (readIndex)
		{
			case 0:
				if( 0 ==  hasReadSize) {
					remLength =4;
					hasReadSize =1;
					cpyIndex  =0;
					receivedFrameSize =0;
				}

				//Reading the frame size from the contents
				if( remLength <= contentSize ) {
					memcpy( (u8 *)&receivedFrameSize + cpyIndex, contents, remLength );
					memmove( contents, contents+remLength,contentSize - remLength );
					contentSize -=remLength;
					remLength =0;
					cpyIndex =0;
					readIndex++;
					hasReadSize =0;
					//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Framesize:%ld\n",__FILE__, __LINE__, receivedFrameSize);
				}
				//Content is empty
				else if ( remLength > contentSize ) {
					memcpy( (u8 *)&receivedFrameSize + cpyIndex, contents, contentSize);
					cpyIndex += contentSize;
					remLength -= contentSize ;
					contentSize = 0;
				}
				break;

			case 1:
				if( 0 ==  hasReadSize) {
					remLength =receivedFrameSize;
					hasReadSize = 1;
					cpyIndex =0;

					if(receivedFrameSize > frameBufferSize) {
						u8 *ptr =(u8 *)realloc(frameBuffer, sizeof(u8) * receivedFrameSize);
						if(NULL == ptr) {
							RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the frame buffer is failed for %d size\n", __FILE__, __LINE__, receivedFrameSize);
						}
						else {
							frameBuffer =ptr;
							frameBufferSize =receivedFrameSize;
							//RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Allocation for the frame buffer is success for %d size\n", __FILE__, __LINE__, receivedFrameSize);
							memset(frameBuffer, 0, frameBufferSize);
						}
					}
					else {
						//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Set 0 to frameBuffer\n",__FILE__, __LINE__);
						memset(frameBuffer, 0, frameBufferSize);
					}
				}

				// Reading the frame
				if( remLength <= contentSize ) {
					memcpy(frameBuffer+cpyIndex, contents, remLength );
					memmove( contents, contents+remLength,contentSize - remLength );
					contentSize -= remLength;
					remLength = 0;
					cpyIndex =0 ;
					readIndex--;
					hasReadSize =0;

					mtxFrameInfo.lock();

					if( XSTREAMER_SUCCESS == CopyToIntermediateBuffer(receivedFrameSize) ) {

						// noone has read the frame yet and next frame is ready as well so, flush out the already written one byte from pipe
						if ((_isH264FrameReady == true) && (pfd[0] != -1)) {
							char rbuf[1]={0};
							read(pfd[0], rbuf, 1);
						}

						// write one byte to pipe now
						if (pfd[1] != -1) {
							char wbuf[1] = {0};
							write(pfd[1], wbuf, sizeof(wbuf));
						}
						_isH264FrameReady =true;

						static int p_frame_count = 0;
						if(intermediateFrameInfo->pic_type == 3) {
							//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : known frame type %d\n",__FILE__, __LINE__, intermediateFrameInfo->pic_type );
							p_frame_count++;
						}
						else if (intermediateFrameInfo->pic_type == 1) {
							//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : P-Frame Count = %d I-frame Count = 1\n",__FILE__, __LINE__, p_frame_count );
							p_frame_count = 0;
						}
						else {
							RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Unknown frame type %d\n",__FILE__, __LINE__, intermediateFrameInfo->pic_type );
						}
					}

					mtxFrameInfo.unlock();

					RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame extracted from buffer\n",__FILE__, __LINE__);
 				}
				//Content is empty
				else if ( remLength > contentSize ) {
					memcpy( frameBuffer+cpyIndex, contents, contentSize);
					remLength -= contentSize ;
					cpyIndex += contentSize ;
					contentSize = 0;
				}
		}
	}
	return realsize;
}

#else
size_t XStreamerConsumer::ParseH264Data( char  *contents, size_t size, size_t nmemb,
                                   void *userp )
{
    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize=0;

    //RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Received Buffer size :%d\n",__FILE__, __LINE__,realsize);

    /*int sem_value;
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Trying to lock Mutex ParseH264Data\n",__FILE__, __LINE__);
    mtxFrameInfo.lock();
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Mutex Locked ParseH264Data\n",__FILE__, __LINE__);*/
    // 1.Extracting frame size
    parse:
    if( 0 != contentSize && 0 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = 4;
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->frame_size) + cpyIndex, contents, remLength );
            //RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Copying Frame size :%d\n",__FILE__, __LINE__, frameInfo->frame_size);
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -=  remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Framesize:%ld\n",__FILE__, __LINE__,frameInfo->frame_size);
        }
        //Content is empty
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->frame_size)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }

        if(frameInfo->frame_size > _encConsumerFrameSize) {
            u8 *ptr =(u8 *)realloc(frameInfo->frame_ptr, sizeof(u8) * frameInfo->frame_size);
            if(NULL == ptr) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the consumer buffer is failed for %d size\n",__FILE__, __LINE__, frameInfo->frame_size);
            }
            else {
                frameInfo->frame_ptr = ptr;
                _encConsumerFrameSize = frameInfo->frame_size;
                memset(frameInfo->frame_ptr, 0, _encConsumerFrameSize);
            }
        }
        else {
            memset(frameInfo->frame_ptr, 0, _encConsumerFrameSize);
        }

    }//  End if- Extracting frame size

    // 2.Extracting frame
    if( 0 != contentSize && 1 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = frameInfo->frame_size;
            hasReadSize = 1;
        }
        // Reading the frame
        if( remLength <= contentSize ) {
            /*frameInfo->frame_ptr = (u8 *) realloc(frameInfo->frame_ptr, sizeof(u8) * frameInfo->frame_size );
            if(NULL != frameInfo->frame_ptr) {
            //RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Reallocated the consumer buffer to %d size\n",__FILE__, __LINE__, frameInfo->frame_size);
            }
            else {
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the consumer buffer is failed for %d size\n",__FILE__, __LINE__, frameInfo->frame_size);
            }*/
            memcpy( frameInfo->frame_ptr+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex =0 ;
            readIndex++;
            hasReadSize =0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame extracted from buffer\n",__FILE__, __LINE__);
        }
        //Content is empty
        else if ( remLength > contentSize ) {
            /*frameInfo->frame_ptr = (u8 *) realloc(frameInfo->frame_ptr,
            sizeof(u8) * frameInfo->frame_size);*/
            memcpy( frameInfo->frame_ptr+cpyIndex, contents, contentSize);
            remLength -= contentSize ;
            cpyIndex += contentSize ;
            contentSize = 0;
        }
    }// End if- Extracting frame

    // 3.Extracting stream_id
    if( 0 != contentSize && 2 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->stream_id));
            hasReadSize = 1;
        }
        //Read the stream ID
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->stream_id)+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize =0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : streamid:%d\n",__FILE__, __LINE__,frameInfo->stream_id);
        }
        //Empty content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->stream_id)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extracting stream_id

    // 4. Extracting stream_type
    if( 0 != contentSize && 3 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->stream_type));
            hasReadSize = 1;
        }
        //Reading the stream type
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->stream_type)+cpyIndex, contents, remLength ); //verify memcpy need to repoint the content address
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : streamtype:%d\n",__FILE__, __LINE__,frameInfo->stream_type);
        }
        //Empty content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)frameInfo->stream_type)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }//End if - Extracting stream type

    // 5. Extracting pic_type
    if( 0 != contentSize && 4 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->pic_type));
            hasReadSize = 1;
        }
        // Extract the picture type
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->pic_type)+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : pictype:%ld\n",__FILE__, __LINE__,frameInfo->pic_type);
        }
        //Empty content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->pic_type)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extracting pic_type

    // 6.Extracting frame_num
    if( 0 != contentSize && 5 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->frame_num) );
            hasReadSize = 1;
        }
        //Read the frame number
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->frame_num)+cpyIndex, contents, remLength ); //verify memcpy need to repoint the content address
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : frame_num:%ld\n",__FILE__, __LINE__,frameInfo->frame_num);
        }
        // Empty content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->frame_num)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extracting frame_num

    // 7. Extracting jpeg_quality
    if( 0 != contentSize && 6 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->jpeg_quality) );
            hasReadSize = 1;
        }
        //Read the JPEG quality
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->jpeg_quality)+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : jpegqlty:%ld\n",__FILE__, __LINE__,frameInfo->jpeg_quality);
        }

        //Empty content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->jpeg_quality)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extract JPEG quality

    // 8. Extracting width
    if( 0 != contentSize && 7 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->width) );
            hasReadSize = 1;
        }
        //Read the Width
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->width)+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : width:%ld\n",__FILE__, __LINE__,frameInfo->width);
        }
        //Empty content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->width)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }//End if - Extracting width

    // 9. Extracting height
    if( 0 != contentSize && 8 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->height) );
            hasReadSize = 1;
        }
        //Read the height
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->height)+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Height:%ld\n",__FILE__, __LINE__,frameInfo->height);
        }
        //Empty Content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->height)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extracting height

    // 10. Extracting timestamp
    if( 0 != contentSize && 9 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (sizeof(frameInfo->frame_timestamp) );
            hasReadSize = 1;
        }
        //Read the height
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->frame_timestamp)+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            //RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : timestamp:%lu\n",__FILE__, __LINE__,frameInfo->frame_timestamp);
        }
        //Empty Content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->frame_timestamp)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extracting timestamp

    // 11. Extracting arm_pts
    if( 0 != contentSize && 10 == readIndex ) {
        if( 0 ==  hasReadSize) {
            remLength = (8 );
            hasReadSize = 1;
        }
        //Read arm_pts
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->arm_pts)+cpyIndex, contents, remLength );
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : arm_pts:%lld\n",__FILE__, __LINE__,frameInfo->arm_pts);
        }
        //Empty Content
        else if ( remLength > contentSize ) {
            memcpy( ((u8 *)&frameInfo->arm_pts)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if -Extracting arm_pts

    // 11.Extracting dsp_pts
    if( 0 != contentSize && 11 == readIndex ) {
        if( 0 ==  hasReadSize) {
        remLength = (8 );
        hasReadSize = 1;
        }

        //Read the dsp_pts
        if( remLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfo->dsp_pts)+cpyIndex, contents, remLength ); //verify memcpy need to repoint the content address
            memmove( contents, contents+remLength,contentSize - remLength );
            contentSize -= remLength;
            remLength = 0;
            cpyIndex  = 0;
            readIndex = 0;
            hasReadSize = 0;

            #if 0
            if(sem_getvalue(&waitForH264, &sem_value) == 0 && sem_value <= 0) {
            sem_post(&waitForH264);
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Posted semaphore &waitForH264 sem_value %d frameInfo->frame_size %d\n",__FILE__, __LINE__, sem_value, frameInfo->frame_size);
            mtxFrameInfo.unlock();
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Unlocked Mutex mtxFrameInfo ParseH264Data\n",__FILE__, __LINE__);
            clock_gettime(CLOCK_REALTIME, &tm);
            tm.tv_nsec += 30000000;
            sem_timedwait(&waitForReader, &tm);
            }
            else {
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Error in receiving the value of semaphore waitForH264, sem_value %d\n",__FILE__, __LINE__, sem_value);
            }
            #endif

            mtxFrameInfo.lock();

            if( (frameInfo != NULL) && (frameInfo->frame_ptr != NULL) && (intermediateFrameInfo != NULL) ) {

                if(frameInfo->frame_size > _encInterFrameSize) {
                    u8 *ptr =(u8 *)realloc(intermediateFrameInfo->frame_ptr, sizeof(u8) * frameInfo->frame_size);
                    if(NULL == ptr) {
                        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the intermediate buffer is failed for %d size\n",__FILE__, __LINE__, frameInfo->frame_size);
                    }
                    else {
                    intermediateFrameInfo->frame_ptr = ptr;
                    _encInterFrameSize =frameInfo->frame_size;
                    memset(intermediateFrameInfo->frame_ptr, 0, _encInterFrameSize);
                    }
                }
                else {
                    memset(intermediateFrameInfo->frame_ptr, 0, _encInterFrameSize);
                }

                if(intermediateFrameInfo->frame_ptr == NULL) {
                    mtxFrameInfo.unlock();
                }
                else {

                    intermediateFrameInfo->stream_id = frameInfo->stream_id;
                    intermediateFrameInfo->stream_type = frameInfo->stream_type;
                    intermediateFrameInfo->pic_type = frameInfo->pic_type;

                    memcpy( intermediateFrameInfo->frame_ptr, frameInfo->frame_ptr, frameInfo->frame_size );
                    intermediateFrameInfo->frame_num  = frameInfo->frame_num;
                    intermediateFrameInfo->frame_size  = frameInfo->frame_size;
                    intermediateFrameInfo->jpeg_quality  = frameInfo->jpeg_quality;
                    intermediateFrameInfo->width  = frameInfo->width;
                    intermediateFrameInfo->height  = frameInfo->height;
                    intermediateFrameInfo->frame_timestamp  = frameInfo->frame_timestamp;
                    intermediateFrameInfo->arm_pts  = frameInfo->arm_pts;
                    intermediateFrameInfo->dsp_pts  = frameInfo->dsp_pts;

                    static int frame_not_read =0;
                    // noone has read the frame yet and next frame is ready as well so, flush out the already written one byte from pipe
                    if ((_isH264FrameReady == true) && (pfd[0] != -1)) {
                        frame_not_read++;
                        char rbuf[1]={0};
                        read(pfd[0], rbuf, 1);
                    }

                    // write one byte to pipe now
                    if (pfd[1] != -1) {
                        char wbuf[1] = {0};
                        write(pfd[1], wbuf, sizeof(wbuf));
                    }
                    _isH264FrameReady =true;

                    static int p_frame_count = 0;
                    if(frameInfo->pic_type == 3) {
                        p_frame_count++;
                    }
                    else if (frameInfo->pic_type == 1) {
                        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : P-Frame Count = %d I-frame Count = 1 frame_not_read =%d\n",__FILE__, __LINE__, p_frame_count, frame_not_read );
                        p_frame_count = 0;
                        frame_not_read = 0;
                    }
                    else {
                        RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Unknown frame type %d\n",__FILE__, __LINE__, frameInfo->pic_type );
                    }

                    mtxFrameInfo.unlock();
                }
            }
            else {
                mtxFrameInfo.unlock();
            }

            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : dsp_pts:%lld\n",__FILE__, __LINE__,frameInfo->dsp_pts);
            if(0 != contentSize){
                goto parse;
            }
        }
        // Empty Content
        else if ( remLength > contentSize ){
            memcpy( ((u8 *)&frameInfo->dsp_pts)+cpyIndex, contents, contentSize);
            cpyIndex += contentSize;
            remLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extracting dsp_pts
	//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Unlocked Mutex mtxFrameInfo ParseH264Data\n",__FILE__, __LINE__);
	//mtxFrameInfo.unlock();
	//clock_gettime(CLOCK_REALTIME, &tm);
	//tm.tv_nsec += 50000000;
	//sem_timedwait(&waitForReader, &tm);
	return realsize;
}
#endif //end OPTIMIZED_PARSER

/*
@desc       : API to parse the data read from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        : Size of the data with needed contents
*/
size_t XStreamerConsumer::RAWStreamCB(char *contents, size_t size, size_t nmemb, void *userp)
{
    //RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked  Raw Stream calll back method for data of size %d\n", __FILE__, __LINE__, size*nmemb);
    size_t ret = 0;
    ret = static_cast <XStreamerConsumer*>(userp)->ParseRawYuvData(contents, size, nmemb, userp);
    return ret;
}

/*
@desc       : API to parse the YUV data from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        :  Size of the data with needed contents
*/
size_t XStreamerConsumer::ParseRawYuvData( char  *contents, size_t size, size_t nmemb,
                                   void *userp )
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Parsing RawYuv data\n",__FILE__, __LINE__);
    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Received buffer size is:%d\n",__FILE__, __LINE__,realsize);
    static int yuvHasReadSize=0;

    // 1.Extracting width
    yuvtop:
    if( 0 != contentSize && 0 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = sizeof(frameInfoYuv->width);
            yuvHasReadSize = 1;
        }

        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->width, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex++;
            yuvHasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : width:%ld\n",__FILE__, __LINE__,frameInfoYuv->width);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->width)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting width

    if( 0 != contentSize && 1 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = sizeof( frameInfoYuv->height );
            yuvHasReadSize = 1;
        }

        //Reading the height from the content buffer
        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->height, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex++;
            yuvHasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : height:%ld\n",__FILE__, __LINE__,frameInfoYuv->height);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->height)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting the height from content buffer

    // 2.Extracting y_add
    if( 0 != contentSize && 2 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = frameInfoYuv->width * frameInfoYuv->height ;
            yuvHasReadSize = 1;
        }

        // Reading the y_addr
        if( yuvRemLength <= contentSize ) {
            /*frameInfoYuv->y_addr = (u8 *) realloc(frameInfoYuv->y_addr,
            sizeof(u8) * (frameInfoYuv->width * frameInfoYuv->height)  );*/
            memcpy( frameInfoYuv->y_addr+yuvCpyIndex, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -= yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex =0 ;
            yuvRemLength++;
            yuvHasReadSize =0;
            yuvReadIndex++;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame extracted from buffer\n",__FILE__, __LINE__);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            /*frameInfoYuv->y_addr = (u8 *) realloc(frameInfoYuv->y_addr,
            sizeof(u8) * (frameInfoYuv->width * frameInfoYuv->height) );*/
            memcpy( frameInfoYuv->y_addr+yuvCpyIndex, contents, contentSize);
            yuvRemLength -= contentSize ;
            yuvCpyIndex += contentSize ;
            contentSize = 0;
        }
    }// End if- Extracting y_addr


    // 2.Extracting uv_addr
    if( 0 != contentSize && 3 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = frameInfoYuv->width * frameInfoYuv->height /2 ;
            yuvHasReadSize = 1;
        }

        // Reading the frame
        if( yuvRemLength <= contentSize ) {
            frameInfoYuv->uv_addr = (u8 *) realloc(frameInfoYuv->uv_addr,
            sizeof(u8) * ( (frameInfoYuv->width * frameInfoYuv->height)/2 ) );
            memcpy( frameInfoYuv->uv_addr+yuvCpyIndex, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -= yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex =0 ;
            yuvRemLength++;
            yuvHasReadSize =0;
            yuvReadIndex++;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame extracted from buffer\n",__FILE__, __LINE__);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            frameInfoYuv->uv_addr = (u8 *) realloc(frameInfoYuv->uv_addr,
            sizeof(u8) * ( (frameInfoYuv->width * frameInfoYuv->height)/2 ) );
            memcpy( frameInfoYuv->uv_addr+yuvCpyIndex, contents, contentSize);
            yuvRemLength -= contentSize ;
            yuvCpyIndex += contentSize ;
            contentSize = 0;
        }
    }// End if- Extracting uv_addr

    if( 0 != contentSize && 4 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = sizeof( frameInfoYuv->pitch );
            yuvHasReadSize = 1;
        }

        //Reading the pitch from the contents
        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->pitch, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex++;
            yuvHasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : pitch:%ld\n",__FILE__, __LINE__,frameInfoYuv->pitch);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->pitch)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting pitch

    if( 0 != contentSize && 5 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = sizeof( frameInfoYuv->seq_num );
            yuvHasReadSize = 1;
        }

        //Reading the seq_num from the contents
        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->seq_num, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex++;
            yuvHasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : seq_num:%ld\n",__FILE__, __LINE__,frameInfoYuv->seq_num);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->seq_num)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting seq_num

    if( 0 != contentSize && 6 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = sizeof( frameInfoYuv->format );
            yuvHasReadSize = 1;
        }

        //Reading the format from the contents
        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->format, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex++;
            yuvHasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : format:%ld\n",__FILE__, __LINE__,frameInfoYuv->format);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->format)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting format

    if( 0 != contentSize && 7 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = sizeof( frameInfoYuv->flag );
            yuvHasReadSize = 1;
        }

        //Reading the flag from the contents
        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->flag, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex++;
            yuvHasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : flag:%ld\n",__FILE__, __LINE__,frameInfoYuv->flag);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->flag)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting format

    if( 0 != contentSize && 8 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
            yuvRemLength = sizeof( frameInfoYuv->dsp_pts );
            yuvHasReadSize = 1;
        }

        //Reading the dsp_pts from the contents
        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->dsp_pts, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex++;
            yuvHasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : dsp_pts:%lld\n",__FILE__, __LINE__,frameInfoYuv->dsp_pts);
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->dsp_pts)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting dsp_pts

    if( 0 != contentSize && 9 == yuvReadIndex ) {
        if( 0 ==  yuvHasReadSize) {
        yuvRemLength = sizeof( frameInfoYuv->mono_pts );
        yuvHasReadSize = 1;
        }

        //Reading the mono-pts from the contents
        if( yuvRemLength <= contentSize ) {
            memcpy( &frameInfoYuv->mono_pts, contents, yuvRemLength );
            memmove( contents, contents+yuvRemLength,contentSize - yuvRemLength );
            contentSize -=  yuvRemLength;
            yuvRemLength = 0;
            yuvCpyIndex  = 0;
            yuvReadIndex =0;
            yuvHasReadSize = 0;

            // a. Get the lock to access the intermediate buffer
            mtxYUVFrameInfo.lock();

            // b. Copy the frame from frameInfoYUV to intermediate buffer
            if( (NULL != frameInfoYuv) &&
            (NULL != frameInfoYuv->y_addr) &&
            (NULL != frameInfoYuv->uv_addr) &&
            (NULL != intermediateFrameInfoYUV)) {
                if( (frameInfoYuv->height * frameInfoYuv->width) > _yuvFrameSize) { // Check if the framesize calculated during streamInitYUV is correct or not
                    u8 *yptr =(u8 *)realloc(intermediateFrameInfoYUV->y_addr, sizeof(u8) * (frameInfoYuv->width *  frameInfoYuv->height));
                    u8 *uvptr =(u8 *)realloc(intermediateFrameInfoYUV->uv_addr, sizeof(u8) * ((frameInfoYuv->width * frameInfoYuv->height)/2));
                    if( (NULL == yptr) || (NULL == uvptr) ) {
                        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the intermediate YUV buffer is failed for %d size\n",__FILE__, __LINE__, (frameInfoYuv->width * frameInfoYuv->height));
                    }
                    else {
                        intermediateFrameInfoYUV->y_addr = yptr;
                        intermediateFrameInfoYUV->uv_addr = uvptr;
                        memset(intermediateFrameInfoYUV->y_addr, 0, (frameInfoYuv->width * frameInfoYuv->height));
                        memset(intermediateFrameInfoYUV->uv_addr, 0, (frameInfoYuv->width * frameInfoYuv->height)/2);
                    }
                }// End -if FrameSizeCheck
                else {
                    memset(intermediateFrameInfoYUV->y_addr, 0, (frameInfoYuv->width * frameInfoYuv->height));
                    memset(intermediateFrameInfoYUV->uv_addr, 0, (frameInfoYuv->width * frameInfoYuv->height)/2);
                }

                if( (NULL == intermediateFrameInfoYUV->y_addr) || NULL == (intermediateFrameInfoYUV->uv_addr)) {
                    RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : YADDR and UVADDR of intermediate buffer is NULL",__FILE__, __LINE__);
                    mtxYUVFrameInfo.unlock();
                }
                else {
                    _isYUVFrameReady = true;
                    memcpy( intermediateFrameInfoYUV->y_addr, frameInfoYuv->y_addr, (frameInfoYuv->width * frameInfoYuv->height));
                    memcpy( intermediateFrameInfoYUV->uv_addr, frameInfoYuv->uv_addr, (frameInfoYuv->width * frameInfoYuv->height)/2);
                    intermediateFrameInfoYUV->width = frameInfoYuv->width;
                    intermediateFrameInfoYUV->height = frameInfoYuv->height;
                    intermediateFrameInfoYUV->pitch = frameInfoYuv->pitch;
                    intermediateFrameInfoYUV->seq_num = frameInfoYuv->seq_num;
                    intermediateFrameInfoYUV->format = frameInfoYuv->format;
                    intermediateFrameInfoYUV->flag = frameInfoYuv->flag;
                    intermediateFrameInfoYUV->dsp_pts = frameInfoYuv->dsp_pts;
                    intermediateFrameInfoYUV->mono_pts = frameInfoYuv->mono_pts;
                    mtxYUVFrameInfo.unlock();
                }
            }// End if - NULL Check for frame
            else {
                mtxYUVFrameInfo.unlock();
            }

            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : mono_pts:%lld\n",__FILE__, __LINE__,frameInfoYuv->mono_pts);
            if( 0 != contentSize ) {
                goto yuvtop;
            }
        }

        //Content is empty
        else if ( yuvRemLength > contentSize ) {
            memcpy( (&frameInfoYuv->mono_pts)+yuvCpyIndex, contents, contentSize);
            yuvCpyIndex += contentSize;
            yuvRemLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting mono_pts
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseData done\n",__FILE__, __LINE__);
    return realsize;
}

/**
 * @brief : Initialize for reading the frame from specific encoded stream
 * @param : streamid, av_glag and format(0 for yuv and 1 for H264 );
 * @ret   : return file descriptor
 */
s32 XStreamerConsumer::StreamInit( int stream_id, int format, int av_flag )
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Format: %d stream_id %d\n",__FILE__, __LINE__,format,stream_id);

    bool hasAllocated =true;
    _isH264FrameReady =false;
    _encInterFrameSize =H264_FRAME_SIZE;
    _encAppFrameSize =H264_FRAME_SIZE;

    _encInterFrameSizeAudio =AUDIO_FRAME_SIZE;

    _avFlag |=av_flag;

#ifdef OPTIMIZED_PARSER
    frameBufferSize = sizeof(frameInfoH264) + (sizeof(u8) * H264_FRAME_SIZE);
    audioFrameBufferSize = sizeof(frameInfoH264) + (sizeof(u8) * AUDIO_FRAME_SIZE);
#else
    _encConsumerFrameSize =H264_FRAME_SIZE;
    _encConsumerFrameSizeAudio =AUDIO_FRAME_SIZE;
#endif

    //for thread synchronization
    SyncInit(av_flag);

    if(NULL == appFrameInfo) {
        appFrameInfo =(frameInfoH264 *)malloc(1* sizeof(frameInfoH264)); //Allocating memory for frameInfoH264
        if(NULL == appFrameInfo) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
            hasAllocated =false;
        }

        appFrameInfo->frame_ptr =(u8 *) malloc( sizeof(u8)* _encAppFrameSize); //Allocating memory for buffer pointer
        if (NULL == appFrameInfo->frame_ptr ){
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
            hasAllocated =false;
        }
    }

    if( (av_flag & XSTREAM_VIDEO_FLAG) && (NULL == intermediateFrameInfo) ) {
        intermediateFrameInfo =(frameInfoH264 *)malloc(1* sizeof(frameInfoH264)); //Allocating memory for frameInfoH264
        if (NULL == intermediateFrameInfo ){
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
            hasAllocated =false;
        }

        intermediateFrameInfo->frame_ptr =(u8 *) malloc( sizeof(u8)* _encInterFrameSize); //Allocating memory for buffer pointer
        if (NULL == intermediateFrameInfo->frame_ptr ){
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
            hasAllocated =false;
        }
    }

    if( (av_flag & XSTREAM_AUDIO_FLAG) && (NULL == intermediateFrameInfoAudio) ) {
        intermediateFrameInfoAudio =(frameInfoH264 *)malloc(1* sizeof(frameInfoH264)); //Allocating memory for frameInfoH264 audio
        if (NULL == intermediateFrameInfoAudio ){
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
            hasAllocated =false;
        }

        intermediateFrameInfoAudio->frame_ptr =(u8 *) malloc( sizeof(u8)* _encInterFrameSizeAudio); //Allocating memory for buffer pointer
        if (NULL == intermediateFrameInfoAudio->frame_ptr ){
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
            hasAllocated =false;
        }
    }

    if (!hasAllocated) {
        // release all the resources and return
        ReleaseResources(av_flag);
        SyncClose(av_flag);
        return -1;
    }

    if (pfd[0] == -1 && pfd[1] == -1) {
        //create pipe and return its one end point(read fd)
        pipe(pfd);

        if (fcntl(pfd[0], F_SETFL, O_NONBLOCK) < 0) {
            RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Error in setting the read end of PIPE(%d<------%d) to non blocking mode\n", __FILE__, __LINE__, pfd[0], pfd[1]);
        }
        else {
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Set the read end of PIPE(%d<------%d) to non blocking mode\n", __FILE__, __LINE__, pfd[0], pfd[1]);
        }

        if (fcntl(pfd[1], F_SETFL, O_NONBLOCK) < 0) {
            RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Error in setting the write end of PIPE(%d<------%d) to non blocking mode\n", __FILE__, __LINE__, pfd[0], pfd[1]);
        }
        else {
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Set the write end of PIPE(%d<------%d) to non blocking mode\n", __FILE__, __LINE__, pfd[0], pfd[1]);
        }
    }

    if ( STREAM_HAL_SUCCESS != StartStream( (s32)stream_id, format, av_flag, pfd[0] )) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to create thread\n",__FILE__, __LINE__);
        // release all the resources and return
        ReleaseResources(av_flag);
        SyncClose(av_flag);
        return -1;
    }

    //wait for A/V threads to start
    SyncTimedWait((time_t)1000, av_flag);

    if (IsConsumerThreadsActive()) {
        RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream initialization success and assigned id %d\n",__FILE__, __LINE__, pfd[0]);
        return pfd[0];
    }
    else {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Stream initialization failed for stream id(%d)\n",__FILE__, __LINE__, stream_id);
        ReleaseResources(av_flag);
        return -1;
    }
}

#if 0
/**
 * @brief : Initialize curl instances
 * @param : streamid, av_glag and format(0 for yuv and 1 for h264 );
 * @ret   : return curl_handle on success
 */
xstreamerErr_t XStreamerConsumer::RAWInit(int buffer_id,int format, int av_flag  )
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Format: %d stream_id %d\n", __FILE__, __LINE__, format, buffer_id);

    unsigned int bufferWidth =0;
    unsigned int bufferHeight =0;

    GetSourceBufferResolution(buffer_id, bufferWidth, bufferHeight );
    std::cout << "Width " << bufferWidth << " Height " << bufferHeight << "\n";
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Format: %d stream_id %d width %d height %d\n", __FILE__, __LINE__, format, buffer_id, bufferWidth, bufferHeight);

    _yuvFrameSize = bufferWidth * bufferHeight;
    _yuvFrameHeight = bufferHeight;
    _yuvFrameWidth = bufferWidth;

    //sem_init(&waitForYUV, 0, 0);
    if(NULL == frameInfoYuv) {
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :frameInfoYuv is NULL \n", __FILE__, __LINE__);

        frameInfoYuv = (frameInfoYUV *)malloc(1*sizeof(frameInfoYUV));
        if (NULL == frameInfoYuv) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n", __FILE__, __LINE__);
        }

        frameInfoYuv->y_addr =(u8 *) malloc(sizeof(u8)* _yuvFrameSize);
        if(NULL == frameInfoYuv->y_addr) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }

        frameInfoYuv->uv_addr =(u8 *) malloc(sizeof(u8)* _yuvFrameSize);
        if(NULL == frameInfoYuv->uv_addr) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }
    }

    if(NULL == appYUVFrameInfo) {

        appYUVFrameInfo = (frameInfoYUV *)malloc(1*sizeof(frameInfoYUV));
        if(NULL == appYUVFrameInfo) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }

        appYUVFrameInfo->y_addr =(u8 *) malloc(sizeof(u8)* _yuvFrameSize);
        if(NULL == appYUVFrameInfo->y_addr) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }

        appYUVFrameInfo->uv_addr =(u8 *) malloc(sizeof(u8)* _yuvFrameSize/2);// uv frame is half the size of y fram// uv frame is half the size of y framee
        if(NULL == appYUVFrameInfo->uv_addr) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }
    }

    if(NULL == intermediateFrameInfoYUV) {

        intermediateFrameInfoYUV = (frameInfoYUV *)malloc(1*sizeof(frameInfoYUV));
        if(NULL == intermediateFrameInfoYUV) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }

        intermediateFrameInfoYUV->y_addr =(u8 *) malloc(sizeof(u8)* _yuvFrameSize);
        if(NULL == intermediateFrameInfoYUV->y_addr) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }

        intermediateFrameInfoYUV->uv_addr =(u8 *) malloc(sizeof(u8)* _yuvFrameSize/2);// uv frame is half the size of y fram// uv frame is half the size of y frame
        if(NULL == intermediateFrameInfoYUV->uv_addr) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
        }
    }

    if ( STREAM_HAL_SUCCESS != StartStream( (s32)buffer_id, format, av_flag, 0) ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to start raw frame\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    return XSTREAMER_SUCCESS;
}
#endif

/**
 * @brief : to allocate resources for consumer thread
 * @param : isAudio flag
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
xstreamerErr_t XStreamerConsumer::AllocateConsumerResources(bool isAudio)
{

#ifdef OPTIMIZED_PARSER
	if (!isAudio) {
		// allocate memory for video buffer
		u32 frBufSize = sizeof(frameInfoH264) + (sizeof(u8) * H264_FRAME_SIZE);

		if(NULL == frameBuffer) {
			frameBuffer = (u8 *) malloc(frBufSize);
			if(NULL == frameBuffer) {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory for %d\n",__FILE__, __LINE__, frBufSize);
				return XSTREAMER_FAILURE;
			}
			else {
				RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Allocate memory for %d\n",__FILE__, __LINE__, frBufSize);
			}
		}
	}
	else {
		// allocate memory for audio
		u32 audioFrBufSize = sizeof(frameInfoH264) + (sizeof(u8) * AUDIO_FRAME_SIZE);

		if(NULL == audioFrameBuffer) {
			audioFrameBuffer = (u8 *) malloc(audioFrBufSize);
			if(NULL == audioFrameBuffer) {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory for %d\n",__FILE__, __LINE__, audioFrBufSize);
				return XSTREAMER_FAILURE;
			}
			else {
				RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Allocate memory for %d\n",__FILE__, __LINE__, audioFrBufSize);
			}
		}
	}
	return XSTREAMER_SUCCESS;
#else
	if (!isAudio) {

		// allocate memory for video frame
		u32 encConsumerFrameSize = H264_FRAME_SIZE;
		if(NULL == frameInfo) {
			frameInfo =(frameInfoH264 *)malloc(1* sizeof(frameInfoH264)); //Allocating memory for frameInfoH264
			if(NULL == frameInfo) {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
				return XSTREAMER_FAILURE;
			}

			frameInfo->frame_ptr =(u8 *) malloc(sizeof(u8)* encConsumerFrameSize); //Allocating memory for buffer pointer
			if(NULL == frameInfo->frame_ptr) {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
				// to release the resources allocated to consumer thread
				ReleaseConsumerResources();
				return XSTREAMER_FAILURE;
			}
		}
	}
	else {

		// allocate memory for audio
		u32 encConsumerFrameSizeAudio = AUDIO_FRAME_SIZE;

		if(NULL == frameInfoAudio) {
			frameInfoAudio =(frameInfoH264 *)malloc(1* sizeof(frameInfoH264)); //Allocating memory for Audio
			if(NULL == frameInfoAudio) {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
				return XSTREAMER_FAILURE;
			}

			frameInfoAudio->frame_ptr =(u8 *) malloc(sizeof(u8)* encConsumerFrameSizeAudio); //Allocating memory for buffer pointer
			if(NULL == frameInfoAudio->frame_ptr) {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory \n",__FILE__, __LINE__);
				// to release the resources allocated to consumer thread
				ReleaseConsumerResources(true);
				return XSTREAMER_FAILURE;
			}
		}
	}
	return XSTREAMER_SUCCESS;
#endif //end OPTIMIZED_PARSER
}

/**
 * @brief : to initialize the resources for app and A/V threads synchronization
 * @param : Audio/Video flag
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
bool XStreamerConsumer::SyncInit(int av_flag)
{
	int sRet = -1;

	//Video
	if(av_flag & XSTREAM_VIDEO_FLAG) {
		sRet = sem_init(&_waitForVideoThread, 0, 0);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	//Audio
	if( av_flag & XSTREAM_AUDIO_FLAG ) {
		sRet = sem_init(&_waitForAudioThread, 0, 0);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	return XSTREAMER_SUCCESS;
}

/**
 * @brief : to destroy the resources used for app and A/V threads synchronization
 * @param : Audio/Video flag
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
bool XStreamerConsumer::SyncClose(int av_flag)
{
	int sRet = -1;

	//Video
	if( av_flag & XSTREAM_VIDEO_FLAG ) {
		sRet = sem_destroy(&_waitForVideoThread);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to destroy the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	//Audio
	if( av_flag & XSTREAM_AUDIO_FLAG ) {
		sRet = sem_destroy(&_waitForAudioThread);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to destroy the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	return XSTREAMER_SUCCESS;
}

/**
 * @brief : to act(post) on the resources for app and A/V threads synchronization
 * @param : Audio/Video flag
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
bool XStreamerConsumer::SyncPost(int av_flag)
{
	int sRet = -1;

	//Video
	if( av_flag & XSTREAM_VIDEO_FLAG ) {
		sRet = sem_post(&_waitForVideoThread);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to post the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	//Audio
	if( av_flag & XSTREAM_AUDIO_FLAG ) {
		sRet = sem_post(&_waitForAudioThread);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to post the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	return XSTREAMER_SUCCESS;
}

/**
 * @brief : to act(wait) on the resources for app and A/V threads synchronization
 * @param : Audio/Video flag
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
bool XStreamerConsumer::SyncWait(int av_flag)
{
	int sRet = -1;

	//Video
	if( av_flag & XSTREAM_VIDEO_FLAG ) {
		sRet = sem_wait(&_waitForVideoThread);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to wait for the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	//Audio
	if( av_flag & XSTREAM_AUDIO_FLAG ) {
		sRet = sem_wait(&_waitForAudioThread);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to wait for the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	return XSTREAMER_SUCCESS;
}

/**
 * @brief : to act(timed wait) on the resources for app and A/V threads synchronization
 * @param : Audio/Video flag
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
bool XStreamerConsumer::SyncTimedWait(time_t nTimeMilliseconds, int av_flag)
{
	int sRet = -1;
	struct timespec ts = {0};

	clock_gettime(CLOCK_REALTIME, &ts);
	ts.tv_sec += nTimeMilliseconds / 1000; //works only for whole numbers( ie seconds 1, 2, 3, ...)

	//Video
	if( av_flag & XSTREAM_VIDEO_FLAG ) {
		sRet = sem_timedwait(&_waitForVideoThread, &ts);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the timed wait for the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	//Audio
	if( av_flag & XSTREAM_AUDIO_FLAG ) {
		sRet = sem_timedwait(&_waitForAudioThread, &ts);
		if(sRet != 0) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the timed wait for the semaphore, errno: %d\n",__FILE__, __LINE__, errno);
			return XSTREAMER_FAILURE;
		}
	}

	return XSTREAMER_SUCCESS;
}

/**
 * @brief : to release the allocated resources for consumer thread
 * @param : isAudio flag
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
bool XStreamerConsumer::ReleaseConsumerResources(bool isAudio)
{
#ifdef OPTIMIZED_PARSER
	if (!isAudio) {
		// Release memory allocated for video buffer
		free(frameBuffer);
		frameBuffer = NULL;
	}
	else {
		// Release memory allocated for audio
		free(audioFrameBuffer);
		audioFrameBuffer = NULL;
	}
#else
	if (!isAudio) {
		// Release memory allocated for video frame
		free(frameInfo->frame_ptr);
		frameInfo->frame_ptr = NULL;

		free(frameInfo);
		frameInfo = NULL;
	}
	else {
		// Release memory allocated for audio
		free(frameInfoAudio->frame_ptr);
		frameInfoAudio->frame_ptr = NULL;

		free(frameInfoAudio);
		frameInfoAudio = NULL;
	}
#endif //end OPTIMIZED_PARSER
	return true;
}

/**
 * @brief : to release the allocated resources
 * @param : void
 * @ret   : XSTREAMER_SUCCESS / XSTREAMER_FAILURE
 */
bool XStreamerConsumer::ReleaseResources( int av_flag )
{
	mtxFrameInfo.lock();

	//Audio
	if( av_flag & XSTREAM_AUDIO_FLAG ) {

		// release the intermediate audio buffer
		free(intermediateFrameInfoAudio->frame_ptr);
		intermediateFrameInfoAudio->frame_ptr = NULL;

		free(intermediateFrameInfoAudio);
		intermediateFrameInfoAudio = NULL;

		if ((_isAudioFrameReady == true) && (pfd[0] != -1)) {
			char rbuf[1]={0};
			read(pfd[0], rbuf, 1);
			_isAudioFrameReady = false;
		}
	}

	//Video
	if( av_flag & XSTREAM_VIDEO_FLAG ) {

		// release the intermediate video buffer
		free(intermediateFrameInfo->frame_ptr);
		intermediateFrameInfo->frame_ptr = NULL;

		free(intermediateFrameInfo);
		intermediateFrameInfo = NULL;

		if ((_isH264FrameReady == true) && (pfd[0] != -1)) {
			char rbuf[1]={0};
			read(pfd[0], rbuf, 1);
			_isH264FrameReady = false;
		}
	}

	_avFlag &= ~av_flag;
	if( _avFlag == 0 ) {

		// release the app buffer
		free(appFrameInfo->frame_ptr);
		appFrameInfo->frame_ptr = NULL;

		free(appFrameInfo);
		appFrameInfo = NULL;

		// cleanup the pipe fd
		close(pfd[0]);
		pfd[0] =-1;

		close(pfd[1]);
		pfd[1] =-1;
	}

	mtxFrameInfo.unlock();

	return XSTREAMER_SUCCESS;
}

/**
 * @brief : to get whether consumer video/audio threads current state
 * @param : void
 * @ret   : consumer video/audio threads state ( true ---> active
 *												fasle ---> inactive )
 */
bool XStreamerConsumer::IsConsumerThreadsActive()
{
	// both video and audio thread state
	if ((_avFlag & XSTREAM_VIDEO_FLAG) &&
		(_avFlag & XSTREAM_AUDIO_FLAG)) {
		return (_isAudioThreadActive & _isVideoThreadActive);
	}

	// video thread state
	if (_avFlag & XSTREAM_VIDEO_FLAG) {
		return _isVideoThreadActive;
	}

	// audio thread state
	if (_avFlag & XSTREAM_AUDIO_FLAG) {
		return _isAudioThreadActive;
	}
	return false;
}

/**
 * @brief : For getting the active socket id
 * @param : streamid, av_glag and format(0 for yuv and 1 for h264 );
 * @ret   : sockfd on success
 */
int XStreamerConsumer::GetActiveSocket( s32 stream_id, int format, int av_flag )
{
    char startRequest[150];
    int res= 0;

    if( av_flag & XSTREAM_AUDIO_FLAG ) {
        sprintf( startRequest, "127.0.0.1:8010/startaudiostream&keyvalue=%d&", stream_id);
    }
    else {
        sprintf( startRequest, "127.0.0.1:8010/startstream&keyvalue=%d&format=%d&", stream_id, format);
    }
    CURL *curl = curl_easy_init();
    if(curl) {
        curl_socket_t sockfd;
        curl_easy_setopt( curl, CURLOPT_URL, startRequest );
        /* Do not do the transfer - only connect to host */
        curl_easy_setopt(curl, CURLOPT_CONNECT_ONLY, 1L);
        res = curl_easy_perform(curl);
        /* Extract the socket from the curl handle */
        res = curl_easy_getinfo(curl, CURLINFO_ACTIVESOCKET, &sockfd);

        if( CURLE_OK != res ) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Error:%s\n",__FILE__, __LINE__,curl_easy_strerror(res));
            return STREAM_HAL_FAILURE;
        }
        return sockfd;
    }
    return 0;
}
/*
@desc       : To release the socket and close the connection with producer
@param      : xStreamer_consumer_info with valid consumer id
@ret        : STREAM_HAL_SUCCESS on Success
            : STREAM_HAL_FAILURE on Failure
*/

xstreamerErr_t XStreamerConsumer::CurlCleanUp( CURL * curl_handle )
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : CurlCleanUp called\n",__FILE__, __LINE__);
    curl_easy_cleanup( curl_handle );
    curl_global_cleanup(  );
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : CurlCleanUp done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : To release the socket and close the connection with producer
@param      : xStreamer_consumer_info with valid consumer id
@ret        : STREAM_HAL_SUCCESS on Success
            : STREAM_HAL_FAILURE on Failure
*/

xstreamerErr_t XStreamerConsumer::StreamClose(s32 fd, int av_flag)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : StreamClose called for fd %d\n",__FILE__, __LINE__, fd);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100];
    sprintf( startRequest, "127.0.0.1:8010/StopStreaming&exitappid=%d&avflag=%d&", fd, av_flag);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }

    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - StopStreaming\n",__FILE__, __LINE__);
        // release all the resources and return
        ReleaseResources(av_flag);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        // release all the resources and return
        ReleaseResources(av_flag);
        return XSTREAMER_FAILURE;
    }

    // release video (and/or) audio resources and return
    ReleaseResources(av_flag);

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : StreamClose() going to wait for A/V threads completion, av_flag %d\n",__FILE__, __LINE__, av_flag);

    //wait for A/V threads to stop
    SyncTimedWait((time_t)1000, av_flag);
    SyncClose(av_flag);

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : StreamClose done, av_flag %d\n",__FILE__, __LINE__, av_flag);

    return XSTREAMER_SUCCESS;
}

/*
@desc       : Starts the read of audio/video frames via curl handle
@param      : curl handle
@param(out) : structure to save frame information
@ret        : STREAM_HAL_SUCCESS on Success
            : STREAM_HAL_FAILURE on Failure
*/
xstreamerErr_t XStreamerConsumer::StartStream( s32 stream_id, int format, int av_flag, s32 appId)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Creating thread for callback function\n",__FILE__, __LINE__);

    if( av_flag & XSTREAM_VIDEO_FLAG ) {
        _isH264FrameReady = false;
        std::thread getframe( XStreamerConsumer::GetFrame, stream_id, format, appId, this ); // ctreating thread for callback function of curl
        auto handle = getframe.native_handle();
        pthread_setname_np(handle,"xConsumerVideo");

        getframe.detach();
    }

    if( av_flag & XSTREAM_AUDIO_FLAG ) {

        _isAudioFrameReady = false;
        std::thread getframeAudio( XStreamerConsumer::GetFrameAudio, stream_id, appId, this ); // ctreating thread for callback function of curl
        auto handle = getframeAudio.native_handle();
        pthread_setname_np(handle,"xConsumerAudio");

        getframeAudio.detach();
    }

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Thread created for callback function\n",__FILE__, __LINE__);

    return XSTREAMER_SUCCESS;
}

//TODO: streamId and format are not needed, need to remove along with audio integration for application
/*
@desc       : Starts the read of video frames via curl handle
@param      : curl handle
@param(out) : structure to save frame information
@ret        : STREAM_HAL_SUCCESS on Success
            : STREAM_HAL_FAILURE on Failure
*/
static xstreamerErr_t XStreamerConsumer::ReadFrame( int streamId, int format, frameInfoH264 *readFrameInfo  )
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Reading the h264 frame\n",__FILE__, __LINE__);

    static int frame_ready_count = 0;
    static int frame_not_ready_count = 0;

    // reuturn failure if either consumer video/audio threads are inactive
    if (!IsConsumerThreadsActive()) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) video/audio threads are inactive, returns failure \n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    /*
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Waiting for semaphore handler waitForH264\n",__FILE__, __LINE__);
    sem_wait(&waitForH264);
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Got Semaphore handler waitForH264\n",__FILE__, __LINE__);*/
    mtxFrameInfo.lock();
    //RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : locked Mutex mtxFrameInfo in ReadFrame\n",__FILE__, __LINE__);

	if(!_isH264FrameReady && !_isAudioFrameReady) {
	 	frame_not_ready_count++;
	//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Frame not ready, unlocked Mutex mtxFrameInfo ReadFrame\n",__FILE__, __LINE__);
		mtxFrameInfo.unlock();
		return XSTREAMER_FRAME_NOT_READY;
	}
	else {
		frame_ready_count++;
	}

	// read one byte from pipe
	if (pfd[0] != -1) {
		char rbuf[1] ={0};
		read(pfd[0], rbuf, 1);
	}

	if( (_isH264FrameReady == true) && (intermediateFrameInfo != NULL) && (intermediateFrameInfo->frame_ptr != NULL)&& (readFrameInfo != NULL) ) {

		if(intermediateFrameInfo->frame_size > _encAppFrameSize) {
			u8 *ptr =(u8 *)realloc(readFrameInfo->frame_ptr, sizeof(u8) * intermediateFrameInfo->frame_size);
			if(NULL == ptr) {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the application buffer is failed for %d size\n",__FILE__, __LINE__, intermediateFrameInfo->frame_size);
			}
			else {
				readFrameInfo->frame_ptr = ptr;
				_encAppFrameSize = intermediateFrameInfo->frame_size;
				memset(readFrameInfo->frame_ptr, 0, _encAppFrameSize);
			}
		}
		else {
			memset(readFrameInfo->frame_ptr, 0, _encAppFrameSize);
		}


		if(readFrameInfo->frame_ptr == NULL) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) App buffer is NULL \n",__FILE__, __LINE__);
			mtxFrameInfo.unlock();
			return XSTREAMER_FAILURE;
		}

		readFrameInfo->stream_id = intermediateFrameInfo->stream_id;
		readFrameInfo->stream_type = intermediateFrameInfo->stream_type;
		readFrameInfo->pic_type = intermediateFrameInfo->pic_type;

		memcpy( readFrameInfo->frame_ptr, intermediateFrameInfo->frame_ptr, intermediateFrameInfo->frame_size );
		readFrameInfo->frame_num  = intermediateFrameInfo->frame_num;
		readFrameInfo->frame_size  = intermediateFrameInfo->frame_size;
		readFrameInfo->jpeg_quality  = intermediateFrameInfo->jpeg_quality;
		readFrameInfo->width  = intermediateFrameInfo->width;
		readFrameInfo->height  = intermediateFrameInfo->height;
		readFrameInfo->frame_timestamp  = intermediateFrameInfo->frame_timestamp;
		readFrameInfo->arm_pts  = intermediateFrameInfo->arm_pts;
		readFrameInfo->dsp_pts  = intermediateFrameInfo->dsp_pts;
		//prevFrameNumber = intermediateFrameInfo->frame_num;

		static int p_frame_count = 0;
		if(readFrameInfo->pic_type == 3) {
			p_frame_count++;
		}
		else if (readFrameInfo->pic_type == 1) {
			RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : P-Frame Count = %d I-frame Count = 1 frame ready = %d frame not ready = %d\n",__FILE__, __LINE__, p_frame_count, frame_ready_count, frame_not_ready_count );
			p_frame_count = 0;
			frame_ready_count =0;
			frame_not_ready_count =0;
		}
		else {
			RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Unknown frame type %d\n",__FILE__, __LINE__, readFrameInfo->pic_type );
		}
	
		_isH264FrameReady = false;
		mtxFrameInfo.unlock();
		return XSTREAMER_SUCCESS;

    }
    else if( (_isAudioFrameReady == true) && (intermediateFrameInfoAudio != NULL) && (intermediateFrameInfoAudio->frame_ptr != NULL)&& (readFrameInfo != NULL) ) {

        if(intermediateFrameInfoAudio->frame_size > _encAppFrameSize) {
            u8 *ptr =(u8 *)realloc(readFrameInfo->frame_ptr, sizeof(u8) * intermediateFrameInfoAudio->frame_size);
            if(NULL == ptr) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the application buffer is failed for %d size\n",__FILE__, __LINE__, intermediateFrameInfoAudio->frame_size);
            }
            else {
                readFrameInfo->frame_ptr = ptr;
                _encAppFrameSize = intermediateFrameInfoAudio->frame_size;
                memset(readFrameInfo->frame_ptr, 0, _encAppFrameSize);
            }
        }
        else {
            memset(readFrameInfo->frame_ptr, 0, _encAppFrameSize);
        }


        if(readFrameInfo->frame_ptr == NULL) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) App buffer is NULL \n",__FILE__, __LINE__);
            mtxFrameInfo.unlock();
            return XSTREAMER_FAILURE;
        }

        readFrameInfo->stream_id = intermediateFrameInfoAudio->stream_id;
        readFrameInfo->stream_type = intermediateFrameInfoAudio->stream_type;
        readFrameInfo->pic_type = intermediateFrameInfoAudio->pic_type;

        memcpy( readFrameInfo->frame_ptr, intermediateFrameInfoAudio->frame_ptr, intermediateFrameInfoAudio->frame_size );
        readFrameInfo->frame_num  = intermediateFrameInfoAudio->frame_num;
        readFrameInfo->frame_size  = intermediateFrameInfoAudio->frame_size;
        readFrameInfo->jpeg_quality  = intermediateFrameInfoAudio->jpeg_quality;
        readFrameInfo->width  = intermediateFrameInfoAudio->width;
        readFrameInfo->height  = intermediateFrameInfoAudio->height;
        readFrameInfo->frame_timestamp  = intermediateFrameInfoAudio->frame_timestamp;
        readFrameInfo->arm_pts  = intermediateFrameInfoAudio->arm_pts;
        readFrameInfo->dsp_pts  = intermediateFrameInfoAudio->dsp_pts;
        //prevFrameNumber = intermediateFrameInfoAudio->frame_num;

        _isAudioFrameReady = false;

        mtxFrameInfo.unlock();
        return XSTREAMER_SUCCESS;
    }
	else {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) A/V read error \n",__FILE__, __LINE__);
		mtxFrameInfo.unlock();
		return XSTREAMER_FAILURE;
	}
}

#if 0

    if( (NULL != frameInfo) && (NULL != readFrameInfo) && (frameInfo->frame_num != prevFrameNumber) ) {
      readFrameInfo->stream_id = frameInfo->stream_id;
      readFrameInfo->stream_type = frameInfo->stream_type;
      readFrameInfo->pic_type = frameInfo->pic_type;

      if(frameInfo->frame_size > framesize) {
         readFrameInfo->frame_ptr = (u8*) realloc(readFrameInfo->frame_ptr, sizeof(u8) * frameInfo->frame_size);
    if( NULL == readFrameInfo->frame_ptr) {
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Failed to allocate memory\n",__FILE__, __LINE__);
    }
         framesize = frameInfo->frame_size;
      }
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Frame not ready readFrameInfo->frame_ptr %x frameInfo->frame_ptr %x frameInfo->frame_size %d\n",__FILE__, __LINE__, readFrameInfo->frame_ptr, frameInfo->frame_ptr, frameInfo->frame_size);
      /*if( (NULL == readFrameInfo->frame_ptr) || (NULL == frameInfo->frame_ptr) || (frameInfo->frame_size <= 0) ) {
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Frame not ready readFrameInfo->frame_ptr %x frameInfo->frame_ptr %x frameInfo->frame_size %d\n",__FILE__, __LINE__, readFrameInfo->frame_ptr, frameInfo->frame_ptr, frameInfo->frame_size);
    mtxFrameInfo.unlock();
    return XSTREAMER_FRAME_NOT_READY;
      }*/
      memcpy( readFrameInfo->frame_ptr, frameInfo->frame_ptr, frameInfo->frame_size );
      readFrameInfo->frame_num  = frameInfo->frame_num;
      readFrameInfo->frame_size  = frameInfo->frame_size;
      readFrameInfo->jpeg_quality  = frameInfo->jpeg_quality;
      readFrameInfo->width  = frameInfo->width;
      readFrameInfo->height  = frameInfo->height;
      readFrameInfo->frame_timestamp  = frameInfo->frame_timestamp;
      readFrameInfo->arm_pts  = frameInfo->arm_pts;
      readFrameInfo->dsp_pts  = frameInfo->dsp_pts;
      prevFrameNumber = frameInfo->frame_num;
      RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ReadFrame completed\n",__FILE__, __LINE__);
      //sem_post(&waitForReader);
      RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Unlocked Mutex mtxFrameInfo ReadFrame\n",__FILE__, __LINE__);
      mtxFrameInfo.unlock();
      return XSTREAMER_SUCCESS;
    }
    else
    {
     RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame not ready\n",__FILE__, __LINE__);
     RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Frame not ready, unlocked Mutex mtxFrameInfo ReadFrame\n",__FILE__, __LINE__);
     mtxFrameInfo.unlock();
     return XSTREAMER_FRAME_NOT_READY;
    }
}
#endif

#if 0
/*
@desc       : Starts the read of yuv video frames via curl handle
@param      : curl handle
@param(out) : structure to save frame information
@ret        : STREAM_HAL_SUCCESS on Success
            : STREAM_HAL_FAILURE on Failure
*/
static xstreamerErr_t XStreamerConsumer::ReadRAWFrame( int streamId, int format, frameInfoYUV *readFrameInfo  )
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Reading the YUV frame\n",__FILE__, __LINE__);
    mtxYUVFrameInfo.lock();

    if(!_isYUVFrameReady) {
        mtxYUVFrameInfo.unlock();
        return XSTREAMER_FRAME_NOT_READY;
    }

    if( (NULL !=intermediateFrameInfoYUV) &&
        (NULL != intermediateFrameInfoYUV->y_addr) &&
        (NULL != intermediateFrameInfoYUV->uv_addr) &&
        (NULL != readFrameInfo)) {

        if( (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height) > _yuvFrameSize) {
            u8 *yptr =(u8 *)realloc(readFrameInfo->y_addr, sizeof(u8) * (intermediateFrameInfoYUV->width *              intermediateFrameInfoYUV->height));
            u8 *uvptr =(u8 *)realloc(readFrameInfo->uv_addr, sizeof(u8) * (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height/2));

            if( (NULL == yptr) || (NULL == uvptr) ) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the intermediate YUV buffer is failed for %d size\n",__FILE__, __LINE__, (frameInfoYuv->width * frameInfoYuv->height));

            }
            else {
            readFrameInfo->y_addr = yptr;
            readFrameInfo->uv_addr = uvptr;
            memset(readFrameInfo->y_addr, 0, (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height));
            memset(readFrameInfo->uv_addr, 0, (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height)/2);
            _yuvFrameSize = (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height);
            }
        }// End -if FrameSizeCheck
        else {
            memset(readFrameInfo->y_addr, 0, (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height));
            memset(readFrameInfo->uv_addr, 0, (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height)/2);
        }

        if( (NULL == readFrameInfo->y_addr) || (NULL == readFrameInfo->uv_addr) ) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the application YUV buffer is failed \n",__FILE__, __LINE__);
            mtxYUVFrameInfo.unlock();
            return XSTREAMER_FAILURE;
        }

        //Copy the data
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Copy the data from intermediate buffer\n",__FILE__, __LINE__);
        memcpy( readFrameInfo->y_addr, intermediateFrameInfoYUV->y_addr, (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height));
        memcpy( readFrameInfo->uv_addr, intermediateFrameInfoYUV->uv_addr, (intermediateFrameInfoYUV->width * intermediateFrameInfoYUV->height)/2);
        readFrameInfo->width = intermediateFrameInfoYUV->width;
        readFrameInfo->height = intermediateFrameInfoYUV->height;
        readFrameInfo->pitch = intermediateFrameInfoYUV->pitch;
        readFrameInfo->seq_num = intermediateFrameInfoYUV->seq_num;
        readFrameInfo->format = intermediateFrameInfoYUV->format;
        readFrameInfo->flag = intermediateFrameInfoYUV->flag;
        readFrameInfo->dsp_pts = intermediateFrameInfoYUV->dsp_pts;
        readFrameInfo->mono_pts = intermediateFrameInfoYUV->mono_pts;
        _isYUVFrameReady = false; //Reset the frame ready flag
        mtxYUVFrameInfo.unlock();
        return XSTREAMER_SUCCESS;
    }//End -if NULL Check of Intermediate buffer and application buffer


    #if 0
    if( prevYuvFrameNum != frameInfoYuv->seq_num ) {
    prevYuvFrameNum = frameInfoYuv->seq_num;
    if ( NULL == readFrameInfo ) {
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : ReadFrame struct is NULL\n",__FILE__, __LINE__);
    }
    if((frameInfoYuv->width * frameInfoYuv->height) > _yuvFrameSize) {
    readFrameInfo->y_addr = (u8*) realloc(readFrameInfo->y_addr, sizeof(u8) * frameInfoYuv->width * frameInfoYuv->height);
    if( NULL == readFrameInfo->y_addr ) {
    RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocating memory failed\n",__FILE__, __LINE__);
    }
    readFrameInfo->uv_addr = (u8*) realloc(readFrameInfo->uv_addr, sizeof(u8) * frameInfoYuv->width * frameInfoYuv->height / 2);
    if( NULL == readFrameInfo->uv_addr ) {
    RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocating memory failed\n",__FILE__, __LINE__);
    }
    _yuvFrameSize = frameInfoYuv->width * frameInfoYuv->height;
    }

    memset(readFrameInfo, 0 , sizeof(frameInfoYUV) );
    memcpy(readFrameInfo, frameInfoYuv, sizeof (frameInfoYUV) );
    memcpy(readFrameInfo->y_addr, frameInfoYuv->y_addr, sizeof(u8) * frameInfoYuv->width * frameInfoYuv->height );
    memcpy(readFrameInfo->uv_addr, frameInfoYuv->uv_addr, sizeof(u8) *( (frameInfoYuv->width * frameInfoYuv->height/2) ));
    }
    #endif
    else {
        mtxYUVFrameInfo.unlock();
        return XSTREAMER_FAILURE;
    }

    mtxYUVFrameInfo.unlock();
    return XSTREAMER_SUCCESS;
}
#endif

/*
@desc       : Starts the read of audio/video frames via curl handle
@param      : curl handle
@param(out) : structure to save frame information
@ret        : STREAM_HAL_SUCCESS on Success
            : STREAM_HAL_FAILURE on Failure
*/
xstreamerErr_t XStreamerConsumer::GetFrame( s32 stream_id, int format, s32 appId, void* objConsumer )
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : GetFrame called for stream id %d for app %d\n",__FILE__, __LINE__, stream_id, appId);

    CURL *curl_handle;
    CURLcode res;
    curl_socket_t sockfd;
    char startRequest[150] ={0};

    if ( XSTREAMER_SUCCESS != AllocateConsumerResources () ) {
        return XSTREAMER_FAILURE;
    }

    _isVideoThreadActive =true;
    sprintf( startRequest, "127.0.0.1:8010/startstream&keyvalue=%d&format=%d&appid=%d&", stream_id, format, appId);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL

    if ( FORMAT_YUV == format ) {
        curl_easy_setopt(curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::RAWStreamCB);
    }
    else {
        curl_easy_setopt(curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::EncodedStreamCB); //registering callback function for reading the buffer
    }

    curl_easy_setopt( curl_handle, CURLOPT_WRITEDATA, objConsumer );
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );
    curl_easy_setopt(curl_handle, CURLOPT_BUFFERSIZE, CURL_MAX_READ_SIZE);

    XStreamerConsumer* pConsObj = static_cast<XStreamerConsumer*>(objConsumer);
    sockfd = pConsObj->GetActiveSocket( stream_id, format, XSTREAM_VIDEO_FLAG ); //video so passing 1 for av_flag

    if ( sockfd <= 0 ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid sockfd\n",__FILE__, __LINE__);
        _isVideoThreadActive =false;
        // to release the resources allocated to consumer thread
        ReleaseConsumerResources();
        return XSTREAMER_FAILURE;
    }

    //to notify main thread,the start of video thread
    SyncPost(XSTREAM_VIDEO_FLAG);

    res = curl_easy_perform( curl_handle );
    if ( CURLE_OK != res ){
        fprintf( stderr, "curl_easy_perform() failed: %s\n",
        curl_easy_strerror( res ) );
        _isVideoThreadActive =false;
        // to release the resources allocated to consumer thread
        ReleaseConsumerResources();
        return XSTREAMER_FAILURE;
    }

    // notify the main thread about the destruction of xConsumerVideo thread
    _isVideoThreadActive =false;

    /*
    In certain applications ReadFrame is called only when there is traffic in the registered fd.
    When ReadFrame returns failure, the application does a cleanup.
    Scenario: In case of abrupt termination of xStreamer, occasionally the cleanup does not happen gracefully.
    With below write of one byte to pipe, ReadFrame will be called once by app, and consumer will
    accordingly return the status (failure as video/audio threads will be inactive).
    Application does a cleanup, if it receives failure.
    */
    // noone has read the frame yet, so flush out the already written one byte from pipe
    if ((pConsObj->_isH264FrameReady == true) && (pConsObj->pfd[0] != -1)) {
        char rbuf[1]={0};
        read(pConsObj->pfd[0], rbuf, 1);
    }

    // write one byte to pipe now
    if (pConsObj->pfd[1] != -1) {
        char wbuf[1] = {0};
        write(pConsObj->pfd[1], wbuf, sizeof(wbuf));
    }

    RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Video thread is going to die\n",__FILE__, __LINE__);

    // To release the socket and close the connection with producer
    curl_easy_cleanup( curl_handle );
    curl_global_cleanup();

    // to release the resources allocated to consumer thread
    ReleaseConsumerResources();

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : GetFrame done\n",__FILE__, __LINE__);

	//to notify main thread
	SyncPost(XSTREAM_VIDEO_FLAG);

    return XSTREAMER_SUCCESS;
}

/*
@desc       : Starts the read of audio frames via curl handle
@param      : curl handle
@param(out) : structure to save frame information
@ret        : STREAM_HAL_SUCCESS on Success
            : STREAM_HAL_FAILURE on Failure
*/
xstreamerErr_t XStreamerConsumer::GetFrameAudio( s32 stream_id, s32 appId, void* objConsumer )
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : GetFrameAudio called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    curl_socket_t sockfd;
    char startRequest[150] ={0};

    if ( XSTREAMER_SUCCESS != AllocateConsumerResources (true) ) {
        return XSTREAMER_FAILURE;
    }

    _isAudioThreadActive =true;
    sprintf( startRequest, "127.0.0.1:8010/startaudiostream&keyvalue=%d&appid=%d&", stream_id, appId);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::EncodedStreamAudioCB); //registering callback function for reading the audio buffer

    curl_easy_setopt( curl_handle, CURLOPT_WRITEDATA, objConsumer ); //passing format , 0 for yuv and 1 for h264
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );
    curl_easy_setopt( curl_handle, CURLOPT_BUFFERSIZE, CURL_MAX_READ_SIZE);

    XStreamerConsumer* pConsObj = static_cast<XStreamerConsumer*>(objConsumer);
    sockfd = pConsObj->GetActiveSocket( stream_id, 1, XSTREAM_AUDIO_FLAG );
    if ( sockfd <= 0 ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid sockfd\n",__FILE__, __LINE__);
        _isAudioThreadActive =false;
        // to release the resources allocated to consumer thread
        ReleaseConsumerResources(true);
        return XSTREAMER_FAILURE;
    }
    //to notify main thread.the start of Audio thread
    SyncPost(XSTREAM_AUDIO_FLAG);

    res = curl_easy_perform( curl_handle );
    if ( CURLE_OK != res ){
        fprintf( stderr, "curl_easy_perform() failed: %s\n",
        curl_easy_strerror( res ) );
        _isAudioThreadActive =false;
        // to release the resources allocated to consumer thread
        ReleaseConsumerResources(true);
        return XSTREAMER_FAILURE;
    }

    // notify the main thread about the destruction of xConsumerAudio thread
    _isAudioThreadActive =false;

    /*
    In certain applications ReadFrame is called only when there is traffic in the registered fd.
    When ReadFrame returns failure, the application does a cleanup.
    Scenario: In case of abrupt termination of xStreamer, occasionally the cleanup does not happen gracefully.
    With below write of one byte to pipe, ReadFrame will be called once by app, and consumer will
    accordingly return the status (failure as video/audio threads will be inactive).
    Application does a cleanup, if it receives failure.
    */
    // noone has read the frame yet, so flush out the already written one byte from pipe
    if ((pConsObj->_isAudioFrameReady == true) && (pConsObj->pfd[0] != -1)) {
        char rbuf[1]={0};
        read(pConsObj->pfd[0], rbuf, 1);
    }

    // write one byte to pipe now
    if (pConsObj->pfd[1] != -1) {
        char wbuf[1] = {0};
        write(pConsObj->pfd[1], wbuf, sizeof(wbuf));
    }

    RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : Audio thread is going to die\n",__FILE__, __LINE__);

    //To release the socket and close the connection with producer
    curl_easy_cleanup( curl_handle );
    curl_global_cleanup();

    // to release the resources allocated to consumer thread
    ReleaseConsumerResources(true);

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : GetFrameAudio done\n",__FILE__, __LINE__);

	//to notify main thread
	SyncPost(XSTREAM_AUDIO_FLAG);

    return XSTREAMER_SUCCESS;
}

/*
 * @brief   : Callback API to read the stream config data
 * @param   : Data read
            : Size as always 1
            : nmemb as size of the data
            : User Data(pointer to the object)
 * @ret     : Size of the data with needed contents
*/
size_t XStreamerConsumer::StreamConfigDataCB(char *contents, size_t size, size_t nmemb, void *userp)
{
    size_t ret = 0;
    ret = static_cast<XStreamerConsumer*> (userp)->ParseStreamConfigData(contents,size,nmemb,userp);
    return ret;
}

/*
@desc       : API to parse the stream configuration from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        :  Size of the data with needed contents
*/

#ifdef OPTIMIZED_PARSER
size_t XStreamerConsumer::ParseStreamConfigData(char* contents, size_t size, size_t nmemb,
    void* userp )
{
    RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : ParseStreamConfigData called\n", __FILE__, __LINE__);

    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize = 0;

    while (0 != contentSize) {
        switch (readConfigIndex) {

            case 0:
                if (0 == hasReadSize) {
                    remConfigLength = 4;
                    hasReadSize = 1;
                    cpyConfigIndex = 0;
                    receivedSize = 0;
                }

                //Reading the config data size from the contents
                if (remConfigLength <= contentSize) {
                    memcpy((u8*)&receivedSize + cpyConfigIndex, contents, remConfigLength);
                    memmove(contents, contents + remConfigLength, contentSize - remConfigLength);
                    contentSize -= remConfigLength;
                    remConfigLength = 0;
                    cpyConfigIndex = 0;
                    readConfigIndex++;
                    hasReadSize = 0;
                    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Size of Video Config structure: %ld\n", __FILE__, __LINE__, receivedSize);
                }
                //Content is empty
                else if (remConfigLength > contentSize) {
                    memcpy((u8*)&receivedSize + cpyConfigIndex, contents, contentSize);
                    cpyConfigIndex += contentSize;
                    remConfigLength -= contentSize;
                    contentSize = 0;
                }
                break;

            case 1:
                if (0 == hasReadSize) {
                    remConfigLength = receivedSize;
                    hasReadSize = 1;
                    cpyConfigIndex = 0;

                    if (receivedSize > configBufferSize) {
                        configBuffer = (u8*)malloc(sizeof(u8) * receivedSize);
                        if (NULL == configBuffer) {
                            RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : MALLOC for the configuraton buffer is failed for %d size\n", __FILE__, __LINE__, receivedSize);
                        }
                        else {
                            RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : Allocated configuraton buffer at 0x%x for %d size\n", __FILE__, __LINE__, configBuffer, receivedSize);
                            configBufferSize = receivedSize;
                            memset(configBuffer, 0, configBufferSize);
                        }
                    }

                } // end -if (0 == hasReadSize)

                // Read the video configuration data
                if (remConfigLength <= contentSize) {
                    memcpy(configBuffer + cpyConfigIndex, contents, remConfigLength);
                    memmove(contents, contents + remConfigLength, contentSize - remConfigLength);
                    contentSize -= remConfigLength;
                    remConfigLength = 0;
                    cpyConfigIndex = 0;
                    readConfigIndex--;
                    hasReadSize = 0;

                    if (XSTREAMER_SUCCESS != ExtractVideoConfigBuffer(receivedSize)) {
                        RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : Failed to copy the stream configuration to the stream_config structure\n", __FILE__, __LINE__);
                    }

                }
                //Content is empty
                else if (remConfigLength > contentSize) {
                    memcpy(configBuffer + cpyConfigIndex, contents, contentSize);
                    remConfigLength -= contentSize;
                    cpyConfigIndex += contentSize;
                    contentSize = 0;
                }
                //End of case 1
        } //end - Switch
    }// end - While
    return realsize;
}

#else
size_t XStreamerConsumer::ParseStreamConfigData( char  *contents, size_t size, size_t nmemb,
                                   void *userp )
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseStreamConfigData called\n",__FILE__, __LINE__);

    //Allocate memory for 'streamConfig'
    if(NULL == strmConfig) {
        strmConfig =(streamConfig *)malloc(1* sizeof(streamConfig));
        if( NULL == strmConfig) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Malloc failed for StreamConfig\n",__FILE__, __LINE__);
            return -1;
        }
    }

    if( NULL == contents) {
        return -1;
    }

    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize = 0;
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : bufferize:%d\n",__FILE__, __LINE__,realsize);


    hasReadSize = 0;
    //Extract Stream type
    START:
    if( 0 != contentSize && 0 == readConfigIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->stream_type);
            hasReadSize = 1;
        }

        //Reading the frame size from the contents
        if( remConfigLength < contentSize ) {
            memcpy( &strmConfig->stream_type, contents, remConfigLength );
            if( remConfigLength != contentSize) {
                memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            }
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : StreamType:%ld\n",__FILE__, __LINE__,strmConfig->stream_type);
        }
        else if(remConfigLength == contentSize) {
            memcpy( &strmConfig->stream_type, contents, remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
        }

        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->stream_type), contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream type

    //Extract Stream width
    if( 0 != contentSize && 1 == readConfigIndex && (NULL != contents)) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->width);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->width, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream Width:%ld\n",__FILE__, __LINE__,strmConfig->width);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->width)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream width

    //Extract Stream height
    if( 0 != contentSize && 2 == readConfigIndex && (NULL != contents )) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->height);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->height, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream Height:%ld\n",__FILE__, __LINE__,strmConfig->height);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->height)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream height

    //Extract Stream frame rate
    if( 0 != contentSize && 3 == readConfigIndex && (NULL != contents )) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->frame_rate);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->frame_rate, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : FRame Rate:%ld\n",__FILE__, __LINE__,strmConfig->frame_rate);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->frame_rate)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream frame rate

    //Extract Stream GOV length
    if( 0 != contentSize && 4 == readConfigIndex && (NULL != contents )) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->gov_length);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->gov_length, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : GOV Length:%ld\n",__FILE__, __LINE__,strmConfig->gov_length);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->gov_length)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream GOV Length

    //Extract Stream profile
    if( 0 != contentSize && 5 == readConfigIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->profile);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->profile, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream Profile:%ld\n",__FILE__, __LINE__,strmConfig->profile);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->profile)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream profile

    //Extract Stream quality_type
    if( 0 != contentSize && 6 == readConfigIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->quality_type);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->quality_type, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream Quality type:%ld\n",__FILE__, __LINE__,strmConfig->quality_type);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->quality_type)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream quality_type

    //Extract Stream quality_level
    if( 0 != contentSize && 7 == readConfigIndex && (NULL != contents )) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->quality_level);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->quality_level, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream Quality Level:%ld\n",__FILE__, __LINE__,strmConfig->quality_level);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->quality_level)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream quality_level

    //Extract Stream bitrate
    if( 0 != contentSize && 8 == readConfigIndex && (NULL != contents )) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->bit_rate);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->bit_rate, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream Bitrate:%ld\n",__FILE__, __LINE__,strmConfig->bit_rate);
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->bit_rate)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting stream bitrate

    //Extract Stream buffer_id
    if( 0 != contentSize && 9 == readConfigIndex && (NULL != contents )) {
        if( 0 ==  hasReadSize) {
            remConfigLength = sizeof(strmConfig->map_buffer_id);
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( remConfigLength <= contentSize ) {
            memcpy( &strmConfig->map_buffer_id, contents, remConfigLength );
            memmove( contents, contents+remConfigLength,contentSize - remConfigLength );
            contentSize -=  remConfigLength;
            remConfigLength = 0;
            cpyConfigIndex  = 0;
            readConfigIndex =0;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Stream Buffer Id:%ld\n",__FILE__, __LINE__,strmConfig->map_buffer_id);
            if( 0 != contentSize) {
            goto START;
            }
        }
        //Content is empty
        else if ( remConfigLength > contentSize ) {
            memcpy( (&strmConfig->map_buffer_id)+cpyConfigIndex, contents, contentSize);
            cpyConfigIndex += contentSize;
            remConfigLength -= contentSize ;
            contentSize = 0;
            readConfigIndex = 0;
            cpyConfigIndex = 0;
            remConfigLength = 0;
            hasReadSize = 0;
            //break;
        }
    }//  End if- Extracting stream buffer_id

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseStreamConfigData done\n",__FILE__, __LINE__);
    return realsize;
}
#endif

/*
 * @brief : Callback API to read the stream config data
 * @param : Data read
          : Size as always 1
          : nmemb as size of the data
          : User Data(pointer to the object)
 * @ret   : Size of the data with needed contents
*/
size_t XStreamerConsumer::SourceBufferResolutionCB(char *contents, size_t size, size_t nmemb, void *userp)
{
    size_t ret = 0;
    ret = static_cast<XStreamerConsumer*> (userp)->ParseSourceBufferResolution(contents,size,nmemb,userp);
    return ret;
}

/*
@desc       : API to parse buffer resolution
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        :  Size of the data with needed contents
*/
size_t XStreamerConsumer::ParseSourceBufferResolution(char *contents, size_t size, size_t nmemb,void *userp)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseSourceBufferResolution called\n",__FILE__, __LINE__);

    static int hasReadSize=0;
    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;

    //Check for empty content
    if( NULL == contents) {
        return -1;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : bufferize:%d\n",__FILE__, __LINE__,realsize);

    //Extract buffer width
    START:
    if( 0 != contentSize && 0 == readBufferIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remBufferLength = sizeof(width);
            hasReadSize = 1;
        }

        //Reading the buffer width from the contents
        if( remBufferLength < contentSize ) {
            memcpy( &width, contents, remBufferLength );
            if( remBufferLength != contentSize) {
                memmove( contents, contents+remBufferLength,contentSize - remBufferLength );
            }
            contentSize -=  remBufferLength;
            remBufferLength = 0;
            readBufferIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Buffer width:%ld\n",__FILE__, __LINE__,width);
        }
        else if(remBufferLength == contentSize) {
            memcpy( &width, contents, remBufferLength );
            contentSize -=  remBufferLength;
            remBufferLength = 0;
            readBufferIndex++;
            hasReadSize = 0;
        }

        //Content is empty
        else if ( remBufferLength > contentSize ) {
            memcpy( (&width), contents, contentSize);
            //cpyIndex += contentSize;
            remBufferLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting buffer width

    //Extract buffer height
    if( 0 != contentSize && 1 == readBufferIndex && (NULL != contents)) {
        if( 0 ==  hasReadSize) {
            remBufferLength = sizeof(height);
            hasReadSize = 1;
        }

        //Reading the buffer height from the contents
        if( remBufferLength <= contentSize ) {
            memcpy( &height, contents, remBufferLength );
            memmove( contents, contents+remBufferLength,contentSize - remBufferLength );
            contentSize -=  remBufferLength;
            remBufferLength = 0;
            // cpyIndex  = 0;
            readBufferIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Buffer Height:%ld\n",__FILE__, __LINE__,height);
        }

        //Content is empty
        else if ( remBufferLength > contentSize ) {
            memcpy( (&height), contents, contentSize);
            //cpyIndex += contentSize;
            remBufferLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting buffer height

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseSourceBufferResolution done\n",__FILE__, __LINE__);
    return realsize;
}

/*
 * @brief : Callback API to read the stream config data
 * @param : Data read
          : Size as always 1
          : nmemb as size of the data
          : User Data(pointer to the object)
 * @ret   : Size of the data with needed contents
*/
size_t XStreamerConsumer::StreamBitrateCB(char *contents, size_t size, size_t nmemb, void *userp)
{
    size_t ret = 0;
    ret = static_cast<XStreamerConsumer*> (userp)->ParseStreamBitrate(contents,size,nmemb,userp);
    return ret;
}

/*
 * @brief : Callback API to read the stream bitrate config data
 * @param : Data read
          : Size as always 1
          : nmemb as size of the data
          : User Data(pointer to the object)
 * @ret   : Size of the data with needed contents
*/
size_t XStreamerConsumer::StreamBitrateConfigCB(char *contents, size_t size, size_t nmemb, void *userp)
{
    size_t ret = 0;
    ret = static_cast<XStreamerConsumer*> (userp)->ParseStreamBitrateConfig(contents,size,nmemb,userp);
    return ret;
}

/*
@desc   : API to parse the stream bitrate from producer
@param  : Data read
        : Size of the data
        : nmemb
        : User input
@ret    :  Size of the data with needed contents
*/
size_t XStreamerConsumer::ParseStreamBitrate(char *contents, size_t size, size_t nmemb,void *userp)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseStreamBitrate called\n",__FILE__, __LINE__);

    //Check if the content read from the socket is empty or not
    if( NULL == contents) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Empty content !!!\n",__FILE__, __LINE__);
        return -1;
    }

    size_t realsize = size * nmemb;
    u32  contentSize = (u32)(size * nmemb);
    static int hasReadSize=0;

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : bufferize:%d\n",__FILE__, __LINE__,contentSize);

    hasReadSize = 0;
    //Extract stream bitrate
    if( 0 != contentSize && 0 == readBitrateIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remBitrateLength = sizeof(bitrate);
            hasReadSize = 1;
        }

        //Reading the buffer width from the contents
        if( remBitrateLength < contentSize ) {
            memcpy( &bitrate, contents, remBitrateLength );
            if( remBitrateLength != contentSize) {
                memmove( contents, contents+remBitrateLength,contentSize - remBitrateLength );
            }
            contentSize -=  remBitrateLength;
            remBitrateLength = 0;
            readBitrateIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Stream bitrate:%ld\n",__FILE__, __LINE__,bitrate);
        }
        else if(remBitrateLength == contentSize) {
            memcpy( &bitrate, contents, remBitrateLength );
            contentSize -=  remBitrateLength;
            remBitrateLength = 0;
            readBitrateIndex++;
            hasReadSize = 0;
        }

        //Content is empty
        else if ( remBitrateLength > contentSize ) {
            memcpy(&bitrate, contents, contentSize);
            //cpyIndex += contentSize;
            remBitrateLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting buffer width

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseStreamBitrate done\n",__FILE__, __LINE__);
    return realsize;
}

/*
@desc       : API to parse the stream bitrate from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        :  Size of the data with needed contents
*/
#ifdef OPTIMIZED_PARSER
size_t XStreamerConsumer::ParseStreamBitrateConfig(char* contents, size_t size, size_t nmemb, void* userp)
{
    RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : ParseStreamConfigData called\n", __FILE__, __LINE__);

    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize = 0;

    while (0 != contentSize) {
        switch (bitrateConfigIndex) {

        case 0:
            if (0 == hasReadSize) {
                rembitrateConfigLength = 4;
                hasReadSize = 1;
                cpybitrateConfigIndex = 0;
                receivedSize = 0;
            }

            //Reading the total data size from the contents
            if (rembitrateConfigLength <= contentSize) {
                memcpy((u8*)&receivedSize + cpybitrateConfigIndex, contents, rembitrateConfigLength);
                memmove(contents, contents + rembitrateConfigLength, contentSize - rembitrateConfigLength);
                contentSize -= rembitrateConfigLength;
                rembitrateConfigLength = 0;
                cpybitrateConfigIndex = 0;
                bitrateConfigIndex++;
                hasReadSize = 0;
                //RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Framesize:%ld\n",__FILE__, __LINE__, receivedFrameSize);
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Size of Video Stream Bitrate Config structure: %ld\n", __FILE__, __LINE__, receivedSize);
            }
            //Content is empty
            else if (rembitrateConfigLength > contentSize) {
                memcpy((u8*)&receivedSize + cpybitrateConfigIndex, contents, contentSize);
                cpybitrateConfigIndex += contentSize;
                rembitrateConfigLength -= contentSize;
                contentSize = 0;
            }
            break;

        case 1:
            if (0 == hasReadSize) {
                rembitrateConfigLength = receivedSize;
                hasReadSize = 1;
                cpybitrateConfigIndex = 0;

                if (receivedSize > configBufferSize) {
                    configBuffer = (u8*)malloc(sizeof(u8) * receivedSize);
                    if (NULL == configBuffer) {
                        RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : MALLOC for the configuraton buffer is failed for %d size\n", __FILE__, __LINE__, receivedSize);
                    }
                    else {
                        RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : Allocated configuraton buffer at 0x%x for %d size\n", __FILE__, __LINE__, configBuffer, receivedSize);
                        configBufferSize = receivedSize;
                        memset(configBuffer, 0, configBufferSize);
                    }
                }

            } // end -if (0 == hasReadSize)

            // Read the bitrate configuration data from contents
            if (rembitrateConfigLength <= contentSize) {
                memcpy(configBuffer + cpybitrateConfigIndex, contents, rembitrateConfigLength);
                memmove(contents, contents + rembitrateConfigLength, contentSize - rembitrateConfigLength);
                contentSize -= rembitrateConfigLength;
                rembitrateConfigLength = 0;
                cpybitrateConfigIndex = 0;
                bitrateConfigIndex--;
                hasReadSize = 0;

                if (XSTREAMER_SUCCESS != ExtractBitrateConfigBuffer(receivedSize)) {
                    RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : Failed to copy the stream configuration to the stream_config structure\n", __FILE__, __LINE__);
                }

            }
            //Content is empty
            else if (rembitrateConfigLength > contentSize) {
                memcpy(configBuffer + cpybitrateConfigIndex, contents, contentSize);
                rembitrateConfigLength -= contentSize;
                cpybitrateConfigIndex += contentSize;
                contentSize = 0;
            }//End of case 1
        } //End of switch
    }// End -while

    return realsize;
}

#else
size_t XStreamerConsumer::ParseStreamBitrateConfig(char *contents, size_t size, size_t nmemb,void *userp)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Parsing stream bitrate config data\n",__FILE__, __LINE__);
    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Received buffer size is:%d\n",__FILE__, __LINE__,realsize);
    static int strmbitrateConfigHasReadSize=0;

    // 1.Extracting average_bitrate
    if( 0 != contentSize && 0 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof(strmBitrateConfig.average_bitrate);
            strmbitrateConfigHasReadSize = 1;
        }

        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.average_bitrate, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -=  rembitrateConfigLength;
            rembitrateConfigLength = 0;
            bitrateConfigIndex++;
            strmbitrateConfigHasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Average bitrate:%lu\n",__FILE__, __LINE__,strmBitrateConfig.average_bitrate);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( (&strmBitrateConfig.average_bitrate), contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting average_bitrate

    if( 0 != contentSize && 1 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.vbr_setting );
            strmbitrateConfigHasReadSize = 1;
        }

        //Reading the vbr_setting from the content buffer
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.vbr_setting, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -=  rembitrateConfigLength;
            rembitrateConfigLength = 0;
            bitrateConfigIndex++;
            strmbitrateConfigHasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : vbr_setting:%lu\n",__FILE__, __LINE__,strmBitrateConfig.vbr_setting);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( (&strmBitrateConfig.vbr_setting), contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : vbr_setting:%lu\n",__FILE__, __LINE__,strmBitrateConfig.vbr_setting);
        }
    }//  End if- Extracting the vbr_setting from content buffer

    // 2.Extracting qp_min_on_I
    if( 0 != contentSize && 2 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_min_on_I );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_min_on_I
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_I, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_I:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_I);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_I, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_I:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_I);
        }
    }// End if- Extracting qp_min_on_I

    // 3.Extracting qp_max_on_I
    if( 0 != contentSize && 3 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_max_on_I );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_max_on_I
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_I, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_I:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_I);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_I, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_I:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_I);
        }
    }// End if- Extracting qp_max_on_I

    // 4.Extracting qp_min_on_P
    if( 0 != contentSize && 4 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_min_on_P );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_min_on_P
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_P, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_P:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_P);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_P, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_P:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_P);
        }
    }// End if- Extracting qp_min_on_P

    // 5.Extracting qp_max_on_P
    if( 0 != contentSize && 5 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_max_on_P );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_max_on_P
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_P, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_P:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_P);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_P, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_P:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_P);
        }
    }// End if- Extracting qp_max_on_P

    // 6.Extracting qp_min_on_B
    if( 0 != contentSize && 6 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_min_on_B );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_min_on_B
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_B, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            //RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame extracted from buffer\n",__FILE__, __LINE__);
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_B:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_B);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_B, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_B:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_B);
        }
    }// End if- Extracting qp_min_on_B

    // 7.Extracting qp_max_on_B
    if( 0 != contentSize && 7 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_max_on_B );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_max_on_B
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_B, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_B:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_B);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_B, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_B:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_B);
        }
    }// End if- Extracting qp_max_on_B

    // 8.Extracting i_qp_reduce
    if( 0 != contentSize && 8 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.i_qp_reduce );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the i_qp_reduce
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.i_qp_reduce, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : i_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.i_qp_reduce);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.i_qp_reduce, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : i_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.i_qp_reduce);
        }
    }// End if- Extracting i_qp_reduce

    // 9.Extracting p_qp_reduce
    if( 0 != contentSize && 9 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.p_qp_reduce );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the p_qp_reduce
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.p_qp_reduce, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : p_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.p_qp_reduce);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.p_qp_reduce, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : p_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.p_qp_reduce);
        }
    }// End if- Extracting p_qp_reduce

    // 10.Extracting adapt_qp
    if( 0 != contentSize && 10 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.adapt_qp );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the adapt_qp
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.adapt_qp, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : adapt_qp:%lu\n",__FILE__, __LINE__,strmBitrateConfig.adapt_qp);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.adapt_qp, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : adapt_qp:%lu\n",__FILE__, __LINE__,strmBitrateConfig.adapt_qp);
        }
    }// End if- Extracting adapt_qp

    // 11.Extracting skip_flag
    if( 0 != contentSize && 11 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.skip_flag );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the skip_flag
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.skip_flag, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : skip_flag:%lu\n",__FILE__, __LINE__,strmBitrateConfig.skip_flag);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.skip_flag, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : skip_flag:%lu\n",__FILE__, __LINE__,strmBitrateConfig.skip_flag);
        }
    }// End if- Extracting skip_flag

    // 12.Extracting q_qp_reduce
    if( 0 != contentSize && 12 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.q_qp_reduce );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the q_qp_reduce
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.q_qp_reduce, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : q_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.q_qp_reduce);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.q_qp_reduce, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : q_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.q_qp_reduce);
        }
    }// End if- Extracting q_qp_reduce

    // 13.Extracting q_qp_reduce
    if( 0 != contentSize && 13 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_min_on_Q );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the q_qp_reduce
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_Q, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_Q:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_Q);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_Q, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_Q:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_Q);
        }
    }// End if- Extracting qp_min_on_Q

    // 14.Extracting q_qp_reduce
    if( 0 != contentSize && 14 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_max_on_Q );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the q_qp_reduce
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_Q, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_Q:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_Q);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_Q, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_Q:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_Q);
        }
    }// End if- Extracting qp_max_on_Q

    // 15.Extracting log_q_num_minus_1
    if( 0 != contentSize && 15 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.log_q_num_minus_1 );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the log_q_num_minus_1
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.log_q_num_minus_1, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : log_q_num_minus_1:%lu\n",__FILE__, __LINE__,strmBitrateConfig.log_q_num_minus_1);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.log_q_num_minus_1, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : log_q_num_minus_1:%lu\n",__FILE__, __LINE__,strmBitrateConfig.log_q_num_minus_1);
        }
    }// End if- Extracting log_q_num_minus_1

    // 16.Extracting max_i_size_KB
    if( 0 != contentSize && 16 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.max_i_size_KB );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the max_i_size_KB
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.max_i_size_KB, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : max_i_size_KB:%lu\n",__FILE__, __LINE__,strmBitrateConfig.max_i_size_KB);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.max_i_size_KB, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : max_i_size_KB:%lu\n",__FILE__, __LINE__,strmBitrateConfig.max_i_size_KB);
        }
    }// End if- Extracting max_i_size_KB

    // 17.Extracting qp_min_on_C
    if( 0 != contentSize && 17 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_min_on_C );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_min_on_C
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_C, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_C:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_C);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_C, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_C:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_C);
        }
    }// End if- Extracting qp_min_on_C

    // 18.Extracting qp_max_on_C
    if( 0 != contentSize && 18 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_max_on_C );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_max_on_C
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_C, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_C:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_C);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_C, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_C:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_C);
        }
    }// End if- Extracting qp_max_on_C

    // 19.Extracting qp_min_on_D
    if( 0 != contentSize && 19 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_min_on_D );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_min_on_D
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_D, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_min_on_D:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_D);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_min_on_D, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_C:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_min_on_D);
        }
    }// End if- Extracting qp_min_on_D

    // 20.Extracting qp_max_on_D
    if( 0 != contentSize && 20 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.qp_max_on_D );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the qp_max_on_D
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_D, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_D:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_D);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.qp_max_on_D, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_D:%lu\n",__FILE__, __LINE__,strmBitrateConfig.qp_max_on_D);
        }
    }// End if- Extracting qp_max_on_D

    // 21.Extracting b_qp_reduce
    if( 0 != contentSize && 21 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.b_qp_reduce );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the b_qp_reduce
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.b_qp_reduce, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : qp_max_on_C:%lu\n",__FILE__, __LINE__,strmBitrateConfig.b_qp_reduce);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.b_qp_reduce, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : b_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.b_qp_reduce);
        }
    }// End if- Extracting b_qp_reduce

    // 22.Extracting c_qp_reduce
    if( 0 != contentSize && 22 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.c_qp_reduce );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the c_qp_reduce
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.c_qp_reduce, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : c_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.c_qp_reduce);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.c_qp_reduce, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : c_qp_reduce:%lu\n",__FILE__, __LINE__,strmBitrateConfig.c_qp_reduce);
        }
    }// End if- Extracting c_qp_reduce

    // 23.Extracting svbr_ness
    if( 0 != contentSize && 23 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.svbr_ness );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the svbr_ness
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.svbr_ness, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : svbr_ness:%lu\n",__FILE__, __LINE__,strmBitrateConfig.svbr_ness);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.svbr_ness, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : svbr_ness:%lu\n",__FILE__, __LINE__,strmBitrateConfig.svbr_ness);
        }
    }// End if- Extracting svbr_ness

    // 24.Extracting cbr_stable_br_fluctuation
    if( 0 != contentSize && 24 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.cbr_stable_br_fluctuation );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the cbr_stable_br_fluctuation
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.cbr_stable_br_fluctuation, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : cbr_stable_br_fluctuation:%lu\n",__FILE__, __LINE__,strmBitrateConfig.cbr_stable_br_fluctuation);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.cbr_stable_br_fluctuation, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : cbr_stable_br_fluctuation:%lu\n",__FILE__, __LINE__,strmBitrateConfig.cbr_stable_br_fluctuation);
        }
    }// End if- Extracting cbr_stable_br_fluctuation

    // 25.Extracting vbr_min_bitrate
    if( 0 != contentSize && 25 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.vbr_min_bitrate );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the vbr_min_bitrate
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.vbr_min_bitrate, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : vbr_min_bitrate:%lu\n",__FILE__, __LINE__,strmBitrateConfig.vbr_min_bitrate);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.vbr_min_bitrate, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : vbr_min_bitrate:%lu\n",__FILE__, __LINE__,strmBitrateConfig.vbr_min_bitrate);
        }
    }// End if- Extracting vbr_min_bitrate

    //26. Extracting vbr_max_bitrate
    if( 0 != contentSize && 26 == bitrateConfigIndex ) {
        if( 0 ==  strmbitrateConfigHasReadSize) {
            rembitrateConfigLength = sizeof( strmBitrateConfig.vbr_max_bitrate );
            strmbitrateConfigHasReadSize = 1;
        }

        // Reading the vbr_max_bitrate
        if( rembitrateConfigLength <= contentSize ) {
            memcpy( &strmBitrateConfig.vbr_max_bitrate, contents, rembitrateConfigLength );
            memmove( contents, contents+rembitrateConfigLength,contentSize - rembitrateConfigLength );
            contentSize -= rembitrateConfigLength;
            rembitrateConfigLength = 0;
            strmbitrateConfigHasReadSize =0;
            bitrateConfigIndex++;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : vbr_max_bitrate:%lu\n",__FILE__, __LINE__,strmBitrateConfig.vbr_max_bitrate);
        }

        //Content is empty
        else if ( rembitrateConfigLength > contentSize ) {
            memcpy( &strmBitrateConfig.vbr_max_bitrate, contents, contentSize);
            rembitrateConfigLength -= contentSize ;
            contentSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : vbr_max_bitrate:%lu\n",__FILE__, __LINE__,strmBitrateConfig.vbr_max_bitrate);
        }
    }// End if- Extracting vbr_max_bitrate

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseStreamBitrateConfig done\n",__FILE__, __LINE__);
    return realsize;
}
#endif

/*
 * @brief : Callback API to read the stream config data
 * @param : Data read
          : Size as always 1
          : nmemb as size of the data
          : User Data(pointer to the object)
 * @ret   : Size of the data with needed contents
*/
size_t XStreamerConsumer::AudioStreamConfigDataCB(char *contents, size_t size, size_t nmemb, void *userp)
{
    size_t ret = 0;
    ret = static_cast<XStreamerConsumer*> (userp)->ParseAudioStreamConfigData(contents,size,nmemb,userp);
    return ret;
}


/*
@desc       : API to parse the audio stream configuration from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        :  Size of the data with needed contents
*/
#ifdef OPTIMIZED_PARSER
size_t XStreamerConsumer::ParseAudioStreamConfigData(char* contents, size_t size, size_t nmemb, void* userp) {
    RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : ParseStreamConfigData called\n", __FILE__, __LINE__);

    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize = 0;

    while (0 != contentSize) {
        switch (audioIndex) {

            case 0:
                if (0 == hasReadSize) {
                    remaudioLength = 4;
                    hasReadSize = 1;
                    receivedSize = 0;
                    audiobufferIndex = 0;
                }

                //Read the audio configuration data from contents
                if (remaudioLength <= contentSize) {
                    memcpy((u8*)&receivedSize+ audiobufferIndex, contents, remaudioLength);
                    memmove(contents, contents + remaudioLength, contentSize - remaudioLength);
                    contentSize -= remaudioLength;
                    remaudioLength = 0;
                    audioIndex++;
                    hasReadSize = 0;
                    audiobufferIndex = 0;
                    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Size of Audio Config structure: %ld\n", __FILE__, __LINE__, receivedSize);
                }
                //Content is empty
                else if (remaudioLength > contentSize) {
                    memcpy((u8*)&receivedSize+ audiobufferIndex, contents, contentSize);
                    audiobufferIndex += contentSize;
                    remaudioLength -= contentSize;
                    contentSize = 0;
                }
                break;

            case 1:
                if (0 == hasReadSize) {
                    remaudioLength = receivedSize;
                    hasReadSize = 1;
                    audiobufferIndex = 0;

                    if (receivedSize > configBufferSize) {
                        configBuffer = (u8*)malloc(sizeof(u8) * receivedSize);
                        if (NULL == configBuffer) {
                            RDK_LOG(RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) : MALLOC for the configuraton buffer is failed for %d size\n", __FILE__, __LINE__, receivedSize);
                        }
                        else {
                            RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : Allocated configuraton buffer at 0x%x for %d size\n", __FILE__, __LINE__, configBuffer, receivedSize);
                            configBufferSize = receivedSize;
                            memset(configBuffer, 0, configBufferSize);
                        }
                    }

                } // end -if (0 == hasReadSize)

                // Read the audio configuration data
                if (remaudioLength <= contentSize) {
                    memcpy(configBuffer + audiobufferIndex, contents, remaudioLength);
                    memmove(contents, contents + remaudioLength, contentSize - remaudioLength);
                    contentSize -= remaudioLength;
                    remaudioLength = 0;
                    audiobufferIndex = 0;
                    audioIndex--;
                    hasReadSize = 0;

                    if (XSTREAMER_SUCCESS != ExtractAudioConfigBuffer(receivedSize)) {
                        RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM", "%s(%d) : Failed to copy the stream configuration to the stream_config structure\n", __FILE__, __LINE__);
                    }

                }
                //Content is empty
                else if (remaudioLength > contentSize) {
                    memcpy(configBuffer + audiobufferIndex, contents, contentSize);
                    remaudioLength -= contentSize;
                    audiobufferIndex += contentSize;
                    contentSize = 0;
                }
                //End of case 1
        }

    }
    return realsize;
}

#else
size_t XStreamerConsumer::ParseAudioStreamConfigData(char *contents, size_t size, size_t nmemb,void *userp)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseAudioStreamConfigData called\n",__FILE__, __LINE__);

    static int hasReadSize=0;
    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;

    //Check for empty content
    if( NULL == contents) {
        return -1;
    }

    //Allocate memory for the audio config
    if(NULL == strmAudioConfig) {
        strmAudioConfig =(stream_hal_audio_config *)malloc(1* sizeof(stream_hal_audio_config));
        if( NULL == strmAudioConfig) {
            RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Malloc failed for strmAudioConfig\n",__FILE__, __LINE__);
            return -1;
        }
    }
    hasReadSize = 0;

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : bufferize:%d\n",__FILE__, __LINE__,realsize);

    //Extract Audio enable flag
    if( 0 != contentSize && 0 == audioIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remaudioLength = sizeof(strmAudioConfig->audio_enable_flag);
            hasReadSize = 1;
        }

        //Reading the buffer width from the contents
        if( remaudioLength < contentSize ) {
            memcpy( &strmAudioConfig->audio_enable_flag, contents, remaudioLength );
            if( remaudioLength != contentSize) {
                memmove( contents, contents+remaudioLength,contentSize - remaudioLength );
            }
            contentSize -=  remaudioLength;
            remaudioLength = 0;
            audioIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Audio enable flag:%ld\n",__FILE__, __LINE__,strmAudioConfig->audio_enable_flag);
        }
        else if(remaudioLength == contentSize) {
            memcpy( &strmAudioConfig->audio_enable_flag, contents, remaudioLength );
            contentSize -=  remaudioLength;
            remaudioLength = 0;
            audioIndex++;
            hasReadSize = 0;
        }

        //Content is empty
        else if ( remaudioLength > contentSize ) {
            memcpy( (&strmAudioConfig->audio_enable_flag), contents, contentSize);
            //cpyIndex += contentSize;
            remaudioLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting Audio enable flag

    //Extract audio type
    if( 0 != contentSize && 1 == audioIndex && (NULL != contents)) {
        if( 0 ==  hasReadSize) {
            remaudioLength = sizeof(strmAudioConfig->stream_type);
            hasReadSize = 1;
        }

        //Reading the buffer height from the contents
        if( remaudioLength <= contentSize ) {
            memcpy( &strmAudioConfig->stream_type, contents, remaudioLength );
            memmove( contents, contents+remaudioLength,contentSize - remaudioLength );
            contentSize -=  remaudioLength;
            remaudioLength = 0;
            // cpyIndex  = 0;
            audioIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Audio type:%ld\n",__FILE__, __LINE__,strmAudioConfig->stream_type);
        }

        //Content is empty
        else if ( remaudioLength > contentSize ) {
            memcpy( (&strmAudioConfig->stream_type), contents, contentSize);
            //cpyIndex += contentSize;
            remaudioLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting audio type

    //Extract sample rate
    if( 0 != contentSize && 2 == audioIndex && (NULL != contents)) {
        if( 0 ==  hasReadSize) {
            remaudioLength = sizeof(strmAudioConfig->sample_rate);
            hasReadSize = 1;
        }

        //Reading the buffer height from the contents
        if( remaudioLength <= contentSize ) {
            memcpy( &strmAudioConfig->sample_rate, contents, remaudioLength );
            memmove( contents, contents+remaudioLength,contentSize - remaudioLength );
            contentSize -=  remaudioLength;
            remaudioLength = 0;
            // cpyIndex  = 0;
            audioIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Audio sample rate:%ld\n",__FILE__, __LINE__,strmAudioConfig->sample_rate);
        }

        //Content is empty
        else if ( remaudioLength > contentSize ) {
            memcpy( (&strmAudioConfig->sample_rate), contents, contentSize);
            //cpyIndex += contentSize;
            remaudioLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting sample rate

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseAudioStreamConfigData done\n",__FILE__, __LINE__);
    return realsize;
}
#endif

/*
 * @brief : API to initialize overlay
 * @param : Nil
 * @ret   : 0: XSTREAMER_SUCCESS
            -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::InitOverlay()
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : InitOverlay invoked\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/InitOverlay");

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - Get stream config\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : InitOverlay done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
 * @brief : API to set the overlay
 * @param : OverlayInfo structure
 * @ret   : 0: XSTREAMER_SUCCESS
            -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetOverlay(overlayInfo *overlay_Info)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetOverlay invoked\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[300];
    sprintf( startRequest, "127.0.0.1:8010/SetOverlay&streamID=%d&areaID=%d&x=%d&y=%d&BMPfilename=%s&alpha=%d",
                            overlay_Info->streamID,
                            overlay_Info->areaID,
                            overlay_Info->x,
                            overlay_Info->y,
                            overlay_Info->BMPfilename,
                            overlay_Info->alpha );

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetOverlay\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetOverlay done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
 * @brief : API to disable the overlay
 * @param : Stream Id
          : Aread Id
 * @ret   : 0: XSTREAMER_SUCCESS
          : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::DisableOverlay(overlayStreamID streamId, overlayAreaID areaId)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : DisableOverlay invoked\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/DisableOverlay&streamID=%d&areaID=%d&", streamId, areaId);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return -1;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - DisableOverlay\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : DisableOverlay done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to parse the audio data read from producer
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        : Size of the data with needed contents
*/
#ifdef OPTIMIZED_PARSER
size_t XStreamerConsumer::ParseAudioData(u8 *contents, size_t size, size_t nmemb, void *userp)
{
    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize=0;

	while(contentSize != 0 ) {

		switch (audioReadIndex)
		{
			case 0:
				if( 0 ==  hasReadSize) {
					audioRemLength =4;
					hasReadSize =1;
					audioCpyIndex  =0;
					audioReceivedFrameSize =0;
				}

				//Reading the frame size from the contents
				if( audioRemLength <= contentSize ) {
					memcpy( (u8 *)&audioReceivedFrameSize + audioCpyIndex, contents, audioRemLength );
					memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
					contentSize -=audioRemLength;
					audioRemLength =0;
					audioCpyIndex =0;
					audioReadIndex++;
					hasReadSize =0;
					//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Framesize:%ld\n",__FILE__, __LINE__, audioReceivedFrameSize);
				}
				//Content is empty
				else if ( audioRemLength > contentSize ) {
					memcpy( (u8 *)&audioReceivedFrameSize + audioCpyIndex, contents, contentSize);
					audioCpyIndex += contentSize;
					audioRemLength -= contentSize ;
					contentSize = 0;
				}
				break;

			case 1:
				if( 0 ==  hasReadSize) {
					audioRemLength =audioReceivedFrameSize;
					hasReadSize = 1;
					audioCpyIndex =0;

					if(audioReceivedFrameSize > audioFrameBufferSize) {
						u8 *ptr =(u8 *)realloc(audioFrameBuffer, sizeof(u8) * audioReceivedFrameSize);
						if(NULL == ptr) {
							RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the frame buffer is failed for %d size\n", __FILE__, __LINE__, audioReceivedFrameSize);
						}
						else {
							audioFrameBuffer =ptr;
							audioFrameBufferSize =audioReceivedFrameSize;
							//RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Allocation for the frame buffer is success for %d size\n", __FILE__, __LINE__, audioReceivedFrameSize);
							memset(audioFrameBuffer, 0, audioFrameBufferSize);
						}
					}
					else {
						//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Set 0 to audioFrameBuffer\n",__FILE__, __LINE__);
						memset(audioFrameBuffer, 0, audioFrameBufferSize);
					}
				}

				// Reading the frame
				if( audioRemLength <= contentSize ) {
					memcpy(audioFrameBuffer+audioCpyIndex, contents, audioRemLength );
					memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
					contentSize -= audioRemLength;
					audioRemLength = 0;
					audioCpyIndex =0 ;
					audioReadIndex--;
					hasReadSize =0;

					mtxFrameInfo.lock();

					if( XSTREAMER_SUCCESS == CopyToIntermediateAudioBuffer(audioReceivedFrameSize) ) {

						// noone has read the frame yet and next frame is ready as well so, flush out the already written one byte from pipe
						if ((_isAudioFrameReady == true) && (pfd[0] != -1)) {
							char rbuf[1]={0};
							read(pfd[0], rbuf, 1);
						}

						// write one byte to pipe now
						if (pfd[1] != -1) {
							char wbuf[1] = {0};
							write(pfd[1], wbuf, sizeof(wbuf));
						}
						_isAudioFrameReady =true;

#if 0
						static int p_frame_count = 0;
						if(intermediateFrameInfoAudio->pic_type == 3) {
							//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : known frame type %d\n",__FILE__, __LINE__, intermediateFrameInfoAudio->pic_type );
							p_frame_count++;
						}
						else if (intermediateFrameInfoAudio->pic_type == 1) {
							//RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : P-Frame Count = %d I-frame Count = 1\n",__FILE__, __LINE__, p_frame_count );
							p_frame_count = 0;
						}
						else {
							RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Unknown frame type %d\n",__FILE__, __LINE__, intermediateFrameInfoAudio->pic_type );
						}
#endif
					}

					mtxFrameInfo.unlock();

					RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame extracted from buffer\n",__FILE__, __LINE__);
				}
				//Content is empty
				else if ( audioRemLength > contentSize ) {
					memcpy( audioFrameBuffer+audioCpyIndex, contents, contentSize);
					audioRemLength -= contentSize ;
					audioCpyIndex += contentSize ;
					contentSize = 0;
				}
		}
	}
	return realsize;
}
#else
size_t XStreamerConsumer::ParseAudioData(u8 *contents, size_t size, size_t nmemb, void *userp)
{
    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize=0;

    // 1.Extracting frame size
PARSEAUDIO:
    if( 0 != contentSize && 0 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
            audioRemLength = 4;
            hasReadSize = 1;
        }
        //Reading the frame size from the contents
        if( audioRemLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfoAudio->frame_size) + audioCpyIndex, contents, audioRemLength );
            memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
            contentSize -=  audioRemLength;
            audioRemLength = 0;
            audioCpyIndex  = 0;
            audioReadIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Framesize:%ld\n",__FILE__, __LINE__,frameInfoAudio->frame_size);
        }
        //Content is empty
        else if ( audioRemLength > contentSize ) {
            memcpy( ((u8 *)&frameInfoAudio->frame_size)+audioCpyIndex, contents, contentSize);
            audioCpyIndex += contentSize;
            audioRemLength -= contentSize ;
            contentSize = 0;
        }

        if(frameInfoAudio->frame_size > _encConsumerFrameSizeAudio) {

            u8 *ptr =(u8 *)realloc(frameInfoAudio->frame_ptr, sizeof(u8) * frameInfoAudio->frame_size);
            if(NULL == ptr) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the Audio consumer buffer failed for %d size\n",__FILE__, __LINE__, frameInfoAudio->frame_size);
            }
            else {
                frameInfoAudio->frame_ptr = ptr;
                _encConsumerFrameSizeAudio = frameInfoAudio->frame_size;
                memset(frameInfoAudio->frame_ptr, 0, _encConsumerFrameSizeAudio);
            }
        }
        else {
            memset(frameInfoAudio->frame_ptr, 0, _encConsumerFrameSizeAudio);
        }
    }//  End if- Extracting frame size

    // 2.Extracting frame
    if( 0 != contentSize && 1 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
            audioRemLength = frameInfoAudio->frame_size;
            hasReadSize = 1;
        }
        // Reading the frame
        if( audioRemLength <= contentSize ) {
            memcpy( frameInfoAudio->frame_ptr+audioCpyIndex, contents, audioRemLength );
            memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
            contentSize -= audioRemLength;
            audioRemLength = 0;
            audioCpyIndex =0 ;
            audioReadIndex++;
            hasReadSize =0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Frame extracted from buffer\n",__FILE__, __LINE__);
        }
        //Content is empty
        else if ( audioRemLength > contentSize ) {
            memcpy( frameInfoAudio->frame_ptr+audioCpyIndex, contents, contentSize);
            audioRemLength -= contentSize ;
            audioCpyIndex += contentSize ;
            contentSize = 0;
        }
    }// End if- Extracting frame

    // 3.Extracting stream_id
    if( 0 != contentSize && 2 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
                audioRemLength = (sizeof(frameInfoAudio->stream_id));
                hasReadSize = 1;
            }
            //Read the stream ID
            if( audioRemLength <= contentSize ) {
                    memcpy( ((u8 *)&frameInfoAudio->stream_id)+audioCpyIndex, contents, audioRemLength );
                    memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                    contentSize -= audioRemLength;
                    audioRemLength = 0;
                    audioCpyIndex  = 0;
                    audioReadIndex++;
                hasReadSize =0;
                    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : streamid:%d\n",__FILE__, __LINE__,frameInfoAudio->stream_id);
            }
            //Empty content
            else if ( audioRemLength > contentSize ) {
                    memcpy( ((u8 *)&frameInfoAudio->stream_id)+audioCpyIndex, contents, contentSize);
                    audioCpyIndex += contentSize;
                    audioRemLength -= contentSize ;
                    contentSize = 0;
            }
    }// End if - Extracting stream_id

   // 4. Extracting stream_type
   if( 0 != contentSize && 3 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
            audioRemLength = (sizeof(frameInfoAudio->stream_type));
            hasReadSize = 1;
        }
        //Reading the stream type
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->stream_type)+audioCpyIndex, contents, audioRemLength ); //verify memcpy need to repoint the content address
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
            hasReadSize = 0;
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : streamtype:%d\n",__FILE__, __LINE__,frameInfoAudio->stream_type);
        }
        //Empty content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)frameInfoAudio->stream_type)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    }//End if - Extracting stream type

    // 5. Extracting pic_type
    if( 0 != contentSize && 4 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
            audioRemLength = (sizeof(frameInfoAudio->pic_type));
            hasReadSize = 1;
        }
        // Extract the picture type
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->pic_type)+audioCpyIndex, contents, audioRemLength );
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
                hasReadSize = 0;
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : pictype:%ld\n",__FILE__, __LINE__,frameInfoAudio->pic_type);
        }
        //Empty content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->pic_type)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    }// End if - Extracting pic_type

   // 6.Extracting frame_num
   if( 0 != contentSize && 5 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
                audioRemLength = (sizeof(frameInfoAudio->frame_num) );
                hasReadSize = 1;
        }
        //Read the frame number
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->frame_num)+audioCpyIndex, contents, audioRemLength ); //verify memcpy need to repoint the content address
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
            hasReadSize = 0;
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : frame_num:%ld\n",__FILE__, __LINE__,frameInfoAudio->frame_num);
        }
    // Empty content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->frame_num)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    }// End if - Extracting frame_num

   // 7. Extracting jpeg_quality
   if( 0 != contentSize && 6 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
                audioRemLength = (sizeof(frameInfoAudio->jpeg_quality) );
                hasReadSize = 1;
        }
        //Read the JPEG quality
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->jpeg_quality)+audioCpyIndex, contents, audioRemLength );
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
                hasReadSize = 0;
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : jpegqlty:%ld\n",__FILE__, __LINE__,frameInfoAudio->jpeg_quality);
        }

        //Empty content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->jpeg_quality)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    }// End if - Extract JPEG quality

    // 8. Extracting width
    if( 0 != contentSize && 7 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
                audioRemLength = (sizeof(frameInfoAudio->width) );
                hasReadSize = 1;
        }
        //Read the Width
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->width)+audioCpyIndex, contents, audioRemLength );
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
                hasReadSize = 0;
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : width:%ld\n",__FILE__, __LINE__,frameInfoAudio->width);
        }
        //Empty content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->width)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    }//End if - Extracting width

    // 9. Extracting height
    if( 0 != contentSize && 8 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
                audioRemLength = (sizeof(frameInfoAudio->height) );
                hasReadSize = 1;
        }
        //Read the height
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->height)+audioCpyIndex, contents, audioRemLength );
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
                hasReadSize = 0;
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Height:%ld\n",__FILE__, __LINE__,frameInfoAudio->height);
        }
        //Empty Content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->height)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    }// End if - Extracting height

    // 10. Extracting timestamp
    if( 0 != contentSize && 9 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
                audioRemLength = (sizeof(frameInfoAudio->frame_timestamp) );
                hasReadSize = 1;
        }
        //Read the height
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->frame_timestamp)+audioCpyIndex, contents, audioRemLength );
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
                hasReadSize = 0;
        }
        //Empty Content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->frame_timestamp)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    }// End if - Extracting timestamp

    // 11. Extracting arm_pts
    if( 0 != contentSize && 10 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
                audioRemLength = (8 );
                hasReadSize = 1;
        }
        //Read arm_pts
        if( audioRemLength <= contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->arm_pts)+audioCpyIndex, contents, audioRemLength );
                memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
                contentSize -= audioRemLength;
                audioRemLength = 0;
                audioCpyIndex  = 0;
                audioReadIndex++;
                hasReadSize = 0;
                RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : arm_pts:%lld\n",__FILE__, __LINE__,frameInfoAudio->arm_pts);
        }
        //Empty Content
        else if ( audioRemLength > contentSize ) {
                memcpy( ((u8 *)&frameInfoAudio->arm_pts)+audioCpyIndex, contents, contentSize);
                audioCpyIndex += contentSize;
                audioRemLength -= contentSize ;
                contentSize = 0;
        }
    } // End if -Extracting arm_pts

    // 12. Extracting dsp_pts
    if( 0 != contentSize && 11 == audioReadIndex ) {
        if( 0 ==  hasReadSize) {
            audioRemLength = (8 );
            hasReadSize = 1;
        }

        //Read the dsp_pts
        if( audioRemLength <= contentSize ) {
            memcpy( ((u8 *)&frameInfoAudio->dsp_pts)+audioCpyIndex, contents, audioRemLength ); //verify memcpy need to repoint the content address
            memmove( contents, contents+audioRemLength,contentSize - audioRemLength );
            contentSize -= audioRemLength;
            audioRemLength = 0;
            audioCpyIndex  = 0;
            audioReadIndex = 0;
            hasReadSize = 0;

            mtxFrameInfo.lock();

            if( (frameInfoAudio != NULL) && (frameInfoAudio->frame_ptr != NULL) && (intermediateFrameInfoAudio != NULL)) {

                if(frameInfoAudio->frame_size > _encInterFrameSizeAudio) {
                    u8 *ptr =(u8 *)realloc(intermediateFrameInfoAudio->frame_ptr, sizeof(u8) * frameInfoAudio->frame_size);
                    if(NULL == ptr) {
                        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Reallocation for the intermediate buffer is failed for %d size\n",__FILE__, __LINE__, frameInfoAudio->frame_size);
                    }
                    else {
                        intermediateFrameInfoAudio->frame_ptr = ptr;
                         _encInterFrameSizeAudio =frameInfoAudio->frame_size;
                        memset(intermediateFrameInfoAudio->frame_ptr, 0, _encInterFrameSizeAudio);
                    }
                }
                else {
                    memset(intermediateFrameInfoAudio->frame_ptr, 0, _encInterFrameSizeAudio);
                }

                if(intermediateFrameInfoAudio->frame_ptr == NULL) {
                    mtxFrameInfo.unlock();
                }
                else {

                    intermediateFrameInfoAudio->stream_id = frameInfoAudio->stream_id;
                    intermediateFrameInfoAudio->stream_type = frameInfoAudio->stream_type;
                    intermediateFrameInfoAudio->pic_type = frameInfoAudio->pic_type;

                    memcpy( intermediateFrameInfoAudio->frame_ptr, frameInfoAudio->frame_ptr, frameInfoAudio->frame_size );
                    intermediateFrameInfoAudio->frame_num  = frameInfoAudio->frame_num;
                    intermediateFrameInfoAudio->frame_size  = frameInfoAudio->frame_size;
                    intermediateFrameInfoAudio->jpeg_quality  = frameInfoAudio->jpeg_quality;
                    intermediateFrameInfoAudio->width  = frameInfoAudio->width;
                    intermediateFrameInfoAudio->height  = frameInfoAudio->height;
                    intermediateFrameInfoAudio->frame_timestamp  = frameInfoAudio->frame_timestamp;
                    intermediateFrameInfoAudio->arm_pts  = frameInfoAudio->arm_pts;
                    intermediateFrameInfoAudio->dsp_pts  = frameInfoAudio->dsp_pts;

                    // noone has read the frame yet and next frame is ready as well so, flush out the already written one byte from pipe
                    if ( (_isAudioFrameReady == true) && (pfd[0] != -1) ) {
                        char rbuf[1]={0};
                        read(pfd[0], rbuf, 1);
                    }

                    // write one byte to pipe now
                    if (pfd[1] != -1) {
                        char wbuf[1] = {0};
                        write(pfd[1], wbuf, sizeof(wbuf));
                    }

                    _isAudioFrameReady =true;
                    mtxFrameInfo.unlock();
                }
            }
            else {
                mtxFrameInfo.unlock();
            }

            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : dsp_pts:%lld\n",__FILE__, __LINE__,frameInfoAudio->dsp_pts);
            if(0 != contentSize) {
                goto PARSEAUDIO;
            }
        }
        // Empty Content
        else if ( audioRemLength > contentSize ) {
            memcpy( ((u8 *)&frameInfoAudio->dsp_pts)+audioCpyIndex, contents, contentSize);
            audioCpyIndex += contentSize;
            audioRemLength -= contentSize ;
            contentSize = 0;
        }
    }// End if - Extracting dsp_pts

    return realsize;
}
#endif

/*
@desc       : Audio call back function
@param      : Data read
            : Size of the data
            : nmemb
            : User input
@ret        : Size of the data with needed contents
*/
size_t XStreamerConsumer::EncodedStreamAudioCB(u8 *contents, size_t size, size_t nmemb, void *userp)
{
    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked EncodedStream Audio call back method for data of size %d\n", __FILE__, __LINE__, size*nmemb);
    size_t ret = 0;
    ret = static_cast <XStreamerConsumer*>(userp)->ParseAudioData(contents, size, nmemb, userp);
    return ret;
}

/*
@desc       :  API to notify xStreamer Dynamic logging
@param      :  Module name and log level
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::DynamicLogging(const char *moduleName, const char *loggingLevel)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :DynamicLogging called\n",__FILE__, __LINE__);
    RDK_LOG_ControlCB(moduleName, NULL, loggingLevel, 1);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/NotifyDynamicLogging&module=%s&loglevel=%s&", moduleName, loggingLevel);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        return XSTREAMER_FAILURE;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - Dynamic Logging\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :DynamicLogging done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to set the zoom of a video buffer
@param      : Flag used to identify video stream buffer, valid range is 0~3
            : width of zoom box
            : height of zoom box
            : xOffset of bottom left corner of zoom
            : yOffset of bottom left corner of zoom
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetZoom(u16 buffer_id, u32 width, u32 height, u32 xOffset, u32 yOffset)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAMs","%s(%d) :SetZoom called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[500] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetZoom&keyvalue=%d&width=%lu&height=%lu&xOffset=%lu&yOffset=%lu&", buffer_id, width, height, xOffset, yOffset);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize the CURL - SetZoom\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetZoom\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetZoom done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to set the pan of a video buffer
@param      : Flag used to identify video stream buffer, valid range is 0~3
            : x shift of zoom window
            : y shift of zoom window
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::SetPan(u16 buffer_id, int xShift, int yShift)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :SetPan called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/SetPan&keyvalue=%d&xShift=%d&yShift=%d&", buffer_id, xShift, yShift);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize the CURL - SetZoom\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - SetPan\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetPan done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc       : API to reset zoom of the corresponding buffer
@param      : Flag used to identify video stream buffer, valid range is 0~3
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::ResetZoom(u16 buffer_id)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAMs","%s(%d) :ResetZoom called\n",__FILE__, __LINE__);

    CURL *curl_handle;
    CURLcode res;
    char startRequest[500] = {'\0'};
    sprintf( startRequest, "127.0.0.1:8010/ResetZoom&keyvalue=%d&", buffer_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init(  );
    if( curl_handle ==  NULL ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize the CURL - SetZoom\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt( curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - ResetZoom\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ResetZoom done\n",__FILE__, __LINE__);
    return XSTREAMER_SUCCESS;
}

/*
@desc   : API to parse the zoom from producer
@param  : Data read
        : Size of the data
        : nmemb
        : User input
@ret    :  Size of the data with needed contents
*/
size_t XStreamerConsumer::ParseZoom(char *contents, size_t size, size_t nmemb,void *userp)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : ParseZoom called\n",__FILE__, __LINE__);

    //Check if the content read from the socket is empty or not
    if( NULL == contents) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Empty content !!!\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    size_t realsize = size * nmemb;
    u32  contentSize = (u32)realsize;
    static int hasReadSize=0;

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : bufferize:%d\n",__FILE__, __LINE__,contentSize);

    hasReadSize = 0;
    //Extract zoom width
    if( 0 != contentSize && 0 == readZoomIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remZoomLength = sizeof(width);
            hasReadSize = 1;
        }

        //Reading the zoom width from the contents
        if( remZoomLength < contentSize ) {
            memcpy( &width, contents, remZoomLength );
            if( remZoomLength != contentSize) {
                memmove( contents, contents+remZoomLength,contentSize - remZoomLength );
            }
            contentSize -=  remZoomLength;
            remZoomLength = 0;
            readZoomIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Zoom width:%ld, %s\n",__FILE__, __LINE__,width, contents);
        }
        else if(remZoomLength == contentSize) {
            memcpy( &width, contents, remZoomLength );
            contentSize -=  remZoomLength;
            remZoomLength = 0;
            readZoomIndex++;
            hasReadSize = 0;
        }

        //Content is empty
        else if ( remZoomLength > contentSize ) {
            memcpy(&width, contents, contentSize);
            //cpyIndex += contentSize;
            remZoomLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting zoom height

    //Extract zoom height
    if( 0 != contentSize && 1 == readZoomIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remZoomLength = sizeof(height);
            hasReadSize = 1;
        }

        //Reading the zoom width from the contents
        if( remZoomLength <= contentSize ) {
            memcpy( &height, contents, remZoomLength );
            memmove( contents, contents+remZoomLength,contentSize - remZoomLength);
            contentSize -=  remZoomLength;
            remZoomLength = 0;
            readZoomIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Zoom height:%ld, %s\n",__FILE__, __LINE__,height, contents);
        }
        //Content is empty
        else if ( remZoomLength > contentSize ) {
            memcpy(&height, contents, contentSize);
            //cpyIndex += contentSize;
            remZoomLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting zoom width

    //Extract zoom xOffset
    if( 0 != contentSize && 2 == readZoomIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remZoomLength = sizeof(xOffset);
            hasReadSize = 1;
        }

        //Reading the zoom width from the contents
        if( remZoomLength <= contentSize ) {
            memcpy( &xOffset, contents, remZoomLength );
            memmove( contents, contents+remZoomLength,contentSize - remZoomLength);
            contentSize -=  remZoomLength;
            remZoomLength = 0;
            readZoomIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Zoom xOffset:%ld, %s\n",__FILE__, __LINE__,xOffset, contents);
        }
        //Content is empty
        else if ( remZoomLength > contentSize ) {
            memcpy(&xOffset, contents, contentSize);
            //cpyIndex += contentSize;
            remZoomLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting zoom xOffset

    //Extract zoom yOffset
    if( 0 != contentSize && 3 == readZoomIndex && (NULL != contents ) ) {
        if( 0 ==  hasReadSize) {
            remZoomLength = sizeof(yOffset);
            hasReadSize = 1;
        }

        //Reading the zoom width from the contents
        if( remZoomLength <= contentSize ) {
            memcpy( &yOffset, contents, remZoomLength );
            memmove( contents, contents+remZoomLength,contentSize - remZoomLength);
            contentSize -=  remZoomLength;
            remZoomLength = 0;
            readZoomIndex++;
            hasReadSize = 0;
            RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Zoom yOffset:%ld, %s\n",__FILE__, __LINE__,yOffset, contents);
        }
        //Content is empty
        else if ( remZoomLength > contentSize ) {
            memcpy(&yOffset, contents, contentSize);
            //cpyIndex += contentSize;
            remZoomLength -= contentSize ;
            contentSize = 0;
        }
    }//  End if- Extracting zoom yOffset

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ParseZoom done\n",__FILE__, __LINE__);
    return realsize;
}

/*
 * @brief : Callback API to read the buffer zoom
 * @param : Data read
          : Size as always 1
          : nmemb as size of the data
          : User Data(pointer to the object)
 * @ret   : Size of the data with needed contents
*/
size_t XStreamerConsumer::ZoomCB(char *contents, size_t size, size_t nmemb, void *userp)
{
    size_t ret = 0;
    ret = static_cast<XStreamerConsumer*> (userp)->ParseZoom(contents,size,nmemb,userp);
    return ret;
}

/*
@desc       : API to initialize the CURL for reading zoom configuration
@param      : Flag used to identify buffer, valid range is 0~3
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
CURL* XStreamerConsumer::GetZoomConfigInitCurl(u16 buffer_id)
{
    RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :GetZoomConfigInitCurl called\n",__FILE__, __LINE__);

    CURL *curl_handle = NULL;
    CURLcode res;
    char startRequest[100] = {'\0'};
    sprintf(startRequest, "127.0.0.1:8010/GetZoom&keyvalue=%d&", buffer_id);

    curl_global_init( CURL_GLOBAL_ALL );
    curl_handle = curl_easy_init( );
    if(curl_handle ==  NULL) {
        return curl_handle;
    }
#if (defined S5L) || (defined S2L35M)
    // Since libcurl 7.66.0, requires option CURLOPT_HTTP09_ALLOWED set to 1L to allow HTTP/0.9 responses.
    curl_easy_setopt( curl_handle, CURLOPT_HTTP09_ALLOWED, 1L);
#endif
    curl_easy_setopt( curl_handle, CURLOPT_URL, startRequest );//setting the URL
    curl_easy_setopt(curl_handle, CURLOPT_WRITEFUNCTION, XStreamerConsumer::ZoomCB); //registering callback function for reading the buffer
    curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, this);
    curl_easy_setopt(curl_handle, CURLOPT_USERAGENT, "libcurl-agent/1.0" );

    RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamConfigInitCurl done\n",__FILE__, __LINE__);
    return curl_handle;
}

/*
@desc       : API to read the zoom of the specific video buffer
@param      : buffer_id used to identify video stream profile, valid range is 0~3
            : zoom info structure to store information
@ret        :  0: XSTREAMER_SUCCESS
            : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerConsumer::GetZoom(u16 buffer_id, stream_hal_zoom_info *pconf)
{
  RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetZoom called\n",__FILE__, __LINE__);

    CURL *curl_handle;

    // Initialize CURL for reading the stream configuration
    curl_handle = GetZoomConfigInitCurl(buffer_id);
    if( curl_handle == NULL ) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Curl handle did not initalize\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    //Perform the operation
    if( XSTREAMER_SUCCESS != PerformRequestedOperation(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to perform the operation - Get Zoom\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    // Return back the config data read from the Xstreamer
    if(NULL != pconf) {
        pconf->height = height;
        pconf->width = width;
        pconf->x = xOffset;
        pconf->y = yOffset;
    }
#ifdef OPTIMIZED_PARSER
    if (NULL != configBuffer) {
        free(configBuffer);
        configBuffer = NULL;
	}
    //reset the buffer size
    configBufferSize = 0;
#endif

    //Close the CURL
    if( XSTREAMER_SUCCESS != CurlCleanUp(curl_handle)) {
        RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release the CURL handle\n",__FILE__, __LINE__);
        return XSTREAMER_FAILURE;
    }

    RDK_LOG(RDK_LOG_DEBUG, "LOG.RDK.XSTREAM","%s(%d) : GetZoom done %d*%d xOffset %d yOffset %d \n", __FILE__, __LINE__, pconf->width, pconf->height, pconf->x, pconf->y);
    return XSTREAMER_SUCCESS;
}
