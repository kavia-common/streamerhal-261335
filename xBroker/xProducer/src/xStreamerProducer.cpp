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

#include "xStreamerProducer.h"

/*
@desc       : Constructor
@param      : void
@ret        : void
*/
XStreamerProducer::XStreamerProducer() : m_hdr_mode(-1)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked XStreamerProducer Constructor\n", __FILE__, __LINE__);
}
/*
@desc       : Initializes the VIN device parameters
@param      : void
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t  XStreamerProducer::PrepareVIN()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked PrepareVIN()\n", __FILE__, __LINE__);

	memset(&vin_param, 0, sizeof(stream_hal_vin_param));
	vin_param.vsrc_id = 0;
#ifdef S5L
	int vin_mode = 0;
	m_settings.print();
	m_settings.get("vin-mode",vin_mode);
	if(vin_mode)
		vin_param.vin_mode = AMBA_VIDEO_MODE_2592_1944;
	else
		vin_param.vin_mode = AMBA_VIDEO_MODE_1920_1080;
	int flip = 1;
	m_settings.get("vin-flip",flip);
	vin_param.flip = flip;
	int mirror = 1;
	m_settings.get("vin-mirror",mirror);
	vin_param.mirror = mirror;
#else
#if defined(S2L35M) || defined(S2L)
	m_settings.get("vin-mode",vin_param.vin_mode);
	m_settings.get("vin-flip",vin_param.flip);
	m_settings.get("vin-mirror",vin_param.mirror);
#else
	vin_param.vin_mode = AMBA_VIDEO_MODE_2688_1520;
	vin_param.flip = 0;
	vin_param.mirror = 0;
#endif
#endif
	int hdr_mode = AMBA_VIDEO_LINEAR_MODE;
	m_settings.get("vin-hdr_mode",hdr_mode);

	//Skip HDR mode from config file if already set.
	if (m_hdr_mode != -1) {
		RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Skip the HDR mode(%d) from config file. HDR mode is %d\n", __FILE__, __LINE__, hdr_mode, m_hdr_mode);
		hdr_mode = m_hdr_mode;
	}
	else {
		RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Apply the HDR mode(%d) from config file. HDR mode is %d\n", __FILE__, __LINE__, hdr_mode, hdr_mode);
	}

	vin_param.hdr_mode = hdr_mode;
	int vin_fps = VIN_FRAMERATE;
	m_settings.get("vin-fps",vin_fps);
	vin_param.vin_fps = vin_fps;
#ifdef S2L35M
	vin_param.bayer_pattern = VINDEV_BAYER_PATTERN_BG;
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Initilizing bayer_pattern to default %d\n", __FILE__, __LINE__, vin_param.bayer_pattern);
#elif defined(S3L)
	vin_param.bayer_pattern = VINDEV_BAYER_PATTERN_AUTO;
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Initilizing bayer_pattern to default %d\n", __FILE__, __LINE__, vin_param.bayer_pattern);
#else
	if (AMBA_VIDEO_LINEAR_MODE == hdr_mode) {
		vin_param.bayer_pattern = VINDEV_BAYER_PATTERN_AUTO;
		RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Initilizing bayer_pattern to %d\n", __FILE__, __LINE__,vin_param.bayer_pattern);
	}
	else if (AMBA_VIDEO_2X_HDR_MODE == hdr_mode) {
		// VINDEV_BAYER_PATTERN_GR=2 ,  VINDEV_BAYER_PATTERN_AUTO=255, VINDEV_BAYER_PATTERN_BG=1
		vin_param.bayer_pattern = VINDEV_BAYER_PATTERN_GR;
		RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Initilizing bayer_pattern to %d\n", __FILE__, __LINE__,vin_param.bayer_pattern);
	}
	else {
		vin_param.bayer_pattern = VINDEV_BAYER_PATTERN_AUTO;
		RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : hdr_mode not found, Initilizing bayer_pattern to default %d\n", __FILE__, __LINE__,vin_param.bayer_pattern);
	}
#endif

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : vin_param.vsrc_id = %d ,vin_param.vin_mode= %d, flip =%d ,vin-mirror =%d,vin-hdr_mode=%d,vin_fps=%d	\n", __FILE__, __LINE__, vin_param.vsrc_id,vin_param.vin_mode,vin_param.flip,vin_param.mirror,vin_param.hdr_mode,vin_param.vin_fps);
	return XSTREAMER_SUCCESS;
}

/*
@desc       : Initialization of system resource limit
@param      : Video mode
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::PrepareSystemResourceLimit(int hdr_mode)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked PrepareSystemResourceLimit\n", __FILE__, __LINE__);

	int index =0;
        u32 lstream_dummy_latency_flag= 0;
        u32 extra_buff= 2;
	memset(&system_resource_limit, 0, sizeof(stream_hal_system_resource_limit));
#ifdef S2L35M
	system_resource_limit.encode_mode = DSP_ADVANCED_ISO_MODE;
#else
	system_resource_limit.encode_mode = DSP_HDR_LINE_INTERLEAVED_MODE;
#endif
	system_resource_limit.max_num_encode = MAX_NUM_ENCODER;
	system_resource_limit.max_num_cap_sources = MAX_NUM_SOURCE_BUFFER;

	if (AMBA_VIDEO_LINEAR_MODE == hdr_mode) {
		system_resource_limit.exposure_num = 1;
	}
	else if (AMBA_VIDEO_2X_HDR_MODE == hdr_mode) {
		system_resource_limit.exposure_num = 2;
	}

	//Initialization of buffer width and height
	u32 width= BUFFER_0_WIDTH;
	u32 height= BUFFER_0_HEIGHT;
	m_settings.get("src-buffer_0_width",width);
	m_settings.get("src-buffer_0_height",height);
	system_resource_limit.buf_max_size[0].width = width;
	system_resource_limit.buf_max_size[0].height = height;
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :src-buffer_0_width =%d src-buffer_0_height=%d\n",__FILE__, __LINE__,width,height);

	width= BUFFER_1_WIDTH;
	height= BUFFER_1_HEIGHT;
	m_settings.get("src-buffer_1_width",width);
	m_settings.get("src-buffer_1_height",height);
	system_resource_limit.buf_max_size[1].width = width;
	system_resource_limit.buf_max_size[1].height = height;
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :src-buffer_1_width =%d src-buffer_1_height=%d\n",__FILE__, __LINE__,width,height);

	width= BUFFER_2_WIDTH;
	height= BUFFER_2_HEIGHT;
	m_settings.get("src-buffer_2_width",width);
	m_settings.get("src-buffer_2_height",height);
	system_resource_limit.buf_max_size[2].width = width;
	system_resource_limit.buf_max_size[2].height = height;
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :src-buffer_2_width =%d src-buffer_2_height=%d\n",__FILE__, __LINE__,width,height);

#ifndef S2L35M
	width= BUFFER_3_WIDTH;
	height= BUFFER_3_HEIGHT;
	m_settings.get("src-buffer_3_width",width);
	m_settings.get("src-buffer_3_height",height);
	system_resource_limit.buf_max_size[3].width = width;
	system_resource_limit.buf_max_size[3].height = height;
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :src-buffer_3_width =%d src-buffer_3_height=%d\n",__FILE__, __LINE__,width,height);
#endif

	//Initialization of stream width and height
	u32 maxWidth = DEF_STREAM_WIDTH;
	u32 maxHeight= DEF_STREAM_HEIGHT;
	m_settings.get("stream_max_size_width",maxWidth);
	m_settings.get("stream_max_size_height",maxHeight);
	for( index = 0; index < STREAM_MAX_INDEX; index++ ) {
		system_resource_limit.stream_max_size[index].width = maxWidth;
		system_resource_limit.stream_max_size[index].height = maxHeight;
	}

	for (index = 0; index < STREAM_MAX_INDEX; index++) {
		system_resource_limit.stream_max_M[index] = STREAM_MAX_M;
		system_resource_limit.stream_max_N[index] = STREAM_MAX_N;
#if defined(S3L) || defined(S5L)
		system_resource_limit.stream_codec_enable[index] = IAV_CODEC_H265_H264_MJPEG;
#endif
	}

	system_resource_limit.lens_warp_enable = 1;
#ifdef S5L
	system_resource_limit.large_downscale_enable = 1; //enable large downscale mode, so the 4th buffer can be configured by 320*240
#elif defined(S3L)
	system_resource_limit.stream_max_M[0] = MAX_NUM_STREAMS; //Maximum no: of streams supported
	system_resource_limit.stream_max_M[1] = MAX_NUM_STREAMS;
	system_resource_limit.large_downscale = 1; //enable large downscale mode, so the 4th buffer can be configured by 320*240
#endif
	m_settings.get("stream_dummy_latency_flag",lstream_dummy_latency_flag);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :stream_dummy_latency_flag%d\n",__FILE__, __LINE__,lstream_dummy_latency_flag);
	
	if( !lstream_dummy_latency_flag)
	{
		system_resource_limit.enc_dummy_latency = ENCODER_DUMMY_LATENCY;
		system_resource_limit.stream_dummy_latency_flag = lstream_dummy_latency_flag;
		for (index=0; index<BUFFER_MAX_INDEX; index++) {
#ifdef S2L35M
		system_resource_limit.extra_dram_buf[index] = 0;
#else
		system_resource_limit.extra_dram_buf[index] = 2;
#endif
		}
	}
	else
	{	
		system_resource_limit.enc_dummy_latency = 0;
                system_resource_limit.stream_dummy_latency_flag = lstream_dummy_latency_flag;
		
		for (index=0; index<BUFFER_MAX_INDEX; index++) 
		{
			switch(index)
			{
				case 0: 
					m_settings.get("src-buffer_0_extra_buff",extra_buff);
					break;
				case 1:
					m_settings.get("src-buffer_1_extra_buff",extra_buff);
					break;
				case 2:
					m_settings.get("src-buffer_2_extra_buff",extra_buff);
					break;
				case 3:
					m_settings.get("src-buffer_3_extra_buff",extra_buff);
					break;
			}
			system_resource_limit.extra_dram_buf[index] = extra_buff;
		}

        }
	system_resource_limit.max_padding_width = PADDING_WIDTH;
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : PrepareSystemResourceLimit success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc       : Initializes the source buffer
@param      : void
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::PrepareSourceBuffer()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked PrepareSourceBuffer\n", __FILE__, __LINE__);

	memset(&source_buffer_setup, 0, sizeof(stream_hal_source_buffer_setup));

	// 1st buffer initialization
	u32 input_width  = BUFFER_RECT_WIDTH;
	u32 input_height = BUFFER_RECT_HEIGHT;
	m_settings.get("src-buffer_input_width",input_width);
	m_settings.get("src-buffer_input_height",input_height);
	u32 width= BUFFER_0_WIDTH;
	u32 height= BUFFER_0_HEIGHT;
	m_settings.get("src-buffer_0_width",width);
	m_settings.get("src-buffer_0_height",height);

	source_buffer_setup.type[0] = IAV_SRCBUF_TYPE_ENCODE;
	source_buffer_setup.size[0].width = width;
	source_buffer_setup.size[0].height = height;
	source_buffer_setup.input[0].width = input_width;
	source_buffer_setup.input[0].height = input_height;
	u32 rect_x = BUFFER_RECT_X;
	u32 rect_y = BUFFER_RECT_Y;
	m_settings.get("input_offset_x",rect_x);
        m_settings.get("input_offset_y",rect_y);
	source_buffer_setup.input[0].x = rect_x;
	source_buffer_setup.input[0].y = rect_y;

	// 2nd buffer initialization
	width= BUFFER_1_WIDTH;
	height= BUFFER_1_HEIGHT;
	m_settings.get("src-buffer_1_width",width);
	m_settings.get("src-buffer_1_height",height);

	source_buffer_setup.type[1] = IAV_SRCBUF_TYPE_ENCODE;
	source_buffer_setup.size[1].width = width;
	source_buffer_setup.size[1].height = height;
	source_buffer_setup.input[1].width = (source_buffer_setup.size[0].height * source_buffer_setup.size[1].width) / source_buffer_setup.size[1].height;
	source_buffer_setup.input[1].height = source_buffer_setup.size[0].height;
	source_buffer_setup.input[1].x = 0;
	source_buffer_setup.input[1].y = 0;

	if (source_buffer_setup.size[0].width > source_buffer_setup.input[1].width) {
		source_buffer_setup.input[1].x = (source_buffer_setup.size[0].width - source_buffer_setup.input[1].width)/2;
	}
	if (source_buffer_setup.size[0].height > source_buffer_setup.input[1].height) {
		source_buffer_setup.input[1].y = (source_buffer_setup.size[0].height - source_buffer_setup.input[1].height)/2;
	}

	// 3rd buffer initialization
	width= BUFFER_2_WIDTH;
	height= BUFFER_2_HEIGHT;
	m_settings.get("src-buffer_2_width",width);
	m_settings.get("src-buffer_2_height",height);

	source_buffer_setup.type[2] = IAV_SRCBUF_TYPE_ENCODE;
	source_buffer_setup.size[2].width = width;
	source_buffer_setup.size[2].height = height;
	source_buffer_setup.input[2].width = (source_buffer_setup.size[0].height * source_buffer_setup.size[2].width) / source_buffer_setup.size[2].height;
	source_buffer_setup.input[2].height = source_buffer_setup.size[0].height;
	source_buffer_setup.input[2].x = 0;
	source_buffer_setup.input[2].y = 0;

	if (source_buffer_setup.size[0].width > source_buffer_setup.input[2].width) {
		source_buffer_setup.input[2].x = (source_buffer_setup.size[0].width - source_buffer_setup.input[2].width)/2;
	}
	if (source_buffer_setup.size[0].height > source_buffer_setup.input[2].height) {
		source_buffer_setup.input[2].y = (source_buffer_setup.size[0].height - source_buffer_setup.input[2].height)/2;
	}

	// 4th buffer initialization
#ifdef S2L35M
	source_buffer_setup.type[3] = IAV_SRCBUF_TYPE_OFF;
#else
	width= BUFFER_3_WIDTH;
	height= BUFFER_3_HEIGHT;
	m_settings.get("src-buffer_3_width",width);
	m_settings.get("src-buffer_3_height",height);

	source_buffer_setup.type[3] = IAV_SRCBUF_TYPE_ENCODE;
	source_buffer_setup.size[3].width = width;
	source_buffer_setup.size[3].height = height;
	source_buffer_setup.input[3].width = (source_buffer_setup.size[0].height * source_buffer_setup.size[3].width) / source_buffer_setup.size[3].height;
	source_buffer_setup.input[3].height = source_buffer_setup.size[0].height;
	source_buffer_setup.input[3].x = 0;
	source_buffer_setup.input[3].y = 0;

	if (source_buffer_setup.size[0].width > source_buffer_setup.input[3].width) {
		source_buffer_setup.input[3].x = (source_buffer_setup.size[0].width - source_buffer_setup.input[3].width)/2;
	}
	if (source_buffer_setup.size[0].height > source_buffer_setup.input[3].height) {
		source_buffer_setup.input[3].y = (source_buffer_setup.size[0].height - source_buffer_setup.input[3].height)/2;
	}
#endif
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : PrepareSourceBuffer success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc       : Initializes the encoder
@param      : Index of the buffer
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::PrepareEncoderConfig(int encoderIndex)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked PrepareEncoderConfig\n", __FILE__, __LINE__);
	u32 buf_id,width,height,gop_structure,enc_M,enc_N,idr_interval,filter_enable,filter_alpha,filter_beta;
	// 1st encoded stream
	if (ENCODER_STRM_0 == encoderIndex) {
		encoder_param.type = IAV_STREAM_TYPE_H264;
		buf_id = IAV_SRCBUF_MN;
		m_settings.get("enc_0.buf_id",buf_id);
		width = ENCODER_0_WIDTH;
		m_settings.get("enc_0.enc_win.width",width);
		height = ENCODER_0_HEIGHT;
		m_settings.get("enc_0.enc_win.height",height);
		gop_structure = IAV_GOP_SIMPLE;
		m_settings.get("enc_0_gop_structure",gop_structure);
		enc_M = ENCODER_M;
		m_settings.get("enc_0_M",enc_M);
		enc_N = 30;
		m_settings.get("enc_0_N",enc_N);
		idr_interval = 1;
		m_settings.get("enc_0_idr_interval",idr_interval);
		filter_enable = 1;
		m_settings.get("enc_0_filter_enable",filter_enable);
		filter_alpha = -6;
		m_settings.get("enc_0_filter_alpha",filter_alpha);
		filter_beta = -6;
		m_settings.get("enc_0_filter_beta",filter_beta);


		encoder_param.buf_id = buf_id;	// main buffer
		encoder_param.enc_win.width = width;
		encoder_param.enc_win.height = height;
		encoder_param.enc_win.x = ENCODER_WINDOW_X;
		encoder_param.enc_win.y = ENCODER_WINDOW_Y;
		encoder_param.gop_structure = gop_structure;
		encoder_param.M = enc_M;
		encoder_param.N = enc_N;
		encoder_param.idr_interval = idr_interval;
		encoder_param.profile = STREAM_HAL_IMG_ML_PROFILE;	// main profile
		encoder_param.deblocking_filter_enable = filter_enable;
		encoder_param.deblocking_filter_alpha = filter_alpha;
		encoder_param.deblocking_filter_beta = filter_beta;
		encoder_param.dblk_custom_flag = 1;
		encoder_param.wp_mode = ENCODER_WP_MODE;
		encoder_param.mv_threshold = 0;
		encoder_param.long_start_code = 1;	// force start code to 00 00 00 01
		RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :buf_id=%d ,width_0=%d height_0=%d,gop_structure=%d enc_M =%d enc_N=%d \n" ,__FILE__, __LINE__,buf_id,width,height,gop_structure,enc_M,enc_N);
	}

	// 2nd encoded stream
	else if (ENCODER_STRM_1 == encoderIndex) {
		buf_id = IAV_SRCBUF_PB;
		m_settings.get("enc_1.buf_id",buf_id);
		width = ENCODER_1_WIDTH;
		m_settings.get("enc_1.enc_win.width",width);
		height = ENCODER_1_HEIGHT;
		m_settings.get("enc_1.enc_win.height",height);
		gop_structure = IAV_GOP_SIMPLE;
		m_settings.get("enc_1_gop_structure",gop_structure);
		enc_M = ENCODER_M;
		m_settings.get("enc_1_M",enc_M);
		enc_N = 40;
		m_settings.get("enc_1_N",enc_N);
		idr_interval = 1;
		m_settings.get("enc_1_idr_interval",idr_interval);
		filter_enable = 1;
		m_settings.get("enc_1_filter_enable",filter_enable);
		filter_alpha = -6;
		m_settings.get("enc_1_filter_alpha",filter_alpha);
		filter_beta = -6;
		m_settings.get("enc_1_filter_beta",filter_beta);

		encoder_param.type = IAV_STREAM_TYPE_H264;
		encoder_param.buf_id = buf_id;	// 3rd buffer
		encoder_param.enc_win.width = width;
		encoder_param.enc_win.height = height;
		encoder_param.enc_win.x = ENCODER_WINDOW_X;
		encoder_param.enc_win.y = ENCODER_WINDOW_Y;
		encoder_param.gop_structure = gop_structure;
		encoder_param.M = enc_M;
		encoder_param.N = enc_N;
		encoder_param.idr_interval = idr_interval;
		encoder_param.profile = STREAM_HAL_IMG_ML_PROFILE;	// main profile
		encoder_param.deblocking_filter_enable = filter_enable;
		encoder_param.deblocking_filter_alpha = filter_alpha;
		encoder_param.deblocking_filter_beta = filter_beta;
		encoder_param.dblk_custom_flag = 1;
		encoder_param.wp_mode = ENCODER_WP_MODE;
		encoder_param.mv_threshold = 0;
		encoder_param.long_start_code = 1;	// force start code to 00 00 00 01
		RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :buf_id=%d ,width_1=%d height_1=%d,gop_structure=%d enc_M =%d enc_N=%d \n" ,__FILE__,__LINE__,buf_id,width,height,gop_structure,enc_M,enc_N);

	}
	// 3rd encoded stream
	else if (ENCODER_STRM_2 == encoderIndex) {
		buf_id = IAV_SRCBUF_MN;
		m_settings.get("enc_2.buf_id",buf_id);
		width = ENCODER_0_WIDTH;
		m_settings.get("enc_2.enc_win.width",width);
		height = ENCODER_0_HEIGHT;
		m_settings.get("enc_2.enc_win.height",height);
		gop_structure = IAV_GOP_SIMPLE;
		m_settings.get("enc_2_gop_structure",gop_structure);
		enc_M = ENCODER_M;
		m_settings.get("enc_2_M",enc_M);
		enc_N = 40;
		m_settings.get("enc_2_N",enc_N);
		idr_interval = 1;
		m_settings.get("enc_2_idr_interval",idr_interval);
		filter_enable = 1;
		m_settings.get("enc_2_filter_enable",filter_enable);
		filter_alpha = -6;
		m_settings.get("enc_2_filter_alpha",filter_alpha);
		filter_beta = -6;
		m_settings.get("enc_2_filter_beta",filter_beta);

		encoder_param.type = IAV_STREAM_TYPE_H264;
		encoder_param.buf_id = buf_id;	// main buffer
		encoder_param.enc_win.width = width;
		encoder_param.enc_win.height = height;
		encoder_param.enc_win.x = ENCODER_WINDOW_X;
		encoder_param.enc_win.y = ENCODER_WINDOW_Y;
		encoder_param.gop_structure = gop_structure;
		encoder_param.M = enc_M;
		encoder_param.N = enc_N;
		encoder_param.idr_interval = idr_interval;
		encoder_param.profile = STREAM_HAL_IMG_ML_PROFILE;	// main profile
		encoder_param.deblocking_filter_enable = filter_enable;
		encoder_param.deblocking_filter_alpha = filter_alpha;
		encoder_param.deblocking_filter_beta = filter_beta;
		encoder_param.dblk_custom_flag = 1;
		encoder_param.wp_mode = ENCODER_WP_MODE;
		encoder_param.mv_threshold = 0;
		encoder_param.long_start_code = 1;	// force start code to 00 00 00 01
		RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :buf_id=%d ,width_2=%d height_2=%d,gop_structure=%d enc_M =%d enc_N=%d \n" ,__FILE__,__LINE__,buf_id,width,height,gop_structure,enc_M,enc_N);

	}
#if 0

	else if (ENCODER_STRM_2 == encoderIndex) {

		encoder_param.type = IAV_STREAM_TYPE_MJPEG;
		encoder_param.buf_id = IAV_SRCBUF_PC;	// 2nd buffer
		encoder_param.enc_win.width = ENCODER_2_WIDTH;
		encoder_param.enc_win.height = ENCODER_2_HEIGHT;
		encoder_param.enc_win.x = ENCODER_WINDOW_X;
		encoder_param.enc_win.y = ENCODER_WINDOW_Y;
		encoder_param.QLevel = ENCODER_Q_LEVEL;

	}
#endif
	// 4th encoded stream
	else if (ENCODER_STRM_3 == encoderIndex) {
		buf_id = IAV_SRCBUF_PB;
		m_settings.get("enc_3.buf_id",buf_id);
		width = ENCODER_1_WIDTH;
		m_settings.get("enc_3.enc_win.width",width);
		height = ENCODER_1_HEIGHT;
		m_settings.get("enc_3.enc_win.height",height);
		gop_structure = IAV_GOP_SIMPLE;
		m_settings.get("enc_3_gop_structure",gop_structure);
		enc_M = ENCODER_M;
		m_settings.get("enc_3_M",enc_M);
		enc_N = 40;
		m_settings.get("enc_3_N",enc_N);
		idr_interval = 1;
		m_settings.get("enc_3_idr_interval",idr_interval);
		filter_enable = 1;
		m_settings.get("enc_3_filter_enable",filter_enable);
		filter_alpha = -6;
		m_settings.get("enc_3_filter_alpha",filter_alpha);
		filter_beta = -6;
		m_settings.get("enc_3_filter_beta",filter_beta);
		encoder_param.type = IAV_STREAM_TYPE_H264;
		encoder_param.buf_id = buf_id;	// 3rd buffer
		encoder_param.enc_win.width = width;
		encoder_param.enc_win.height = height;
		encoder_param.enc_win.x = ENCODER_WINDOW_X;
		encoder_param.enc_win.y = ENCODER_WINDOW_Y;
		encoder_param.gop_structure = gop_structure;
		encoder_param.M = enc_M;	// Only A and B stream can support B frame, C and D can't. Set to 1 when needn't B frame
		encoder_param.N = enc_N;
		encoder_param.idr_interval = idr_interval;
		encoder_param.profile = STREAM_HAL_IMG_ML_PROFILE;	// main profile
		encoder_param.deblocking_filter_enable = filter_enable;
		encoder_param.deblocking_filter_alpha = filter_alpha;
		encoder_param.deblocking_filter_beta = filter_beta;
		encoder_param.dblk_custom_flag = 1;
		encoder_param.wp_mode = ENCODER_WP_MODE;
		encoder_param.mv_threshold = 0;
		encoder_param.long_start_code = 1;	// force start code to 00 00 00 01
		RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) :buf_id=%d ,width_3=%d height_3=%d,gop_structure=%d enc_M =%d enc_N=%d \n" ,__FILE__,__LINE__,buf_id,width,height,gop_structure,enc_M,enc_N);

	}
	else {
		return XSTREAMER_FAILURE;
	}

        //Disable wp_mode for H265 encoder on S3L and S2L35 Platforms
#if defined(S2L35M) || defined(S3L)
        if(encoder_param.type == IAV_STREAM_TYPE_H265 ) {
            RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM", "%s(%d): wp_mode is disabled for H265 encoder\n", __FUNCTION__, __LINE__);
            encoder_param.wp_mode = 0;
        }
#endif

	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","\n================================================\n");
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM", "%s(%d): PrepareEncoder stream config success for stream_id : %d\n", __FUNCTION__, __LINE__, encoderIndex);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d): gop_structure=%d\n", __FUNCTION__, __LINE__, encoder_param.gop_structure);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d): gop_M=%d\n", __FUNCTION__, __LINE__, encoder_param.M);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d): gop_N=%d\n", __FUNCTION__, __LINE__, encoder_param.N);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d): deblocking_filter_enable=%d\n", __FUNCTION__, __LINE__, encoder_param.deblocking_filter_enable);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d): deblocking_filter_alpha=%d\n", __FUNCTION__, __LINE__, encoder_param.deblocking_filter_alpha);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d): deblocking_filter_beta=%d\n", __FUNCTION__, __LINE__, encoder_param.deblocking_filter_beta);
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","\n================================================\n");

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : PrepareEncoderConfig success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc       : Initializes the bitrate configuration
@param      : Stream Index
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::PrepareBitrateConfig(int streamIndex)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked PrepareBitrateConfig for stream index %d\n", __FILE__, __LINE__, streamIndex);
	u32 average_bitrate;
	u32  vbr_setting;
	u32  lqp_min_on_I,lqp_min_on_P,lqp_min_on_B,lqp_min_on_C,lqp_min_on_D,lqp_min_on_Q;
	u32  lqp_max_on_I,lqp_max_on_P,lqp_max_on_B,lqp_max_on_C,lqp_max_on_D,lqp_max_on_Q;
	// 1st stream
	if (ENCODER_STRM_0 == streamIndex) {
		vbr_setting = 4;//IAV_BRC_SCBR;
		m_settings.get("stream_0_vbr_setting",vbr_setting);
		average_bitrate = STREAM_AVG_BITRATE * 3;
		m_settings.get("stream_0_average_bitrate",average_bitrate);

		switch(vbr_setting)
		{
			case 1:
				bitrate_config.vbr_setting = IAV_BRC_CBR;
				break;
			case 2:
				bitrate_config.vbr_setting = IAV_BRC_PCBR;
				break;
			case 3:
				bitrate_config.vbr_setting = IAV_BRC_VBR;
				break;
			case 4:
				bitrate_config.vbr_setting = IAV_BRC_SCBR;
				break;
#if !defined(S2L) && !defined(S2L35M)
			case 5:
				bitrate_config.vbr_setting = IAV_BRC_SVBR;
				break;
#endif
		}
		bitrate_config.average_bitrate = average_bitrate;//3000000, Me->encoded.h264[index].bitrate*Me->vendor_data.vin_fps/Me->encoded.h264[index].target_fps;
		

		lqp_min_on_I = BITRATE_CNFG_QP_MIN;
		m_settings.get("stream_0_qp_min_on_I",lqp_min_on_I);
		lqp_max_on_I = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_0_qp_max_on_I",lqp_max_on_I);
		bitrate_config.qp_min_on_I = lqp_min_on_I;
		bitrate_config.qp_max_on_I = lqp_max_on_I;
		
		lqp_min_on_P = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_0_qp_min_on_P",lqp_min_on_P);
                lqp_max_on_P = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_0_qp_max_on_P",lqp_max_on_P);
                bitrate_config.qp_min_on_I = lqp_min_on_P;
                bitrate_config.qp_max_on_I = lqp_max_on_P;
		
		lqp_min_on_B = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_0_qp_min_on_B",lqp_min_on_B);
                lqp_max_on_B = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_0_qp_max_on_B",lqp_max_on_B);
                bitrate_config.qp_min_on_B = lqp_min_on_B;
                bitrate_config.qp_max_on_B = lqp_max_on_B;

		lqp_min_on_C = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_0_qp_min_on_C",lqp_min_on_C);
                lqp_max_on_C = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_0_qp_max_on_C",lqp_max_on_C);
                bitrate_config.qp_min_on_C = lqp_min_on_C;
                bitrate_config.qp_max_on_C = lqp_max_on_C;

		lqp_min_on_D = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_0_qp_min_on_D",lqp_min_on_D);
                lqp_max_on_D = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_0_qp_max_on_D",lqp_max_on_D);
                bitrate_config.qp_min_on_D = lqp_min_on_D;
                bitrate_config.qp_max_on_D = lqp_max_on_D;


		lqp_min_on_Q = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_0_qp_min_on_Q",lqp_min_on_Q);
                lqp_max_on_Q = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_0_qp_max_on_Q",lqp_max_on_Q);
                bitrate_config.qp_min_on_Q = lqp_min_on_Q;
                bitrate_config.qp_max_on_Q = lqp_max_on_Q;

	}

	// 2nd stream
	else if (ENCODER_STRM_1 == streamIndex) {
		vbr_setting = 4;//IAV_BRC_SCBR;
		m_settings.get("stream_1_vbr_setting",vbr_setting);
		average_bitrate = 1152000;
		m_settings.get("stream_1_average_bitrate",average_bitrate);
		switch(vbr_setting)
		{
			case 1:
				bitrate_config.vbr_setting = IAV_BRC_CBR;
				break;
			case 2:
				bitrate_config.vbr_setting = IAV_BRC_PCBR;
				break;
			case 3:
				bitrate_config.vbr_setting = IAV_BRC_VBR;
				break;
			case 4:
				bitrate_config.vbr_setting = IAV_BRC_SCBR;
				break;
#if !defined(S2L) && !defined(S2L35M)
			case 5:
				bitrate_config.vbr_setting = IAV_BRC_SVBR;
			break;
#endif
		}

		bitrate_config.average_bitrate = average_bitrate; // Me->encoded.h264[index].bitrate*Me->vendor_data.vin_fps/Me->encoded.h264[index].target_fps;
		lqp_min_on_I = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_1_qp_min_on_I",lqp_min_on_I);
                lqp_max_on_I = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_1_qp_max_on_I",lqp_max_on_I);
                bitrate_config.qp_min_on_I = lqp_min_on_I;
                bitrate_config.qp_max_on_I = lqp_max_on_I;
                
                lqp_min_on_P = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_1_qp_min_on_P",lqp_min_on_P);
                lqp_max_on_P = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_1_qp_max_on_P",lqp_max_on_P);
                bitrate_config.qp_min_on_I = lqp_min_on_P;
                bitrate_config.qp_max_on_I = lqp_max_on_P;

                lqp_min_on_B = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_1_qp_min_on_B",lqp_min_on_B);
                lqp_max_on_B = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_1_qp_max_on_B",lqp_max_on_B);
                bitrate_config.qp_min_on_B = lqp_min_on_B;
                bitrate_config.qp_max_on_B = lqp_max_on_B;
                
                lqp_min_on_C = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_1_qp_min_on_C",lqp_min_on_C);
                lqp_max_on_C = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_1_qp_max_on_C",lqp_max_on_C);
                bitrate_config.qp_min_on_C = lqp_min_on_C;
                bitrate_config.qp_max_on_C = lqp_max_on_C;
                
                lqp_min_on_D = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_1_qp_min_on_D",lqp_min_on_D);
                lqp_max_on_D = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_1_qp_max_on_D",lqp_max_on_D);
                bitrate_config.qp_min_on_D = lqp_min_on_D;
                bitrate_config.qp_max_on_D = lqp_max_on_D;

                
                lqp_min_on_Q = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_1_qp_min_on_Q",lqp_min_on_Q);
                lqp_max_on_Q = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_1_qp_max_on_Q",lqp_max_on_Q);
                bitrate_config.qp_min_on_Q = lqp_min_on_Q;
                bitrate_config.qp_max_on_Q = lqp_max_on_Q;
	}
	// 3rd stream
	else if (ENCODER_STRM_2 == streamIndex) {
		vbr_setting = 4;
		m_settings.get("stream_2_vbr_setting",vbr_setting);
		average_bitrate = STREAM_AVG_BITRATE * 3;
		m_settings.get("stream_2_average_bitrate",average_bitrate);
		switch(vbr_setting)
		{
			case 1:
				bitrate_config.vbr_setting = IAV_BRC_CBR;
				break;
			case 2:
				bitrate_config.vbr_setting = IAV_BRC_PCBR;
				break;
			case 3:
				bitrate_config.vbr_setting = IAV_BRC_VBR;
				break;
			case 4:
				bitrate_config.vbr_setting = IAV_BRC_SCBR;
				break;
#if !defined(S2L) && !defined(S2L35M)
			case 5:
				bitrate_config.vbr_setting = IAV_BRC_SVBR;
				break;
#endif
		}
		bitrate_config.average_bitrate = average_bitrate;//3000000, Me->encoded.h264[index].bitrate*Me->vendor_data.vin_fps/Me->encoded.h264[index].target_fps;
		lqp_min_on_I = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_2_qp_min_on_I",lqp_min_on_I);
                lqp_max_on_I = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_2_qp_max_on_I",lqp_max_on_I);
                bitrate_config.qp_min_on_I = lqp_min_on_I;
                bitrate_config.qp_max_on_I = lqp_max_on_I;
                
                lqp_min_on_P = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_2_qp_min_on_P",lqp_min_on_P);
                lqp_max_on_P = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_2_qp_max_on_P",lqp_max_on_P);
                bitrate_config.qp_min_on_I = lqp_min_on_P;
                bitrate_config.qp_max_on_I = lqp_max_on_P;

                lqp_min_on_B = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_2_qp_min_on_B",lqp_min_on_B);
                lqp_max_on_B = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_2_qp_max_on_B",lqp_max_on_B);
                bitrate_config.qp_min_on_B = lqp_min_on_B;
                bitrate_config.qp_max_on_B = lqp_max_on_B;
                
                lqp_min_on_C = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_2_qp_min_on_C",lqp_min_on_C);
                lqp_max_on_C = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_2_qp_max_on_C",lqp_max_on_C);
                bitrate_config.qp_min_on_C = lqp_min_on_C;
                bitrate_config.qp_max_on_C = lqp_max_on_C;
                
                lqp_min_on_D = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_2_qp_min_on_D",lqp_min_on_D);
                lqp_max_on_D = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_2_qp_max_on_D",lqp_max_on_D);
                bitrate_config.qp_min_on_D = lqp_min_on_D;
                bitrate_config.qp_max_on_D = lqp_max_on_D;

                
                lqp_min_on_Q = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_2_qp_min_on_Q",lqp_min_on_Q);
                lqp_max_on_Q = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_2_qp_max_on_Q",lqp_max_on_Q);
                bitrate_config.qp_min_on_Q = lqp_min_on_Q;
                bitrate_config.qp_max_on_Q = lqp_max_on_Q;
	}
	// 4th stream
	else if (ENCODER_STRM_3 == streamIndex) {
		vbr_setting = 4;
		m_settings.get("stream_3_vbr_setting",vbr_setting);
		average_bitrate = 900000;
		m_settings.get("stream_3_average_bitrate",average_bitrate);
		switch(vbr_setting)
		{
			case 1:
				bitrate_config.vbr_setting = IAV_BRC_CBR;
				break;
			case 2:
				bitrate_config.vbr_setting = IAV_BRC_PCBR;
				break;
			case 3:
				bitrate_config.vbr_setting = IAV_BRC_VBR;
				break;
			case 4:
				bitrate_config.vbr_setting = IAV_BRC_SCBR;
				break;
#if !defined(S2L) && !defined(S2L35M)
			case 5:
				bitrate_config.vbr_setting = IAV_BRC_SVBR;
				break;
#endif
		}
		bitrate_config.average_bitrate = average_bitrate; // Me->encoded.h264[index].bitrate*Me->vendor_data.vin_fps/Me->encoded.h264[index].target_fps;
		lqp_min_on_I = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_3_qp_min_on_I",lqp_min_on_I);
                lqp_max_on_I = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_3_qp_max_on_I",lqp_max_on_I);
                bitrate_config.qp_min_on_I = lqp_min_on_I;
                bitrate_config.qp_max_on_I = lqp_max_on_I;
                
                lqp_min_on_P = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_3_qp_min_on_P",lqp_min_on_P);
                lqp_max_on_P = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_3_qp_max_on_P",lqp_max_on_P);
                bitrate_config.qp_min_on_I = lqp_min_on_P;
                bitrate_config.qp_max_on_I = lqp_max_on_P;

                lqp_min_on_B = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_3_qp_min_on_B",lqp_min_on_B);
                lqp_max_on_B = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_3_qp_max_on_B",lqp_max_on_B);
                bitrate_config.qp_min_on_B = lqp_min_on_B;
                bitrate_config.qp_max_on_B = lqp_max_on_B;
                
                lqp_min_on_C = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_3_qp_min_on_C",lqp_min_on_C);
                lqp_max_on_C = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_3_qp_max_on_C",lqp_max_on_C);
                bitrate_config.qp_min_on_C = lqp_min_on_C;
                bitrate_config.qp_max_on_C = lqp_max_on_C;
                
                lqp_min_on_D = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_3_qp_min_on_D",lqp_min_on_D);
                lqp_max_on_D = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_3_qp_max_on_D",lqp_max_on_D);
                bitrate_config.qp_min_on_D = lqp_min_on_D;
                bitrate_config.qp_max_on_D = lqp_max_on_D;

                
                lqp_min_on_Q = BITRATE_CNFG_QP_MIN;
                m_settings.get("stream_3_qp_min_on_Q",lqp_min_on_Q);
                lqp_max_on_Q = BITRATE_CNFG_QP_MAX;
                m_settings.get("stream_3_qp_max_on_Q",lqp_max_on_Q);
                bitrate_config.qp_min_on_Q = lqp_min_on_Q;
                bitrate_config.qp_max_on_Q = lqp_max_on_Q;
	}

	bitrate_config.skip_flag = 0;
	bitrate_config.adapt_qp = 0;
	bitrate_config.i_qp_reduce = 6;

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : PrepareBitrateConfig success for stream index %d\n", __FILE__, __LINE__, streamIndex);
	return XSTREAMER_SUCCESS;
}

/*
@desc       : Initializes the parameters required for DSP init
@param      : void
@ret        : XSTREAMER_SUCCESS on Success
            : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::PrepareDSP()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked PrepareDSP\n", __FILE__, __LINE__);

	//Initilazing the VIN
	if (XSTREAMER_SUCCESS != PrepareVIN()) {
		return XSTREAMER_FAILURE;
	}

	//Initialize system resource limit
	if (XSTREAMER_SUCCESS != PrepareSystemResourceLimit(vin_param.hdr_mode)) {
		return XSTREAMER_FAILURE;
	}

	//Initialize source buffer config
	if (XSTREAMER_SUCCESS != PrepareSourceBuffer()) {
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : prepare_DSP done\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: Prepare the encoder with default configuration
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::InitializeEncoderConfig()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked InitializeEncoderConfig()\n", __FILE__, __LINE__);

	// Initialize encoder config
	for (int index = 0; index < m_maxStreams; index++) {

		// Reset
		memset(&encoder_param, 0, sizeof(stream_hal_encoder_param));

		// Read Encoder Configuration
		if (XSTREAMER_SUCCESS != GetEncoderConfig(index, &encoder_param)) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read encoder configuration\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}

		// Initialize the encoder config parameters
		if (XSTREAMER_SUCCESS != PrepareEncoderConfig(index)) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize the encoder config parameters\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}

		// Set the encoder configuration
		if (XSTREAMER_SUCCESS != SetEncoderConfig(index, &encoder_param)) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set encoder configuration\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : InitializeEncoderConfig() success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: Prepares the bitrate configuration of the stream
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::InitializeBitrateConfig()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked InitializeBitrateConfig\n", __FILE__, __LINE__);

	// Initialize bitrate config
	for (int sindex = 0; sindex < m_maxStreams; sindex++) {

		memset(&bitrate_config, 0, sizeof(stream_hal_bitrate_config));

		// Get bitrate by index
		if (XSTREAMER_SUCCESS != GetStreamBitRateConfig(sindex, &bitrate_config)) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to get bitrate configuration\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}

		// Preapares the bitrate configuration
		if (XSTREAMER_SUCCESS != PrepareBitrateConfig(sindex)) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to prepare bitrate configuration\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}

		// set bit rate by index
		if (XSTREAMER_SUCCESS != SetStreamBitRateConfig(sindex, &bitrate_config)) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set bitrate configuration\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : InitializeBitrateConfig success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc           : Prepares the dummy latency for the stream
@param          : void
@ret            : XSTREAMER_SUCCESS on Success
                : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::InitializeDummyStreamLatency()
{
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked InitializeBitrateConfig\n", __FILE__, __LINE__);
	u32 stream_dummy_latency = 0;
	for (int findex = 0; findex< m_maxStreams; findex++) {
                
                switch(findex)
                {
                        case 0:
                                m_settings.get("stream_0_dummy_latency",stream_dummy_latency);
                                break;
                        case 1:
                                m_settings.get("stream_1_dummy_latency",stream_dummy_latency);
                                break;
                        case 2:
                                m_settings.get("stream_2_dummy_latency",stream_dummy_latency);
                                break;
                        case 3:
                                m_settings.get("stream_3_dummy_latency",stream_dummy_latency);
                                break;
                        default:
                                break;


                }
		SetStreamDummyLatency(findex,stream_dummy_latency);
        }

        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamDummyLatency success\n", __FILE__, __LINE__);
        return XSTREAMER_SUCCESS;
}



/*
@desc		: Initializes the encoder/ dsp init
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::InitializeDSP()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked InitializeDSP\n", __FILE__, __LINE__);

	//IOCTL will be called to initialize the VIN device and source buffer
	if (XSTREAMER_SUCCESS != stream_hal_dsp_init( &vin_param, &system_resource_limit, &source_buffer_setup )) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : DSP initialization failed\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : InitializeDSP success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: Initializes the VIN, encoder and source buffer.
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::Init(const char* configuration)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked XStreamerProducer Init()\n", __FILE__, __LINE__);
	m_maxStreams = STREAM_MAX_INDEX;

	t2_init("streamServer");
	
	if(configuration != NULL)
	{
		RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked XStreamerProducer Init(%s)\n", __FILE__, __LINE__,configuration);
		
		if(!m_settings.loadFromFile(std::string(configuration)))
		{
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Error loading the configuration file loading the default configuration\n", __FILE__, __LINE__);
			
			if(!m_settings.loadFromFile(std::string((char*)DEFAULT_CONFIG)))
			{
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Error loading the default configuration file\n", __FILE__, __LINE__);
			}	
		}
		m_settings.print();
	}
	m_settings.get("max_streams",m_maxStreams);
	
	if(m_maxStreams > STREAM_MAX_INDEX)
	{
		m_maxStreams = STREAM_MAX_INDEX;	
	}

	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Starts configuring %d streams\n", __FILE__, __LINE__,m_maxStreams);
	//1. Preparation
	if( XSTREAMER_SUCCESS != PrepareDSP()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : DSP preparation failed\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//2. Initialize Encoder
	if( XSTREAMER_SUCCESS != InitializeDSP()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Encoder initialization failed\n", __FILE__, __LINE__);
		t2_event_d("XS_ERR_DSPPreFail", 1);
		return XSTREAMER_FAILURE;
	}

	//3. Initialize Encoder Configuration
	if( XSTREAMER_SUCCESS != InitializeEncoderConfig()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize encoder configuration\n", __FILE__, __LINE__);
		t2_event_d("XS_ERR_EncodeInit", 1);
		return XSTREAMER_FAILURE;
	}

	//4. Initialize stream bitrate configuration
	if( XSTREAMER_SUCCESS != InitializeBitrateConfig()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to initialize bitrate configuration\n", __FILE__, __LINE__);
		t2_event_d("XS_ERR_InitConfBitrate", 1);
		return XSTREAMER_FAILURE;
	}
#ifdef S5L
	//5. Enable stream sync

	if( XSTREAMER_SUCCESS != InitializeDummyStreamLatency()) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set the dummy stream latency\n", __FILE__, __LINE__);
                return XSTREAMER_FAILURE;
        }
#endif	
	//6. Set default frame rate for each stream
	for (int findex = 0; findex< m_maxStreams; findex++) {
		u32 fps = DEFAULT_FRAME_RATE;
		switch(findex)
		{
			case 0:
				fps = 15;
				m_settings.get("stream_0_frame_rate",fps);
				break;
			case 1: 
				m_settings.get("stream_1_frame_rate",fps);
				break;
			case 2:
				m_settings.get("stream_2_frame_rate",fps);
                                break;
			case 3:
				m_settings.get("stream_3_frame_rate",fps);
				break;
			default: 	
				break;
			    
	
		}
		//Set the stream FPS
		if(XSTREAMER_SUCCESS != SetStreamFPS(findex, fps)) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set stream FPS\n", __FILE__, __LINE__);
			t2_event_d("XS_ERR_SetStrmFPS", 1);
			return XSTREAMER_FAILURE;
		}
	}
#ifdef S5L

	int aspectRatio = ASPECT_RATIO_16_9;
	m_settings.get("aspectRatio",aspectRatio);
        RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Aspect ratio is %s\n", __FILE__, __LINE__,(aspectRatio == 1)? "4:3" : "16:9");

	if(ASPECT_RATIO_4_3 == aspectRatio )
	{
		stream_hal_ldc_param ldc_param;
		memset(&ldc_param, 0, sizeof(stream_hal_ldc_param));
		int warp_mode = 5;
		m_settings.get("warp_mode",warp_mode);
		ldc_param.warp_mode = warp_mode;
		int max_fov = 180;
		m_settings.get("max_fov",max_fov);
		ldc_param.max_fov = max_fov;
		int max_radius = 1440;
		m_settings.get("max_radius",max_radius);
		ldc_param.max_radius = max_radius;
		int ver_panor_range = 117;
		m_settings.get("ver_panor_range",ver_panor_range);
		ldc_param.ver_panor_range = ver_panor_range;
	
		if(XSTREAMER_SUCCESS != stream_hal_set_ldc_param(&ldc_param))
		{
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Lens distortion control failed\n", __FILE__, __LINE__);	
		}	
	}
		
#endif

#ifdef S3L
	stream_hal_ldc_param ldc_param;
	memset(&ldc_param, 0, sizeof(stream_hal_ldc_param));
	int warp_mode = 1;
	m_settings.get("warp_mode",warp_mode);
	ldc_param.warp_mode = warp_mode;
	int max_fov = 124;
	m_settings.get("max_fov",max_fov);
	ldc_param.max_fov = max_fov;
	int max_radius = 1344;
	m_settings.get("max_radius",max_radius);
	ldc_param.max_radius = max_radius;
	int hor_panor_range = 0;
	m_settings.get("hor_panor_range",hor_panor_range);
	ldc_param.hor_panor_range = hor_panor_range;
        int ver_panor_range = 0;
        m_settings.get("ver_panor_range",ver_panor_range);
        ldc_param.ver_panor_range = ver_panor_range;


	if(XSTREAMER_SUCCESS != stream_hal_set_ldc_param(&ldc_param))
	{
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Lens distortion control failed\n", __FILE__, __LINE__);	
	}
	else
	{
		RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : LDC initialization success\n", __FILE__, __LINE__);
	}
#endif
#ifdef S2L35M
	stream_hal_ldc_param ldc_param;
	memset(&ldc_param, 0, sizeof(stream_hal_ldc_param));
	int warp_mode = 1;
	m_settings.get("warp_mode",warp_mode);
	ldc_param.warp_mode = warp_mode;
	int max_fov = 95;
	m_settings.get("max_fov",max_fov);
	ldc_param.max_fov = max_fov;
	int max_radius = 960;
	m_settings.get("max_radius",max_radius);
	ldc_param.max_radius = max_radius;
	int hor_panor_range = 90;
	m_settings.get("hor_panor_range",hor_panor_range);
	ldc_param.hor_panor_range = hor_panor_range;

	if(XSTREAMER_SUCCESS != stream_hal_set_ldc_param(&ldc_param))
	{
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Lens distortion control failed\n", __FILE__, __LINE__);	
	}	
#endif

	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : XStreamerProducer initialization success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: Releases the encoder.
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::Close()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Producer Close called\n", __FILE__, __LINE__);

	//Release the encoder
	if (XSTREAMER_SUCCESS != stream_hal_dsp_close()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to release encoder\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Released encode and Prodicer close success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: Starts encoding process.
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::StartEncode()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked StartEncode \n", __FILE__, __LINE__);

	if( m_maxStreams < STREAM_HAL_STREAM_NUM_MAX)
	{
		for (int findex = 0; findex< m_maxStreams; findex++)
                {
                        u32 streamId = 1 << findex;

                        if(XSTREAMER_SUCCESS != stream_hal_start_stream_encode(streamId))
                        {
                                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to start encoding for streamid %d\n", __FILE__, __LINE__,streamId);
                                t2_event_d("XS_ERR_StartEncStmID", 1);
                        }
                        else
                        {
                                RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : StartEncode for streamid(0x%x) success\n", __FILE__, __LINE__,streamId);
                        }
                }
		
	}
	else
	{
		//IOCTL called for starting the encoder
		if (XSTREAMER_SUCCESS != stream_hal_start_encode()) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to start encoding in one go trying individual stream\n", __FILE__, __LINE__);
#ifdef S5L //S5L - 2
			for (int findex = 0; findex< STREAM_HAL_STREAM_NUM_MAX; findex++)
			{
				u32 streamId = 1 << findex;

				if(XSTREAMER_SUCCESS != stream_hal_start_stream_encode(streamId))
				{
					RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to start encoding for streamid %d\n", __FILE__, __LINE__,streamId);
					t2_event_d("XS_ERR_StartEncStmID", 1);
				}
				else
				{
					RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : StartEncode for streamid(0x%x) success\n", __FILE__, __LINE__,streamId);
				}
			}
			return XSTREAMER_SUCCESS;
#else //S5L - 2
			return XSTREAMER_FAILURE;
#endif //S5L - 2
		}
	}
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : StartEncode success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: Stops encoding process.
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::StopEncode()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked StopEncode\n", __FILE__, __LINE__);

	//IOCTL called for stopping the encoder
	if (XSTREAMER_SUCCESS != stream_hal_stop_encode()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to stop encoder\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : StopEncode success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to initialize the stream
@param		: Stream Id
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::StreamInit(int stream_id)
{
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to close the stream
@param		: void
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::StreamClose()
{
	return XSTREAMER_SUCCESS;
}

/*
@desc	: API to get HW timer
@param	: *hw_time - HW timer in millisecond
@ret	: XSTREAMER_SUCCESS on Success
	: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::GetHWTime(u64 *hw_time)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetHWTime\n", __FILE__, __LINE__);

	if (NULL == hw_time) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : GetHWTime failed\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	*hw_time = stream_hal_get_msec();

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetHWTime success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to initialize the resource before read YUV/ME video frames
@param		: void
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::RAWInit(u16 buffer_id)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : RAW_Init called\n", __FILE__, __LINE__);

	if (stream_hal_get_camera_handler() < 0) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Error while retrieving the camera handler, RAW initialization failed\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	/* Note: as application defines _DIRECT_FRAME_READ_, the XStreamerProducer::RAWInit() is no longer called.
	However, since stream_hal_raw_init() includes bypass_gdmacopy parameter, passing default value of false
	*/
	//IOCTL called for initilaizing the resource to read raw frame
	if (XSTREAMER_SUCCESS != stream_hal_raw_init(buffer_id, false)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : RAW initialization failed\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : RAW initialization success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read raw video frames
@param		: Flag used to identify source buffer
		: Flag used to identify data type, 0: YUV data, 1: ME data
@param(out)	: structure to save the raw video frame information
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::ReadRAWFrame(u16 buffer_id, u16 data_type, stream_hal_raw_info* p_rawdata_frame_info)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked ReadRawFrame for buffer %d\n", __FILE__, __LINE__, buffer_id);

	if (NULL == p_rawdata_frame_info) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) :Input structure for raw_frame_info is NULL\n",__FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	/* Note: as application defines _DIRECT_FRAME_READ_, the XStreamerProducer::ReadRAWFrame() is no longer called.
	However, since stream_hal_read_raw_frame() includes bypass_gdmacopy parameter, passing default value of false
	*/
	//IOCTL called for reading the raw frames
	if (XSTREAMER_SUCCESS != stream_hal_read_raw_frame(buffer_id, data_type, p_rawdata_frame_info, false)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Couldn't read raw frame\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ReadRawFrame success for buffer %d\n", __FILE__, __LINE__, buffer_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to close the interface used to read YUV/ME video frames
@param		: void
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::RAWClose()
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

/*
@desc		: API to read the frames of encoded stream
@param		: Flag to identify the stream to read
		: Structure to hold frame information
@ret		: 0: XSTREAMER_SUCCESS
		:-1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::ReadFrame(u16 stream_id, stream_hal_frame_info* p_frame_info)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked ReadFrame for stream id %d\n", __FILE__, __LINE__, stream_id);

	int retStatus = 0;

	if (NULL == p_frame_info) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Input structure for frame_info is NULL.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	p_frame_info->stream_id = stream_id;//Assigning the streamid of stream whose frames need to be read

	//IOCTL called for reading the encoded frames
	retStatus = stream_hal_read_frame(p_frame_info);

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ReadFrame success for stream %d\n", __FILE__, __LINE__, stream_id);
	return retStatus;
}

/*
@desc		: API to API to force keyframe of the specific video stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::ForceKeyFrame(u16 stream_id)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked ForceKeyFrame for stream %d\n", __FILE__, __LINE__, stream_id);

	if(XSTREAMER_SUCCESS != stream_hal_force_key_frame(stream_id)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to force keyframe for the video stream\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : ForceKeyFrame success for stream %d\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the source buffer resolution of specified buffer id
@param		: Flag used to identify buffer, valid range is 0~3
		: Flag to read the width
		: Flag to read the height
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetSourceBufferResolution( u16 buffer_id, u32 &width, u32 &height )
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetSourceBufferResolution for buffer %d\n", __FILE__, __LINE__, buffer_id);

	stream_hal_source_buffer_setup source_buffer_setup;

	//buffer ID cannot be above 3
	if ( buffer_id > BUFFER_END_INDEX || buffer_id < BUFFER_START_INDEX ) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid buffer id %d\n", __FILE__, __LINE__, buffer_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL for reading the source buffer confiuration
	if(XSTREAMER_SUCCESS != stream_hal_get_source_buffer( &source_buffer_setup)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to get the source buffer configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//Resolution( height and width) is read from the configuration
	width = source_buffer_setup.size[buffer_id].width;
	height = source_buffer_setup.size[buffer_id].height;

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetSourceBufferResolution success for buffer %d\n", __FILE__, __LINE__, buffer_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the bitrate of the specific video stream profile
@param		: stream_id used to identify video stream profile, valid range is 0~3
		: bitrate to be set to the video stream profile
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetStreamBitRate(u16 stream_id, u32 &bitrate)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetStreamBitRate for stream id %d\n", __FILE__, __LINE__, stream_id);

	stream_hal_bitrate_config bitrate_config;

	//stream ID cannot be above 3
	if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d \n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL called for reading the bitrate config from which bitrate of stream is read
	if(XSTREAMER_SUCCESS != stream_hal_get_bitrate_config( stream_id, &bitrate_config)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read the bitrate configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	bitrate = bitrate_config.average_bitrate;//bitrate read

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamBitRate success for stream id %d\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc           : API to adjust the dummy stream latency  of the specific video stream profile
@param          : Flag used to identify video stream profile, valid range is 0~3
                : Dummy stream latency to be set to the video stream profile
@ret            : XSTREAMER_SUCCESS on Success
                : XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::SetStreamDummyLatency(u16 stream_id, u32 dummy_stream_latency)
{  

#ifdef S5L     
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetStreamDummyLatency for stream id %d\n", __FILE__, __LINE__, stream_id);
        
        //stream ID cannot be above 3
        if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, stream_id);
                return XSTREAMER_FAILURE;
        }
        
        //IOCTL called for set the stream frame rate
        if(XSTREAMER_SUCCESS != stream_hal_set_dummy_latency( stream_id, dummy_stream_latency )) {
                RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set dummy stream latency\n", __FILE__, __LINE__);
                return XSTREAMER_FAILURE;
        }
        
        RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamDummyLatency  success for stream id %d\n", __FILE__, __LINE__, stream_id);
#endif
        return XSTREAMER_SUCCESS;
}

/*
@desc		: API to adjust the fps of the specific video stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: Frame rate to be set to the video stream profile
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::SetStreamFPS(u16 stream_id, u32 fps)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetStreamFPS for stream id %d\n", __FILE__, __LINE__, stream_id);

	//stream ID cannot be above 3
	if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL called for set the stream frame rate
	if(XSTREAMER_SUCCESS != stream_hal_set_fps( stream_id, fps )) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set stream FPS\n", __FILE__, __LINE__);
		t2_event_d("XS_ERR_SetStrmFPS", 1);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamFPS success for stream id %d\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to adjust the GOP of the specific video stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: GOP to be set to the video stream profile
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetStreamGOP(u16 stream_id, u32 gop)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetStreamGOP for stream id %d\n", __FILE__, __LINE__, stream_id);

	//stream ID cannot be above 3
	if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL called for set the stream GOP
	if(XSTREAMER_SUCCESS != stream_hal_set_gop(stream_id, gop)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set stream GOP\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamGOP success for stream id %d\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set the bitrate of the specific video stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: Bitrate to be set to the video stream profile
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetStreamBitRate(u16 stream_id, u32 bitrate)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamBitRate for stream id %d\n", __FILE__, __LINE__, stream_id);

	stream_hal_bitrate_config bitrate_config;

	//stream ID cannot be above 3
	if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL to read the stream bitrate configuration on which the new bitrate is updated
	if(XSTREAMER_SUCCESS != GetStreamBitRateConfig( stream_id, &bitrate_config )) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read the bit rate configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	bitrate_config.average_bitrate = bitrate; //setting the bitrate

	//IOCTL to set the bitrate
	if(XSTREAMER_SUCCESS != SetStreamBitRateConfig( stream_id, &bitrate_config )) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set the bit rate configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamBitRate done for stream id %d\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;

}

/*
@desc		: API to read the bitrate configuration  of the specific video stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: Bitrate_config contains the configuration info
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetStreamBitRateConfig(u16 video_id, stream_hal_bitrate_config *bitrate_config)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetStreamBitRateConfig for stream index %d\n", __FILE__, __LINE__, video_id);

	if (NULL == bitrate_config) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Input structure for bitrate config is NULL \n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	// stream ID cannot be above 3
	if (video_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, video_id);
		return XSTREAMER_FAILURE;
	}

	// Reset
	memset(bitrate_config, 0, sizeof(stream_hal_bitrate_config));

	// IOCTL to read the bitrate config
	if(XSTREAMER_SUCCESS != stream_hal_get_bitrate_config( video_id, bitrate_config)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read the bitrate configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamBitRateConfig success for stream index %d\n", __FILE__, __LINE__, video_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the encoder parameters of the specific video stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: encoder_param contains the encoder parameters
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetEncoderConfig(u16 video_id, stream_hal_encoder_param *encoder_param)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetEncoderConfig for stream index %d\n", __FILE__, __LINE__, video_id);

	if (NULL == encoder_param) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Input structure for encoder parameter is NULL \n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//stream ID cannot be above 3
	if (video_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid video stream index %d\n", __FILE__, __LINE__, video_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL to read the encoder parameters
	if(XSTREAMER_SUCCESS != stream_hal_get_encoder_param( video_id, encoder_param )) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read the encoder configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetEncoderConfig for stream index %d success\n", __FILE__, __LINE__, video_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set the bitrate configuration  of the specific video stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: bitrate_config contains the bitrate configuration info
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetStreamBitRateConfig(u16 video_id, stream_hal_bitrate_config *bitrate_config)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetStreamBitRateConfig for stream id %d\n", __FILE__, __LINE__, video_id);

	if (NULL == bitrate_config) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Input structure for bitrate config is NULL\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//stream ID cannot be above 3
	if (video_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, video_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL to set the stream bitrate configuration
	if (XSTREAMER_SUCCESS != stream_hal_set_bitrate_config(video_id, bitrate_config)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to set bitrate configuration for the stream\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamBitRateConfig success for stream id %d\n", __FILE__, __LINE__, video_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the source buffer configuration
@param		: Flag used to identify video stream profile, valid range is 0~3
		: Bitrate_config contains the bitrate configuration info
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetSourceBufferConfig( stream_hal_source_buffer_setup source_buf_info[] )
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetSourceBufferConfig\n", __FILE__, __LINE__);

	//IOCTL to read the source buffer configuration
	if (XSTREAMER_SUCCESS != stream_hal_get_source_buffer(source_buf_info)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read source buffer configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetSourceBufferConfig done\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the values for each configuration parameter
@param		: Audio configuration data read from audio config file
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
std::vector<std::string> XStreamerProducer::Tokenize( std::string strLine, char delim )
{
	// Vector of string to save tokens
	std::vector <std::string> tokens;

	// stringstream class check1
	std::stringstream check1(strLine);
	std::string intermediate;

	// Tokenizing w.r.t. space '='
	while(getline(check1, intermediate, delim))
	{
	    tokens.push_back(intermediate);
	}
	return tokens;
}

/*
@desc		: API to read the audio configuration from the respective configuration file
@param		: To identify the audio type ( PCM/AAC )
		: Audio configuration
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::ReadAudioConfigFile(u16 audioType, stream_hal_audio_config* paudioconf)
{
	char configData[100] = {'\0'};
	std::string line;
	std::ifstream audioConfigFile;

	if( XSTREAM_FORMAT_PCM == audioType ) { //PCM
		//Open Audio_PCM.conf file
		audioConfigFile.open(PCMAUDIO_CONFIG_FILE_PATH);
	}
	else if ( XSTREAM_FORMAT_AAC == audioType ) { //AAC
		//Open Audio_AAC.conf file
		audioConfigFile.open(AACAUDIO_CONFIG_FILE_PATH);
	}
	else {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid audio type. Cannot open audio config file.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//if( NULL == audioConfigFile) {
	if( ! audioConfigFile.is_open() ) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to open audio config file\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	while( std::getline( audioConfigFile, line ) ) { // for each line read from the file
		// Vector of string to save tokens
		std::vector <std::string> tokens;
		tokens = Tokenize(line, '=');

		if( tokens.size() > 2) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Corrupted audio config file\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}

		if ( "enable" == tokens[0] ) {
			paudioconf->audio_enable_flag = atoi(tokens[1].c_str());
		}
		else if ( "stream_type" == tokens[0] ) {
			if( "pcm" == tokens[1]) {
				paudioconf->stream_type = X_AUDIO_CODEC_LPCM;
			}
			else if( "aac" == tokens[1] ) {
				paudioconf->stream_type = X_AUDIO_CODEC_AAC;
			}
			else {
				RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream type\n", __FILE__, __LINE__);
				paudioconf->stream_type = -1;
			}
		}
		else if ( "sample_rate" == tokens[0] ) {
			paudioconf->sample_rate = atoi(tokens[1].c_str());
		}
		else {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to open audio config file\n", __FILE__, __LINE__);
			return XSTREAMER_FAILURE;
		}
	}

	audioConfigFile.close();

	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the source buffer configuration
@param		: Flag used to identify video stream profile, valid range is 0~3
		: Bitrate_config contains the bitrate configuration info
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::WriteAudioConfigFile(u16 audioType, stream_hal_audio_config* paudioconf)
{
	char configData[100] = {'\0'};
	std::ofstream audioConfigFile;
	std::string strStreamType;

	if( XSTREAM_FORMAT_PCM == audioType ) { //PCM
		//Open Audio_PCM.conf file
		audioConfigFile.open(PCMAUDIO_CONFIG_FILE_PATH);
	}
	else if ( XSTREAM_FORMAT_AAC == audioType ) { //AAC
		//Open Audio_AAC.conf file
		audioConfigFile.open(AACAUDIO_CONFIG_FILE_PATH);
	}

	else {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid audio type. Cannot open audio config file.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//if( NULL == audioConfigFile) {
	if( ! audioConfigFile.is_open() ) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to open audio config file\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	if( X_AUDIO_CODEC_LPCM == paudioconf->stream_type) {
		strStreamType = "pcm";
	}
	else if( X_AUDIO_CODEC_AAC == paudioconf->stream_type) {
		strStreamType = "aac";
	}
	else {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) :Unsupported stream type !!!\n", __FILE__, __LINE__);
                return XSTREAMER_FAILURE;
	}

	sprintf( configData, "enable=%d\nstream_type=%s\nsample_rate=%d\n", paudioconf->audio_enable_flag, strStreamType.c_str(), paudioconf->sample_rate);
	std::string strData(configData);
	audioConfigFile<<strData;

	audioConfigFile.close();

	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set the source buffer resolution  of the specific stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: window width
		: window height
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetSourceBufferResolution(u16 buffer_id, u32 width, u32 height)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetSourceBufferResolution for buffer %d with resoultion %d*%d\n", __FILE__, __LINE__, buffer_id, width, height);


	//buffer ID cannot be above 3
	if ( buffer_id > BUFFER_END_INDEX   ||  buffer_id < BUFFER_START_INDEX ) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid buffer id %d\n", __FILE__, __LINE__, buffer_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL to read the source buffer config on which the new resolution parameter is set
	if (XSTREAMER_SUCCESS != stream_hal_get_source_buffer(&source_buffer_setup)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read source buffer parameters\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	// Setting the resolution
	source_buffer_setup.size[buffer_id].width = width;
	source_buffer_setup.size[buffer_id].height = height;

	//IOCTL called to set the source buffer resolution
	if (XSTREAMER_SUCCESS != stream_hal_set_source_buffer(buffer_id,&source_buffer_setup)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read source buffer parameters\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetSourceBufferResolution success for buffer %d\n", __FILE__, __LINE__, buffer_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set the encoder parameters of the specific stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: Encoder_param contains the encoder configuration
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetEncoderConfig(u16 video_id, stream_hal_encoder_param *encoder_param)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetEncoderConfig for stream index %d\n", __FILE__, __LINE__, video_id);

	if (NULL  == encoder_param) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Input structure for encoder parameter is NULL\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//stream ID cannot be above 3
	if (video_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, video_id);
		return XSTREAMER_FAILURE;
	}

	//IOCTL to set the encoder configuration
	if (XSTREAMER_SUCCESS != stream_hal_set_encoder_param(video_id, encoder_param)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) :  Failed to set the encoder parameters\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetEncoderConfig for stream index %d success\n", __FILE__, __LINE__, video_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the configuartion of the specific stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: The stream configuration
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetStreamConfig(u16 stream_id, stream_hal_stream_config* p_stream_config)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetStreamConfig for stream id %d\n", __FILE__, __LINE__, stream_id);

	//stream ID cannot be above 3
	if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	if( NULL == p_stream_config) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Input parameter for stream configuration is empty\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	memset(p_stream_config, 0, sizeof(stream_hal_stream_config));

	if( XSTREAMER_SUCCESS != stream_hal_get_stream_config(stream_id, p_stream_config)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read stream configuration.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetStreamConfig success for stream id %d\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set the configuartion of the specific stream profile
@param		: Flag used to identify video stream profile, valid range is 0~3
		: The stream configuration
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetStreamConfig(u16 stream_id, stream_hal_stream_config *p_stream_config)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetStreamConfig for stream id %d\n", __FILE__, __LINE__, stream_id);

	//stream ID cannot be above 3
	if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d\n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	if( NULL == p_stream_config) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Input parameter for stream configuration is empty\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	if( XSTREAMER_SUCCESS != stream_hal_set_stream_config(stream_id, p_stream_config)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to read stream configuration.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetStreamConfig success for stream id %d\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to query the YUV source buffer info
@param		: Source buffer Info structure
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::QuerySourceBufferInfo(stream_hal_YUV_buffer_info* p_YUV_buffer_info)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked QuerySourceBufferInfo\n", __FILE__, __LINE__);

	stream_hal_source_buffer_setup source_buffer_info;

	//IOCTL for reading the source buffer confiuration
	if(XSTREAMER_SUCCESS != stream_hal_get_source_buffer( &source_buffer_info)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to get the source buffer configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	for( int nBufferIdx = BUFFER_START_INDEX; nBufferIdx < BUFFER_END_INDEX; nBufferIdx++ ) {
		p_YUV_buffer_info[nBufferIdx].buffer_width = source_buffer_info.size[nBufferIdx].width;
		p_YUV_buffer_info[nBufferIdx].buffer_height = source_buffer_info.size[nBufferIdx].height;
		p_YUV_buffer_info[nBufferIdx].buffer_type = source_buffer_info.type[nBufferIdx];
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : QuerySourceBufferInfo success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to query the audio stream configuration
@param		: Id of audio stream
		: structure of audio configuration
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetAudioStreamConfig(u16 audio_id, stream_hal_audio_config *pconf)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetAudioStreamConfig\n", __FILE__, __LINE__);

	if ( XSTREAMER_SUCCESS != ReadAudioConfigFile(audio_id, pconf)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Audio configuration is not set. GetAudioConfig failed !!!\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetAudioStreamConfig success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set the audio stream configuration
@param		: Id of audio stream
		: structure of audio configuration
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetAudioStreamConfig(u16 audio_id, stream_hal_audio_config *pconf)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked SetAudioStreamConfig for audio id %d\n", __FILE__, __LINE__, audio_id);

	if( XSTREAMER_SUCCESS != WriteAudioConfigFile( audio_id, pconf )) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to write data to audio config file\n", __FILE__, __LINE__, audio_id);
		return XSTREAMER_FAILURE;
	}


	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetAudioStreamConfig success for audio id %d\n", __FILE__, __LINE__, audio_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to read the audio frames - PCM and AAC
@param		: Id of audio stream
                : structure of audio frame
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::ReadAudioFrame(u8** pPCMBuffer, u8** pEncodedBuffer, s32* PCMBufferSize, s32* encodedBufferSize, rdkc_xaudio* pxa)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked GetAudio\n",__FILE__, __LINE__);

	uint8_t* paudio_buffer = NULL;
	uint8_t* paudio_PCMbuffer = NULL;
	int readsz = 0;

	//Reads the audio frame
	readsz = xaudio_capture(&paudio_buffer, &paudio_PCMbuffer, pxa);

	//Update the PCM buffer and its size
	*pPCMBuffer = paudio_PCMbuffer;
	*PCMBufferSize = BUFFER_SIZE_PCM;

	//Update the encoded buffer and its size
	if(readsz)
	{
		*pEncodedBuffer = paudio_buffer;
		*encodedBufferSize = readsz;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : GetAudio success\n",__FILE__, __LINE__);

	return XSTREAMER_SUCCESS;
}


/*
@desc		: API to initialize Audio stream configuration
@param		: Id of audio stream
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
rdkc_xaudio* XStreamerProducer::AudioInit(u16 audio_id)
{
	int mode = rdkc_xaOpenMode_Capture;
	rdkc_xaConfig xAudioconfig;
	stream_hal_audio_config audio_config;

	memset(&xAudioconfig, 0, sizeof(rdkc_xaConfig));
	xAudioconfig.channel_count = CHANNEL_COUNT_MONO;
	xAudioconfig.sample_rate = AUDIO_SAMPLE_RATE_8K;
	
	if( XSTREAMER_SUCCESS == ReadAudioConfigFile(audio_id, &audio_config)) {
                        xAudioconfig.sample_rate = audio_config.sample_rate;
        }

	if ((XSTREAM_FORMAT_AAC == audio_id)) {
		xAudioconfig.codec = rdkx_xaAudoCodec_AAC;
		xAudioconfig.format = rdkc_xaAACFormat_ADTS;
	}
	else if((XSTREAM_FORMAT_PCM == audio_id))
	{
		RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : No CODEC needed for PCM\n",__FILE__, __LINE__);
	}
	else {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid audio id\n",__FILE__, __LINE__);
		return NULL;
	}

	rdkc_xaudio* pxa = NULL;
	pxa = xaudio_open(&xAudioconfig, mode);

	if(!pxa) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to open xaudio engine.\n",__FILE__, __LINE__);
		return NULL;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : AudioInit success for audio audio_id %d pxa = %x\n", __FILE__, __LINE__, audio_id, pxa);
	return pxa;
}

/*
@desc		: API to close Audio resources
@param		: void
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::AudioClose(rdkc_xaudio* pxa)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked AudioClose\n", __FILE__, __LINE__);

	xaudio_close(pxa);

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : AudioClose success pxa = %x\n", __FILE__, __LINE__, pxa);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to initialize overlay
@param		: Nil
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::InitOverlay()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : InitOverlay invoked\n", __FILE__, __LINE__);

	if( XSTREAMER_SUCCESS != stream_hal_init_overlay()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : InitOverlay failed\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : InitOverlay success\n", __FILE__, __LINE__);

	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set overlay
@param		: info overlay information
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetOverlay(overlayInfo *overlay_Info)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetOverlay invoked\n", __FILE__, __LINE__);

	if( NULL == overlay_Info ) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : SetOverlay failed as overlayInfo is NULL\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	stream_hal_overlay_info overlay_info;
	memset( &overlay_info, 0, sizeof(stream_hal_overlay_info));

	overlay_info.streamID = (stream_hal_overlay_streamID)overlay_Info->streamID;
	overlay_info.areaID = (stream_hal_overlay_areaID)overlay_Info->areaID;
	overlay_info.x = overlay_Info->x;
	overlay_info.y = overlay_Info->y;
	strncpy( overlay_info.BMPfilename, overlay_Info->BMPfilename, sizeof( overlay_info.BMPfilename ));
	overlay_info.alpha = overlay_Info->alpha;

	if( XSTREAMER_SUCCESS != stream_hal_set_overlay(&overlay_info)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : SetOverlay failed.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : SetOverlay success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to disable overlay
@param		: Stream ID
		: Area ID
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::DisableOverlay(overlayStreamID streamId, overlayAreaID areaId)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : DisableOverlay invoked\n", __FILE__, __LINE__);

	if( XSTREAMER_SUCCESS != stream_hal_disable_overlay((stream_hal_overlay_streamID) streamId,
														(stream_hal_overlay_areaID) areaId)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : DisableOverlay failed.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : DisableOverlay success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to disable/enable HDR
@param		: hdr mode
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetHDRMode( u16 hdr_mode )
{
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Setting HDR mode: %d->%u \n", __FILE__, __LINE__, m_hdr_mode, hdr_mode);
	m_hdr_mode = hdr_mode;
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to set zoom
@param		: Buffer ID
		: Width of zoomed video
		: Height of zoomed video
		: X coordinate of lower left corner
		: Y coordinate of lower left corner
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetZoom(u16 buffer_id, u32 width, u32 height, u32 xOffset, u32 yOffset)
{
#ifdef S5L
	if( XSTREAMER_SUCCESS != stream_hal_set_zoom(buffer_id, width, height, xOffset, yOffset))
	{
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : SetZoom failed.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : SetZoom success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#else
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : SetZoom not available\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#endif
}
/*
@desc		: API to get zoom
@param		: Buffer ID
		: Struct to store zoom info
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::GetZoom(u16 buffer_id, stream_hal_zoom_info *p_zoom_info)
{
#ifdef S5L
	if( XSTREAMER_SUCCESS != stream_hal_get_zoom(buffer_id, p_zoom_info))
	{
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : GetZoom failed.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : GetZoom success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#else
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : GetZoom not available\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#endif
}

/*
@desc		: API to set Pan
@param		: Buffer ID
		: X offset of window shift
		: Y offset of window shift
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::SetPan(u16 buffer_id, int xShift, int yShift)
{
	// first obtain height and width of current zoom
#ifdef S5L
	stream_hal_zoom_info zoomInfo = {0};

	if( XSTREAMER_SUCCESS != stream_hal_get_zoom(buffer_id, &zoomInfo))
	{
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : SetPan failed - GetZoom failure.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	//get current zoom height and width, which will not change
	int height = zoomInfo.height;
	int width = zoomInfo.width;
	// apply shift to window
	int xOffset = zoomInfo.x + xShift;
	int yOffset = zoomInfo.y + yShift;

	// set zoom with same height and width, but different offset
	if(XSTREAMER_SUCCESS != stream_hal_set_zoom(buffer_id, width, height, xOffset, yOffset))
	{
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : SetPan failed.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : SetPan success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#else
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : SetPan not available\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#endif
}

/*
@desc		: API to reset Zoom
@param		: Buffer ID
@ret		:  0: XSTREAMER_SUCCESS
		: -1: XSTREAMER_FAILURE
*/
xstreamerErr_t XStreamerProducer::ResetZoom(u16 buffer_id)
{
#ifdef S5L
	// check that buffer_id is valid and non-zero
	if (buffer_id < 1 || buffer_id >= STREAM_HAL_SRC_BUFFER_NUM_MAX)
	{
		RDK_LOG(RDK_LOG_WARN,"LOG.RDK.XSTREAM","%s(%d) : ResetZoom failed - invalid buffer ID.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	// Setting the zoom window to be 0x0 automatically returns it to its original size
	if (XSTREAMER_SUCCESS != stream_hal_set_zoom(buffer_id, 0, 0, 0, 0))
	{
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : ResetZoom failed - Failed HAL reset_zoom.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : ResetZoom success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#else
	RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : ResetZoom not available\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
#endif
}


/*
@desc		: API to get hardware time
@param		: Nil
@ret		: time in milliseconds
*/
 unsigned long XStreamerProducer::GetTime()
{
	return stream_hal_get_msec();
}

/*
@desc		: API to check the stream state
@param		: Stream Id
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::CheckStreamState(int stream_id)
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked CheckStreamState for stream %d\n", __FILE__, __LINE__, stream_id);

	if (stream_id >= STREAM_HAL_STREAM_NUM_MAX) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Invalid stream id %d \n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	//Check if stream state is encoding or not
	if ( XSTREAMER_SUCCESS != stream_hal_check_stream_state(stream_id)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Stream %d is not in encoding state. CheckStreamState failed\n", __FILE__, __LINE__, stream_id);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Stream %d is in encoding state. CheckStreamState success\n", __FILE__, __LINE__, stream_id);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to check all source buffers state
@param		: Nil
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::CheckSourceBuffersState()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked CheckSourceBuffersState\n", __FILE__, __LINE__);

	stream_hal_source_buffer_setup source_buffer_info;
	memset(&source_buffer_info, 0, sizeof(stream_hal_source_buffer_setup));

	//Reading the source buffer configuration
	if(XSTREAMER_SUCCESS != stream_hal_get_source_buffer( &source_buffer_info)) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Failed to get the source buffer configuration\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	u32 buffer_type = -1;
	for( int nBufferIdx = BUFFER_START_INDEX; nBufferIdx < BUFFER_END_INDEX; nBufferIdx++ ) {
		buffer_type = source_buffer_info.type[nBufferIdx];
		if (IAV_SRCBUF_TYPE_ENCODE != buffer_type) {
			RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Source buffer %d not of encode type.\n", __FILE__, __LINE__, nBufferIdx);
			return XSTREAMER_FAILURE;
		}
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : CheckSourceBuffersState success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}

/*
@desc		: API to check the device driver state
@param		: Nil
@ret		: XSTREAMER_SUCCESS on Success
		: XSTREAMER_FAILURE on Failure
*/
xstreamerErr_t XStreamerProducer::CheckDeviceDriverState()
{
	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : Invoked CheckDeviceDriverState\n", __FILE__, __LINE__);

	// 1. Check the current Device driver state, returns failure if not in encoding state
	if( XSTREAMER_SUCCESS != stream_hal_check_iav_state()) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : IAV driver not in encoding state\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	// 2. Check encode stream state for stream 0 and stream 1, returns failure if both streams are not in encoding state
	if( (XSTREAMER_SUCCESS != CheckStreamState(STREAM_A)) && (XSTREAMER_SUCCESS != CheckStreamState(STREAM_B)) ) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : Stream A and B are not in encoding state.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	// 3. Check the source buffer type for all 4 source buffers, returns failure even if any 1 of the buffer is not of encode type
	if( XSTREAMER_SUCCESS != CheckSourceBuffersState() ) {
		RDK_LOG(RDK_LOG_ERROR,"LOG.RDK.XSTREAM","%s(%d) : All source buffers are not of encode type.\n", __FILE__, __LINE__);
		return XSTREAMER_FAILURE;
	}

	RDK_LOG(RDK_LOG_DEBUG,"LOG.RDK.XSTREAM","%s(%d) : CheckDeviceDriverState success\n", __FILE__, __LINE__);
	return XSTREAMER_SUCCESS;
}
