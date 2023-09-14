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

#include "xStreamerConsumer.h"
XStreamerConsumer objConsumer;

/*
@desc       : Method to test video stream H264
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int  xStream_test_H264(){

	u16 keyvalue = 1;
	frameInfoH264 *appFrameInfo = NULL;
	int write_bytes = 0;
	FILE *fp = NULL;
	FILE *audiofile = NULL;
	u16 format = 1; //For H264
	int av_flag=1;
	int frame_num = 0;
	int frame_num_audio = 0;
	s32 fd = -1;
	int audio_enable = 0;
	int audio_format = 0;

	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &keyvalue );
	printf("\nEnter 1 to enable audio : ");
	scanf("%d", &audio_enable);

	av_flag = 1;

	if( audio_enable == 1 ) {

		printf("\nEnter 1 for aac 2 for pcm : ");
		scanf("%d", &audio_format);
		if( 1 == audio_format) { //AAC

			av_flag = 3;
			keyvalue |=  (XSTREAM_FORMAT_AAC << 4);

			unlink("/opt/aac_test.aac");
			audiofile = fopen( "/opt/aac_test.aac", "wb");
		}
		else if (2 == audio_format) { //PCM
			av_flag = 3;

			unlink("/opt/pcm_test.pcm");
			audiofile = fopen( "/opt/pcm_test.pcm", "wb");
		}
		else {
			audio_enable = 0;
			printf("\nIncorrect audio format, fetching only video stream\n");
		}
	}

	fd = objConsumer.StreamInit( keyvalue, format, av_flag );
	if ( fd < 0 ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Invalid fd\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}

	unlink("/opt/video_xstream_frame.H264");
	fp = fopen( "/opt/video_xstream_frame.H264", "wo+" );

	if ( NULL == fp ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :open video file open error\n", __FILE__, __LINE__ );
	}

	appFrameInfo = objConsumer.GetH264FrameContainer();

	if(NULL == appFrameInfo) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) Error in receiving the h264 frame container\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}
	while ( 1 ) {
		xstreamerErr_t ret = objConsumer.ReadFrame(keyvalue,format,appFrameInfo);
		if ( XSTREAMER_FRAME_NOT_READY == ret ) {
			RDK_LOG( RDK_LOG_WARN, "LOG.RDK.XSTREAM","%s(%d) Frame Not Ready!\n",__FILE__, __LINE__ );
		}
		else {
			if (XSTREAMER_SUCCESS == ret) {

				if( ( XSTREAM_STREAM_TYPE_PCM == appFrameInfo->stream_type ) ||( XSTREAM_STREAM_TYPE_AAC == appFrameInfo->stream_type ) ) {
					RDK_LOG( RDK_LOG_DEBUG, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Reading audio frame!\n",__FILE__, __LINE__ );

					if(!audiofile) {
						return XSTREAMER_FAILURE;
					}

					write_bytes = fwrite((char *)appFrameInfo->frame_ptr, sizeof(uint8_t), appFrameInfo->frame_size, audiofile);
					if ( write_bytes <= 0 ) {
						RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: errmsg(%d)=%s!\n", __FILE__, __LINE__, errno, strerror( errno ) );
						break;
					}

					RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :xStream AUDIO timestamp:%lu streamid %d stream_type %d pic_type %ld frame_num %ld frame_size %ld width %ld height %ld arm_pts %lld dsp_pts %lld \n", __FILE__, __LINE__, appFrameInfo->frame_timestamp, appFrameInfo->stream_id, appFrameInfo->stream_type, appFrameInfo->pic_type, appFrameInfo->frame_num, appFrameInfo->frame_size, appFrameInfo->width, appFrameInfo->height, appFrameInfo->arm_pts, appFrameInfo->dsp_pts );

					frame_num_audio++;
					if( 256 == frame_num_audio ) {
						RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Audio Successfully wrote %d frame Chunk!!!\n", __FILE__, __LINE__, frame_num_audio );
					break;
					}
				}
				else {
					write_bytes = fwrite( ( char * ) appFrameInfo->frame_ptr, appFrameInfo->frame_size, 1, fp );
					if ( write_bytes <= 0 ) {
						RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: errmsg(%d)=%s!\n", __FILE__, __LINE__, errno, strerror( errno ) );
						break;
					}

					RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :xStream VIDEO timestamp:%lu streamid %d stream_type %d pic_type %ld frame_num %ld frame_size %ld width %ld height %ld arm_pts %lld dsp_pts %lld \n", __FILE__, __LINE__, appFrameInfo->frame_timestamp, appFrameInfo->stream_id, appFrameInfo->stream_type, appFrameInfo->pic_type, appFrameInfo->frame_num, appFrameInfo->frame_size, appFrameInfo->width, appFrameInfo->height, appFrameInfo->arm_pts, appFrameInfo->dsp_pts );

					frame_num++;
					if ( 256 == frame_num ) {
						RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Video Successfully wrote %d frames !!!\n", __FILE__, __LINE__, frame_num );
						break;
					}
				}
			}//if block
			else {
				if (XSTREAMER_FAILURE == ret) {
					RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) : Failed to ReadFrame: keyvalue = %d, format = %d\n", __FILE__, __LINE__, keyvalue, format);
				}
			}
		}//else block
	} // while block

	if ( NULL != fp ) {
		fclose( fp );
		fp = NULL;
	}

	if( audio_enable == 1 ) {

		if ( NULL != audiofile ) {
			fclose( audiofile );
			audiofile = NULL;
		}
	}

	//Close connection
	RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) : Streaming completed\n", __FILE__, __LINE__ );

	if ( XSTREAMER_SUCCESS != objConsumer.StreamClose(fd, av_flag) ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) : Failed to release the resources\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}

	return XSTREAMER_SUCCESS;
}

/*
@desc       : Method to test video stream YUV
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xstream_test_YUV(){
	FILE *fp = NULL;
	int frame_num = 0;
	int write_bytes = 0;
	frameInfoYUV  *appYUVFrameInfo = NULL;
	u16 format = 0;
	u16 keyvalue = 1;
	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &keyvalue );

	if ( XSTREAMER_SUCCESS != objConsumer.RAWInit(keyvalue) ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) :TestApp:: Invalid Sockfd\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}

	unlink("/opt/video_xstream_frame.YUV");
	fp = fopen( "/opt/video_xstream_frame.YUV", "wo+" );

	if ( NULL == fp ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :open video file error\n", __FILE__, __LINE__ );
	}

	appYUVFrameInfo = objConsumer.GetRAWFrameContainer();

	if(NULL == appYUVFrameInfo) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) Error in receving the RAW frame container\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}

	RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM", "%s(%d) :Start capturing raw frames from %d buffer\n", __FILE__, __LINE__, keyvalue+1);

	while ( 1 ) {

		if ( XSTREAMER_SUCCESS == objConsumer.ReadRAWFrame( keyvalue, format, appYUVFrameInfo ) ) {
			RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) xStream TestApp: width %ld heigt %ld pitch %ld seq_num %ld format %ld flag %ld dsp_pts %lld mono_pts %lld \n",
				__FILE__, __LINE__, appYUVFrameInfo->width, appYUVFrameInfo->height, appYUVFrameInfo->pitch,
				appYUVFrameInfo->seq_num, appYUVFrameInfo->format, appYUVFrameInfo->flag, appYUVFrameInfo->dsp_pts,appYUVFrameInfo->mono_pts);
			if ( NULL != fp ) {
				write_bytes = fwrite((char *) appYUVFrameInfo->y_addr, appYUVFrameInfo->width * appYUVFrameInfo->height, 1, fp );
				write_bytes = fwrite((char *) appYUVFrameInfo->uv_addr,
				appYUVFrameInfo->width * appYUVFrameInfo->height / 2, 1, fp );
				frame_num++;

				if ( 64 == frame_num ) {
					break;
				}
			}
		}
		else {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) : Failed to ReadRAWFrame: keyvalue = %d, format = %d\n", __FILE__, __LINE__, keyvalue, format);
		}
	}

	if ( fp ) {
		fclose( fp );
		fp = NULL;
	}
	//Close connection
	RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) : Streaming completed\n", __FILE__, __LINE__ );

	if ( XSTREAMER_SUCCESS != objConsumer.RAWClose( ) ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) : Failed to release the resources\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}

	return XSTREAMER_SUCCESS;
}

/*
@desc       : Method to test audio stream
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xstream_test_Audio() {
	u16 format = 1;
	FILE *audiofile = NULL;
	frameInfoH264 *appFrameInfo = NULL;
	u16 keyvalue = 0;
	int audio_format;
	int frame_num_audio = 0;
	int av_flag = 2; //Audio only
	s32 fd = -1;

	printf("\nEnter 1 for aac 2 for pcm : ");
	scanf("%d", &audio_format);

	if( 1 == audio_format) { //AAC

		keyvalue |=  (XSTREAM_FORMAT_AAC << 4);

		unlink("/opt/aac_test.aac");
		audiofile = fopen( "/opt/aac_test.aac", "wb");
	}
	else if ( 2 == audio_format) { //PCM

		unlink("/opt/pcm_test.pcm");
		audiofile = fopen( "/opt/pcm_test.pcm", "wb");
	}
	else {
		printf("\nIncorrect audio format, fetching aac data\n");
	}

	fd = objConsumer.StreamInit( keyvalue, format, av_flag );
	if ( fd < 0 ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Invalid fd\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}	

	appFrameInfo = objConsumer.GetH264FrameContainer();

	if( NULL == appFrameInfo ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) Error in receiving the frame container\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}

	while ( 1 ) {
		xstreamerErr_t ret = objConsumer.ReadFrame(keyvalue,format,appFrameInfo);
			if ( XSTREAMER_FRAME_NOT_READY == ret ) {
				RDK_LOG( RDK_LOG_WARN, "LOG.RDK.XSTREAM","%s(%d) Frame Not Ready!\n",__FILE__, __LINE__ );
		}
		else {
			if (XSTREAMER_SUCCESS == ret) {
				if( ( XSTREAM_STREAM_TYPE_PCM == appFrameInfo->stream_type ) ||( XSTREAM_STREAM_TYPE_AAC == appFrameInfo->stream_type ) ) {
					RDK_LOG( RDK_LOG_DEBUG, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Reading audio frame!\n",__FILE__, __LINE__ );

					if(!audiofile) {
						return XSTREAMER_FAILURE;
					}

					fwrite((char *) appFrameInfo->frame_ptr, sizeof(uint8_t), appFrameInfo->frame_size, audiofile);

					RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :xStream AUDIO timestamp:%lu streamid %d stream_type %d pic_type %ld frame_num %ld frame_size %ld width %ld height %ld arm_pts %lld dsp_pts %lld \n", __FILE__, __LINE__, appFrameInfo->frame_timestamp, appFrameInfo->stream_id, appFrameInfo->stream_type, appFrameInfo->pic_type, appFrameInfo->frame_num, appFrameInfo->frame_size, appFrameInfo->width, appFrameInfo->height, appFrameInfo->arm_pts, appFrameInfo->dsp_pts );

					frame_num_audio++;
					if( 256 == frame_num_audio ) {
						if ( NULL != audiofile ) {
							fclose( audiofile );
							audiofile = NULL;
						}
					RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Audio Successfully wrote %d frame Chunk!!!\n", __FILE__, __LINE__, frame_num_audio );
					break;
					}
				}
			}
		}
	}

	//Close connection
	RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) : Streaming completed\n", __FILE__, __LINE__ );

	if ( XSTREAMER_SUCCESS != objConsumer.StreamClose(fd, av_flag) ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) : Failed to release the resources\n", __FILE__, __LINE__ );
		return XSTREAMER_FAILURE;
	}

	return XSTREAMER_SUCCESS;
}

/*
@desc       : Method to set stream configuration
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_stream_config(){

	stream_hal_stream_config pconf;
	memset(&pconf, 0, sizeof (stream_hal_stream_config));
	u16 keyvalue = 1;
	int ret = XSTREAMER_FAILURE;

	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &keyvalue );
	printf("\nEnter stream type ( 1 - H264, 2 - MJPEG ): ");
	scanf("%u", &pconf.stream_type);
	printf("\nEnter width and height in pixel: ");
	scanf("%u%u", &pconf.width, &pconf.height);
	printf("\nEnter frame rate ( 1 to 30): ");
	scanf("%u", &pconf.frame_rate);
	printf("\nEnter gov_length (2 to 150): ");
	scanf("%u", &pconf.gov_length);
	printf("\nEnter profile ( 0: Baseline 1: Main 2: High ) : ");
	scanf("%u", &pconf.profile);
	printf("\nEnter quality_type ( 0 - default, 1 - fix quality, variable type bit rate, 2 - ABR ) : ");
	scanf("%u", &pconf.quality_type);
	printf("\nEnter quality_level ( 1 to 5 ) : ");
	scanf("%u", &pconf.quality_level);
	printf("\nEnter bit rate in Kbps : ");
	scanf("%u", &pconf.bit_rate);
	printf("\nEnter map buffer id ( 0 - main_buffer, 1 - second_buffer, 2 - third_buffer, 3 - forth_buffer ) : ");
	scanf("%d",&pconf.map_buffer_id);

	int choice;
	printf("\nEnter 1 to confirm setting below configuration for Stream : %u ::\n", keyvalue);
	printf("Stream type = %u , ", pconf.stream_type);
	printf("Width = %u , ", pconf.width);
	printf("height = %u , ", pconf.height);
	printf("frame rate = %u , ",  pconf.frame_rate);
	printf("gov length = %u , ",  pconf.gov_length);
	printf("profile = %u , ", pconf.profile);
	printf("quality type = %u , ", pconf.quality_type);
	printf("quality level = %u , ",  pconf.quality_level);
	printf("bit rate = %u , ",  pconf.bit_rate);
	printf("map buffer id = %d\n", pconf.map_buffer_id);
	printf("Enter choice : ");

	scanf("%d", &choice);

	if ( choice == 1 ) {
		int ret = objConsumer.SetStreamConfig(keyvalue, &pconf);

		if (XSTREAMER_SUCCESS == ret) {
			printf("\nSet stream config is called for stream_id = %d, check if settings are applied by calling application with it's GET option\n", keyvalue);
		}
		else {
			printf("\nSet stream config failed!\n");
		}
	}
	return ret;
}

/*
@desc       : Method to get the current stream configuration
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_get_stream_config(){

	stream_hal_stream_config pconf;
	memset(&pconf, 0, sizeof (stream_hal_stream_config));
	u16 stream_id;

	printf("\nEnter Stream id (0 -3) : ");
	scanf("%u", &stream_id);
	int ret = objConsumer.GetStreamConfig(stream_id, &pconf);

	if (XSTREAMER_SUCCESS == ret) {
		printf("Stream type = %u\n",pconf.stream_type);
		printf("Width = %u\n",pconf.width);
		printf("height = %u\n",pconf.height);
		printf("frame rate = %u\n", pconf.frame_rate);
		printf("gov length = %u\n", pconf.gov_length);
		printf("profile = %u\n",pconf.profile);
		printf("quality type = %u\n",pconf.quality_type);
		printf("quality level = %u\n", pconf.quality_level);
		printf("bit rate = %u\n", pconf.bit_rate);
		printf("map buffer id = %d\n", pconf.map_buffer_id);
	}
	else {
		printf("\nGet stream config failed!\n");
	}
	return ret;
}

/*
@desc       : Method to set audio stream configuration
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_audio_stream_config(){

	stream_hal_audio_config pconf;
	memset(&pconf, 0, sizeof (stream_hal_audio_config));
	u16 audio_id;

	printf("\nEnter 1 for AAC; 0 for PCM format : ");
	scanf("%u", &audio_id );
	printf("\nEnter audio enable flag (0 - Disable, 1 - Enable ): " );
	scanf("%u", &pconf.audio_enable_flag);
	printf("\nEnter audio type  (3 - LPCM, 10 - AAC ): " );
	scanf("%u", &pconf.stream_type);
	printf("\nEnter sample rate: " );
	scanf("%u", &pconf.sample_rate);

	int ret = objConsumer.SetAudioStreamConfig(audio_id, &pconf);
	printf("\nSet audio config is called for audio_id = %d, check if settings are applied by calling application with it's GET option\n", audio_id);
	return ret;
}

/*
@desc       : Method to get audio stream configuration
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_get_audio_stream_config(){

	stream_hal_audio_config pconf;
	memset(&pconf, 0, sizeof (stream_hal_audio_config));
	u16 audio_id;

	printf("\nEnter 1 for AAC; 0 for PCM format : ");
	scanf("%u", &audio_id);
	int ret = objConsumer.GetAudioStreamConfig(audio_id, &pconf);

	if (XSTREAMER_SUCCESS == ret) {
		printf("audio enable flag = %u\n",pconf.audio_enable_flag);
		printf("stream type = %u\n" , pconf.stream_type );
		printf("sample rate = %u\n", pconf.sample_rate );
		return XSTREAMER_SUCCESS;
	}
	else {
		printf("\nGet Audio stream config failed!\n");
		return XSTREAMER_FAILURE;
	}

	return XSTREAMER_FAILURE;
}

/*
@desc       : Method to set stream FPS
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_stream_FPS(){
	u32 fps;
	u16 keyvalue = 1;
	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &keyvalue );
	printf("\nEnter fps: ");
	scanf("%u",&fps);

	int ret = objConsumer.SetStreamFPS(keyvalue,fps);
	printf("\nSet stream FPS is called for stream_id = %d, check if settings are applied with (test_encode --show-stream-info) \n", keyvalue);
	return ret;
}

/*
@desc       : Method to set stream GOP
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_stream_GOP() {
	u32 gop;
	u16 keyvalue = 1;
	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &keyvalue );
	printf("\nEnter gop: ");
	scanf("%u",&gop);

	int ret = objConsumer.SetStreamGOP(keyvalue,gop);
	printf("\nSet stream GOP is called for stream_id = %d, check if settings are applied by checking (gov length) in  GET STREAM CONFIG option\n", keyvalue);
	return ret;
}

/*
@desc       : Method to get stream bitrate configiruation
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_get_stream_bitrate_config(){
	u16 stream_id;
	stream_hal_bitrate_config pbitrateConf;
	memset(&pbitrateConf, 0, sizeof (stream_hal_bitrate_config));

	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &stream_id);
	int ret = objConsumer.GetStreamBitrateConfig( stream_id, &pbitrateConf);

	if ( XSTREAMER_SUCCESS == ret ){
		printf("\naverage_bitrate = %u", pbitrateConf.average_bitrate );
		printf("\nvbr_setting = %u", pbitrateConf.vbr_setting );
		printf("\nqp_min_on_I = %u", pbitrateConf.qp_min_on_I );
		printf("\nqp_max_on_I = %u", pbitrateConf.qp_max_on_I );
		printf("\nqp_min_on_P = %u", pbitrateConf.qp_min_on_P );
		printf("\nqp_max_on_P = %u", pbitrateConf.qp_max_on_P );
		printf("\nqp_min_on_B = %u", pbitrateConf.qp_min_on_B );
		printf("\nqp_max_on_B = %u", pbitrateConf.qp_max_on_B );
		printf("\ni_qp_reduce = %u", pbitrateConf.i_qp_reduce );
		printf("\np_qp_reduce = %u", pbitrateConf.p_qp_reduce );
		printf("\nadapt_qp = %u", pbitrateConf.adapt_qp );
		printf("\nskip_flag = %u", pbitrateConf.skip_flag );
		printf("\nq_qp_reduce = %u", pbitrateConf.q_qp_reduce );
		printf("\nqp_min_on_Q = %u", pbitrateConf.qp_min_on_Q );
		printf("\nqp_max_on_Q = %u", pbitrateConf.qp_max_on_Q );
		printf("\nlog_q_num_minus_1 = %u", pbitrateConf.log_q_num_minus_1 );
		printf("\nmax_i_size_KB = %u", pbitrateConf.max_i_size_KB );
		printf("\nqp_min_on_C = %u", pbitrateConf.qp_min_on_C );
		printf("\nqp_max_on_C = %u", pbitrateConf.qp_max_on_C );
		printf("\nqp_min_on_D = %u", pbitrateConf.qp_min_on_D );
		printf("\nqp_max_on_D = %u", pbitrateConf.qp_max_on_D );
		printf("\nb_qp_reduce = %u", pbitrateConf.b_qp_reduce );
		printf("\nc_qp_reduce = %u", pbitrateConf.c_qp_reduce );
		printf("\nsvbr_ness = %u", pbitrateConf.svbr_ness );
		printf("\ncbr_stable_br_fluctuation = %u", pbitrateConf.cbr_stable_br_fluctuation );
		printf("\nvbr_min_bitrate = %u", pbitrateConf.vbr_min_bitrate );
		printf("\nvbr_max_bitrate = %u\n", pbitrateConf.vbr_max_bitrate );
	}
	else {
		printf("\nGet Stream bitrate config failed!\n");
	}

	return ret;
}

/*
@desc       : Method to set stream bitrate configiruation
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_stream_bitrate_config(){
	u16 stream_id;
	stream_hal_bitrate_config pbitrateConf;
	memset(&pbitrateConf, 0, sizeof (stream_hal_bitrate_config));

	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &stream_id);

	printf("\nEnter average_bitrate : ");
	scanf("%u", &pbitrateConf.average_bitrate );
	printf("Enter vbr_setting : ");
	scanf("%u", &pbitrateConf.vbr_setting );
	printf("Enter qp_min_on_I : ");
	scanf("%u", &pbitrateConf.qp_min_on_I );
	printf("Enter qp_max_on_I : ");
	scanf("%u", &pbitrateConf.qp_max_on_I );
	printf("Enter qp_min_on_P : ");
	scanf("%u", &pbitrateConf.qp_min_on_P );
	printf("Enter qp_max_on_P : ");
	scanf("%u", &pbitrateConf.qp_max_on_P );
	printf("Enter qp_min_on_B : ");
	scanf("%u", &pbitrateConf.qp_min_on_B );
	printf("Enter qp_max_on_B : ");
	scanf("%u", &pbitrateConf.qp_max_on_B );
	printf("Enter i_qp_reduce : ");
	scanf("%u", &pbitrateConf.i_qp_reduce );
	printf("Enter p_qp_reduce : ");
	scanf("%u", &pbitrateConf.p_qp_reduce );
	printf("Enter adapt_qp : ");
	scanf("%u", &pbitrateConf.adapt_qp );
	printf("Enter skip_flag : ");
	scanf("%u", &pbitrateConf.skip_flag );
	printf("Enter q_qp_reduce : ");
	scanf("%u", &pbitrateConf.q_qp_reduce );
	printf("Enter qp_min_on_Q : ");
	scanf("%u", &pbitrateConf.qp_min_on_Q );
	printf("Enter qp_max_on_Q : ");
	scanf("%u", &pbitrateConf.qp_max_on_Q );
	printf("Enter log_q_num_minus_1 : ");
	scanf("%u", &pbitrateConf.log_q_num_minus_1 );
	printf("Enter max_i_size_KB : ");
	scanf("%u", &pbitrateConf.max_i_size_KB );
	printf("Enter qp_min_on_C : ");
	scanf("%u", &pbitrateConf.qp_min_on_C );
	printf("Enter qp_max_on_C : ");
	scanf("%u", &pbitrateConf.qp_max_on_C );
	printf("Enter qp_min_on_D : ");
	scanf("%u", &pbitrateConf.qp_min_on_D );
	printf("Enter qp_max_on_D : ");
	scanf("%u", &pbitrateConf.qp_max_on_D );
	printf("Enter b_qp_reduce : ");
	scanf("%u", &pbitrateConf.b_qp_reduce );
	printf("Enter c_qp_reduce : ");
	scanf("%u", &pbitrateConf.c_qp_reduce );
	printf("Enter svbr_ness : ");
	scanf("%u", &pbitrateConf.svbr_ness );
	printf("Enter cbr_stable_br_fluctuation : ");
	scanf("%u", &pbitrateConf.cbr_stable_br_fluctuation );
	printf("Enter vbr_min_bitrate : ");
	scanf("%u", &pbitrateConf.vbr_min_bitrate );
	printf("Enter vbr_max_bitrate : ");
	scanf("%u", &pbitrateConf.vbr_max_bitrate );

	int ret = objConsumer.SetStreamBitrateConfig(stream_id, &pbitrateConf);

	if ( XSTREAMER_SUCCESS == ret ) {
		printf("\nStream bitrate config is called for stream_id = %d, check if settings are applied by calling application with it's GET option\n", stream_id);
	}
	else {
		printf("\nSet Stream bitrate config failed!\n");
	}

	return ret;
}

/*
@desc       : Method to get source buffer resolution
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_get_source_buffer_resolution(){
	u16 buffer_id;
	u32 width, height;
	printf("\nEnter buffer_id : ");
	scanf("%u", &buffer_id);
	int ret = objConsumer.GetSourceBufferResolution(buffer_id, width, height);

	if ( XSTREAMER_SUCCESS == ret ){
		printf("\nHeight = %u", height);
		printf("\nWidth = %u\n", width);
	}
	else {
		printf("\nGet source buffer Resolution failed!\n");
	}

	return ret;
}

/*
@desc       : Method to set stream bitrate
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_stream_bitrate(){
	u32 bitrate;
	u16 keyvalue = 1;
	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &keyvalue );
	printf("Enter bitrate: ");
	scanf("%u",&bitrate);
	int ret = objConsumer.SetStreamBitRate(keyvalue,bitrate);

	if (XSTREAMER_SUCCESS == ret ) {
		printf("\nSet Stream Bitrate successful!\n");
		return XSTREAMER_SUCCESS;
	}
	else {
		printf("\nSet Stream Bitrate failed!\n");
		return XSTREAMER_FAILURE;
	}

	return XSTREAMER_FAILURE;
}

/*
@desc       : Method to get stream bitrate
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_get_stream_bitrate(){
	u32 streambitrate = 0;
	u16 keyvalue = 1;
	printf("\nEnter stream id (0-3) : ");
	scanf("%u", &keyvalue);

	int ret = objConsumer.GetStreamBitRate(keyvalue, streambitrate);

	if(XSTREAMER_SUCCESS == ret) {
		printf("\nBitrate = %u for stream_id %d\n", streambitrate, keyvalue);
	}
	else {
		printf("\nGet Stream bitrate failed!\n");
	}

	return ret;
}

/*
@desc       : Method to set overlay to video stream
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_overlay(){

	overlayInfo overlay_Info;
	memset(&overlay_Info, 0, sizeof(overlayInfo));

	const char bmp_Default[50] = "/etc/xfinity_logo.bmp";
	int bmpFlag = 0;
	int alphaFlag = 0;
	printf("\nEnter stream id (0-3) : ");
	scanf("%d",&overlay_Info.streamID);
	printf("Enter areaid (0-3) : ");
	scanf("%d",&overlay_Info.areaID);
	printf("Enter x: ");
	scanf("%d",&overlay_Info.x);
	printf("Enter y: ");
	scanf("%d",&overlay_Info.y);
	printf("Enter 1 to input BMPfilename (Enter 0 to skip): ");
	scanf("%d",&bmpFlag);
	if( bmpFlag == 1 ){
		printf("\nEnter file name along with file path: ");
		scanf("%s", overlay_Info.BMPfilename);
	}
	else {
		memcpy(overlay_Info.BMPfilename, bmp_Default, strlen(bmp_Default)+1);
		//overlay_Info.BMPfilename = "/etc/xfinity_logo.bmp";
	}
	printf("Enter 1 to input alpha (Enter 0 to use Default value): ");
	scanf("%d",&alphaFlag);
	if( alphaFlag == 1 ) {
		printf("Enter alpha: ");
		scanf("%d",&overlay_Info.alpha);
	}
	else {
		overlay_Info.alpha = 150;
	}
	int ret = objConsumer.SetOverlay(&overlay_Info);

	if ( XSTREAMER_SUCCESS == ret ) {
		printf("\nOverlay set successful!\n");
	}
	else {
		printf("\nOverlay set failed!\n");
	}

	return ret;
}

/*
@desc       : Method to disable overlay to video stream
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_disable_overlay(){

	overlayStreamID streamId;
	overlayAreaID areaId;
	printf("\nEnter streamid(0-3): ");
	scanf("%d",&streamId);
	printf("\nEnter areaId (0-3): ");
	scanf("%d",&areaId);
	int ret = objConsumer.DisableOverlay(streamId, areaId);

	if (XSTREAMER_SUCCESS == ret ) {
		printf("Overlay disabled successful!\n");
	}
	else {
		printf("Overlay disabled failed!\n");
	}

	return ret;
}

/*
@desc       : Method to enable/disable dynamic loggin
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_dynamic_logging() {

	char strLoglevel[64] = {0};
	int enableLog = 0, loglevel = -1;
	int ret = -1;

	fflush(stdin);
	printf("\nEnter log level for module LOG.RDK.XSTREAM \nEnter 0 - DEBUG, 1 - ERROR, 2 - WARNING, 3 - INFO: ");
	scanf("%d", &loglevel);
	printf("\nEnter 0 to disable, any other key to enable logging : ");
	scanf("%d", &enableLog);

	if (loglevel < 0 && loglevel > 3)
	{
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) Dynamic Logging: Invalid loglevel\n", __FILE__, __LINE__ );
		return ret;
	}

	if(enableLog == 0) {
		if(loglevel == 0) {
			strcpy(strLoglevel, "~DEBUG");
		}
		else if(loglevel == 1) {
			strcpy(strLoglevel, "~ERROR");
		}
		else if(loglevel == 2) {
			strcpy(strLoglevel, "~WARNING");
		}
		else if(loglevel == 3) {
			strcpy(strLoglevel, "~INFO");
		}
	}
	else {
		if(loglevel == 0) {
			strcpy(strLoglevel, "DEBUG");
		}
		else if(loglevel == 1) {
			strcpy(strLoglevel, "ERROR");
		}
		else if(loglevel == 2) {
			strcpy(strLoglevel, "WARNING");
		}
		else if(loglevel == 3) {
			strcpy(strLoglevel, "INFO");
		}
	}

	ret = objConsumer.DynamicLogging("LOG.RDK.XSTREAM", strLoglevel);
	if (XSTREAMER_SUCCESS == ret ) {
		RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d): DynamicLogging successful\n",__FILE__, __LINE__ );
	}
	else {
		RDK_LOG( RDK_LOG_WARN, "LOG.RDK.XSTREAM","%s(%d): DynamicLogging failed\n",__FILE__, __LINE__ );
	}
	return ret;
}

/*
@desc       : Method to get zoom
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_get_zoom(){
	u16 buffer_id = 0;
	stream_hal_zoom_info p_zoom_info;
	memset(&p_zoom_info, 0, sizeof (stream_hal_zoom_info));

	printf("\nEnter buffer id (0-3) : ");
	scanf("%u", &buffer_id);
	printf("\nHere is the current zoom for buffer %u", buffer_id);
	int ret = objConsumer.GetZoom(buffer_id, &p_zoom_info);

	if ( XSTREAMER_SUCCESS == ret ){
		printf("\nwidth = %u", p_zoom_info.width );
		printf("\nheight = %u", p_zoom_info.height );
		printf("\nxOffset = %u", p_zoom_info.x );
		printf("\nyOffset = %u\n\n", p_zoom_info.y );
	}
	else {
		printf("\nGet Zoom failed!\n");
	}

	return ret;
}

/*
@desc       : Method to set zoom
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_zoom(){
	u16 buffer_id = 0;
	stream_hal_zoom_info p_zoom_info;
	memset(&p_zoom_info, 0, sizeof (stream_hal_zoom_info));

	printf("\nEnter buffer id (0-3) : ");
	scanf("%u", &buffer_id);

	printf("\nEnter width : ");
	scanf("%u", &p_zoom_info.width);
	printf("\nEnter height : ");
	scanf("%u", &p_zoom_info.height);
	printf("\nEnter xOffset : ");
	scanf("%u", &p_zoom_info.x);
	printf("\nEnter yOffset : ");
	scanf("%u", &p_zoom_info.y);
	int ret = objConsumer.SetZoom(buffer_id, p_zoom_info.width, p_zoom_info.height, p_zoom_info.x, p_zoom_info.y);

	if ( XSTREAMER_SUCCESS == ret ) {
		printf("\nSet zoom is called for buffer_id = %d, check if settings are applied by calling application with it's GET option\n", buffer_id);
	}
	else {
		printf("\nSet Zoom failed!\n");
	}

	return ret;
}

/*
@desc       : Method to set pan
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_set_pan(){
	u16 buffer_id = 0;
	int xShift = 0;
	int yShift = 0;

	printf("\nEnter buffer id (0-3) : ");
	scanf("%u", &buffer_id);
	printf("\nEnter xShift : ");
	scanf("%u", &xShift);
	printf("\nEnter yShift : ");
	scanf("%u", &yShift);

	int ret = objConsumer.SetPan(buffer_id, xShift, yShift);

	if ( XSTREAMER_SUCCESS == ret ) {
		printf("\nSet Pan is called for buffer_id = %d, check if settings are applied by calling application with the GET ZOOM option\n", buffer_id);
	}
	else {
		printf("\nSet Pan failed!\n");
	}

	return ret;
}

/*
@desc       : Method to reset zoom
@ret        : XSTREAMER_SUCCESS on success
            : XSTREAMER_FAILURE on failure
*/
int xStream_reset_zoom(){
	u16 buffer_id = 0;

	printf("\nEnter buffer id (0-3) : ");
	scanf("%u", &buffer_id);
	int ret = objConsumer.ResetZoom(buffer_id);

	if ( XSTREAMER_SUCCESS == ret ) {
		printf("\nReset Zoom is called for buffer_id = %d, check if settings are applied by calling application with the GET ZOOM option\n", buffer_id);
	}
	else {
		printf("\nReset Zoom failed!\n");
	}

	return ret;
}

