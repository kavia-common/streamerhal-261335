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
* Date  : 22 Aug 2019
*
**/

#include "xStreamerAgent.h"

/*
@desc       : XStreamerAgent Constructor
@param      : void
@ret        :
*/
XStreamerAgent::XStreamerAgent()
{
}

/*
@desc           : API to initialize the resource before read YUV/ME video frames
@param          : void
@ret            :  0: XSTREAMER_SUCCESS
                : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerAgent::RAWInit(u16 buffer_id, bool bypass_gdmacopy)
{       
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : RAW_Init called\n", __FILE__, __LINE__);
        
        if (stream_hal_get_camera_handler() < 0) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Error while retrieving the camera handler, RAW initialization failed\n", __FILE__, __LINE__);
                return XSTREAMER_FAILURE;
        }
        
        //IOCTL called for initilaizing the resource to read raw frame
        if (XSTREAMER_SUCCESS != stream_hal_raw_init(buffer_id, bypass_gdmacopy)) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : RAW initialization failed\n", __FILE__, __LINE__);
                return XSTREAMER_FAILURE;
        }
        
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : RAW initialization success\n", __FILE__, __LINE__);
        return XSTREAMER_SUCCESS;
}

/*
@desc           : API to read raw video frames
@param          : Flag used to identify source buffer
                : Flag used to identify data type, 0: YUV data, 1: ME data
@param(out)     : structure to save the raw video frame information
@ret            :  0: XSTREAMER_SUCCESS
                : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerAgent::ReadRAWFrame(u16 buffer_id, u16 data_type, stream_hal_raw_info* p_rawdata_frame_info, bool bypass_gdmacopy)
{
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked ReadRawFrame for buffer %d\n", __FILE__, __LINE__, buffer_id);

        if (NULL == p_rawdata_frame_info) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) :Input structure for raw_frame_info is NULL\n",__FILE__, __LINE__);
                return XSTREAMER_FAILURE;
        }

        //IOCTL called for reading the raw frames
        if (XSTREAMER_SUCCESS != stream_hal_read_raw_frame(buffer_id, data_type, p_rawdata_frame_info, bypass_gdmacopy)) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Couldn't read raw frame\n", __FILE__, __LINE__);
                return XSTREAMER_FAILURE;
        }

        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ReadRawFrame success for buffer %d\n", __FILE__, __LINE__, buffer_id);
        return XSTREAMER_SUCCESS;
}

/*
@desc           : API to close the interface used to read YUV/ME video frames
@param          : void
@ret            :  0: XSTREAMER_SUCCESS
                : -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerAgent::RAWClose()
{
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked RAW_Close\n", __FILE__, __LINE__);

        //IOCTL called to release the resource used for reading raw frames
        if (XSTREAMER_SUCCESS != stream_hal_raw_close()) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to close the interface to read raw frames\n", __FILE__, __LINE__);
                return XSTREAMER_FAILURE;
        }

        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : RAW_Close success\n", __FILE__, __LINE__);
        return XSTREAMER_SUCCESS;
}
