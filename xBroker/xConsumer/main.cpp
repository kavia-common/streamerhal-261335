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
int main( int argc, char *argv[] )
{
	FILE *fp = NULL;
	int frame_num = 0;
	int frameCount = 0;

	curlInfo p_CurlInfo;
	XStreamerConsumer objConsumer;
	frameInfoH264 *appFrameInfo;
	frameInfoYUV  *appYUVFrameInfo;
	s32 fd;

	stream_hal_stream_config strmconf;
	int write_bytes = 0;
	u16 keyvalue = 0; // default stream is 0
	u16 format = 1; //default format is H264
	int av_flag = 1;

	// Logger init
	rdk_logger_init("/etc/debug.ini");

	if ( argc < 3 ) {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
			"%s(%d) :xStream test app: Insufficient command line arguments... Hence capturing default H264 format from encoded stream 0...\n", __FILE__, __LINE__ );
	}

	keyvalue = atoi( argv[1] );
	format = atoi( argv[2] );
	av_flag = atoi( argv[3] );

	// RAW YUV
	if ( 0 == format ) {
		//p_CurlInfo = objConsumer.RAWInit(keyvalue);   //streamid: 0-3,format 0 -1
		if ( XSTREAMER_SUCCESS != objConsumer.RAWInit(keyvalue) ) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
				"%s(%d) :TestApp:: Invalid Sockfd\n", __FILE__, __LINE__ );
			return 0;
		}

		unlink("video_xstream_frame.YUV");
		fp = fopen( "video_xstream_frame.YUV", "wo+" );

		if ( NULL == fp ) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
				"%s(%d) :open video file error\n", __FILE__, __LINE__ );
		}

		appYUVFrameInfo = NULL;
		appYUVFrameInfo = objConsumer.GetRAWFrameContainer();
		if(NULL == appYUVFrameInfo) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) Error in receiving the RAW frame container\n", __FILE__, __LINE__ );
			return -1;
		}

		RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM", "%s(%d) :Start capturing raw frames from %d buffer\n", __FILE__, __LINE__, keyvalue+1);

		while ( 1 )
		{
			if ( XSTREAMER_SUCCESS == objConsumer.ReadRAWFrame( keyvalue, format, appYUVFrameInfo ) ) {
				RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) xStream TestApp: width %ld heigt %ld pitch %ld seq_num %ld format %ld flag %ld dsp_pts %lld mono_pts %lld \n",
					__FILE__, __LINE__, appYUVFrameInfo->width, appYUVFrameInfo->height, appYUVFrameInfo->pitch,
					appYUVFrameInfo->seq_num, appYUVFrameInfo->format, appYUVFrameInfo->flag, appYUVFrameInfo->dsp_pts,
					appYUVFrameInfo->mono_pts);
				if ( NULL != fp ) {
					write_bytes = fwrite( appYUVFrameInfo->y_addr,
						appYUVFrameInfo->width * appYUVFrameInfo->height, 1, fp );
					write_bytes = fwrite( appYUVFrameInfo->uv_addr,
						appYUVFrameInfo->width * appYUVFrameInfo->height / 2, 1, fp );
					frame_num++;
					if ( 50 == frame_num ) {
						break;
					}
				}
			}
		} //End - while

		if ( fp ) {
			fclose( fp );
		}

		//Close connection
		RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM",
			"%s(%d) : Streaming completed\n", __FILE__, __LINE__ );
		if ( XSTREAMER_SUCCESS != objConsumer.RAWClose( ) ) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
				"%s(%d) : Failed to release the resources\n", __FILE__, __LINE__ );
			return 0;
		}
	}
	// H264
	else if ( 1 == format ) {
		fd = objConsumer.StreamInit( keyvalue, format, av_flag );   //streamid: 0-3,format 0 -1
		if ( fd < 0 ) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
				"%s(%d) :TestApp:: Invalid fd\n", __FILE__, __LINE__ );
			return 0;
		}

		unlink("/opt/video_xstream_frame.H264");
		fp = fopen( "/opt/video_xstream_frame.H264", "wo+" );
		if ( NULL == fp ) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
				"%s(%d) :open video file open error\n", __FILE__, __LINE__ );
		}

		//For audio data
		FILE* audiofile;
		unlink("/opt/aac_test.aac");
		unlink("/opt/pcm_test.pcm");

		if( 1 == ((keyvalue & 0xF0) >> 0x04)) { //AAC
			audiofile = fopen( "/opt/aac_test.aac", "wb");
		}
		else { //PCM
			audiofile = fopen( "/opt/pcm_test.pcm", "wb");
		}

		appFrameInfo = NULL;
		appFrameInfo = objConsumer.GetH264FrameContainer();
		if(NULL == appFrameInfo) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM", "%s(%d) Error in receiving the h264 frame container\n", __FILE__, __LINE__ );
			return -1;
		}

		while ( 1 )
		{
			xstreamerErr_t ret = objConsumer.ReadFrame( keyvalue, format, appFrameInfo );
			if ( XSTREAMER_FRAME_NOT_READY == ret ) {
				/*RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Frame not ready, try again..!\n",
					__FILE__, __LINE__ );*/
			}
			else if (XSTREAMER_SUCCESS == ret) {
				if( (3 == appFrameInfo->stream_type) ||(10 == appFrameInfo->stream_type)){
					RDK_LOG( RDK_LOG_DEBUG, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Reading audio frame!\n",
					__FILE__, __LINE__ );

					if(!audiofile)
					{
						return XSTREAMER_FAILURE;
					}
					// RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) : Frame Number : %d\n",__FILE__, __LINE__, appFrameInfo->frame_num );
					fwrite(appFrameInfo->frame_ptr, sizeof(uint8_t), appFrameInfo->frame_size, audiofile);

					RDK_LOG(RDK_LOG_INFO,"LOG.RDK.XSTREAM","%s(%d) :xStream AUDIO timestamp:%lu streamid %d stream_type %d pic_type %ld frame_num %ld frame_size %ld width %ld height %ld arm_pts %lld dsp_pts %lld \n", __FILE__, __LINE__, appFrameInfo->frame_timestamp, appFrameInfo->stream_id, appFrameInfo->stream_type, appFrameInfo->pic_type, appFrameInfo->frame_num, appFrameInfo->frame_size, appFrameInfo->width, appFrameInfo->height, appFrameInfo->arm_pts, appFrameInfo->dsp_pts );

					frameCount++;
					if( 500 == frameCount ){
						if ( NULL != audiofile ){
							fclose( audiofile );
							audiofile = NULL;
						}
						RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Successfully wrote %d frame Chunk!!!\n", __FILE__, __LINE__, frameCount );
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
                    if ( 500 == frame_num ) {
                        RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM","%s(%d) :TestApp:: Successfully wrote %d Video frames!!!\n", __FILE__, __LINE__, frame_num );
                        break;
                    }
                }// End - else
			}// End - outer else

		}// End - while

		if ( NULL != fp ) {
			fclose( fp );
			fp = NULL;
		}

		//Close connection
		RDK_LOG( RDK_LOG_INFO, "LOG.RDK.XSTREAM", "%s(%d) : Streaming completed\n", __FILE__, __LINE__ );

		if ( XSTREAMER_SUCCESS != objConsumer.StreamClose(fd) ) {
			RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
				"%s(%d) : Failed to release the resources\n", __FILE__, __LINE__ );
			return -1;
		}
		//sleep(1);
	}
	else {
		RDK_LOG( RDK_LOG_ERROR, "LOG.RDK.XSTREAM",
			"%s(%d) : Invalid format:%d\n", __FILE__, __LINE__, format );
	}

	return 0;
}