/*
@desc       : Method to print test options
@ret        : XSTREAMER_SUCCESS on success
*/
int xStream_usage(){
	printf("\n 1 ~ 15");
	printf("\n 1 --> H264");
	printf("\n 2 --> YUV");
	printf("\n 3 --> AUDIO");
	printf("\n 4 --> GET STREAM CONFIG");
	printf("\n 5 --> SET STREAM CONFIG");
	printf("\n 6 --> GET AUDIO STREAM CONFIG");
	printf("\n 7 --> SET AUDIO STREAM CONFIG");
	printf("\n 8 --> SET STREAM FPS");
	printf("\n 9 --> SET STREAM GOP");
	printf("\n10 --> GET XSTREAM BITRATE CONFIG");
	printf("\n11 --> SET XSTREAM BITRATE CONFIG");
	printf("\n12 --> GET SOURCE BUFFER RESOLUTION");
	printf("\n13 --> GET STREAM BITRATE");
	printf("\n14 --> SET STREAM BITRATE");
	printf("\n15 --> SET OVERLAY");
	printf("\n16 --> DISABLE OVERLAY");
	printf("\n17 --> DYNAMIC LOGGING");
	printf("\n18 --> GET ZOOM");
	printf("\n19 --> SET ZOOM");
	printf("\n20 --> SET PAN");
	printf("\n21 --> RESET ZOOM\n");
	return XSTREAMER_SUCCESS;
}

int main(int argc, char **argv) {

	rdk_logger_init("/etc/debug.ini");
	char help[] = "--help";
	if(argc == 2) {
		if( strcmp(argv[1],help) == 0) {
			xStream_usage();
		}
		else {
			int test_choice = atoi( argv[1] );
			switch( test_choice ) {
				case 1:
					xStream_test_H264();
					break;
				case 2:
					xstream_test_YUV();
					break;
				case 3:
					xstream_test_Audio();
					break;
				case 4:
					xStream_get_stream_config();
					break;
				case 5:
					xStream_set_stream_config();
					break;
				case 6:
					xStream_get_audio_stream_config();
					break;
				case 7:
					xStream_set_audio_stream_config();
					break;
				case 8:
					xStream_set_stream_FPS();
					break;
				case 9:
					xStream_set_stream_GOP();
					break;
				case 10:
					xStream_get_stream_bitrate_config();
					break;
				case 11:
					xStream_set_stream_bitrate_config();
					break;
				case 12:
					xStream_get_source_buffer_resolution();
					break;
				case 13:
					xStream_get_stream_bitrate();
					break;
				case 14:
					xStream_set_stream_bitrate();
					break;
				case 15:
					xStream_set_overlay();
					break;
				case 16:
					xStream_disable_overlay();
					break;
				case 17:
					xStream_dynamic_logging();
					break;
				case 18:
					xStream_get_zoom();
					break;
				case 19:
					xStream_set_zoom();
					break;
				case 20:
					xStream_set_pan();
					break;
				case 21:
					xStream_reset_zoom();
					break;
				default:
					RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :xStream test app: Please enter a valid option\n", __FILE__, __LINE__ );
					xStream_usage();
					break;
			}
		}
	}
	else {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM","%s(%d) :xStream test app: Only one command line argument is allowed\n", __FILE__, __LINE__ );
		xStream_usage();
	}

	return 0;
}


