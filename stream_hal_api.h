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

#ifndef _STREAM_HAL_API_H_
#define _STREAM_HAL_API_H_

#include "iav_ioctl.h"
#include <stdbool.h>

typedef unsigned char           u8;     /**< UNSIGNED  8-bit data type */
typedef unsigned short          u16;     /**< UNSIGNED 16-bit data type */
typedef unsigned int            u32;     /**< UNSIGNED 32-bit data type */
typedef unsigned long long      u64;     /**< UNSIGNED 64-bit data type */
typedef signed char             s8;    /**<   SIGNED  8-bit data type */
typedef signed short            s16;    /**<   SIGNED 16-bit data type */
typedef signed int              s32;    /**<   SIGNED 32-bit data type */
typedef signed long long        s64;    /**<   SIGNED 64-bit data type */

#ifdef S2L35M
#define STREAM_HAL_STREAM_NUM_MAX        2
#define STREAM_HAL_SRC_BUFFER_NUM_MAX    3
#else
#define STREAM_HAL_STREAM_NUM_MAX        4
#define STREAM_HAL_SRC_BUFFER_NUM_MAX    4
#endif

#ifdef S5L
#define STREAM_HAL_RAW_WIDTH_MAX         1600
#define STREAM_HAL_RAW_HEIGHT_MAX        1200
#else
#define STREAM_HAL_RAW_WIDTH_MAX         1920
#define STREAM_HAL_RAW_HEIGHT_MAX        1080
#endif

#define STREAM_HAL_RAW_TYPE_YUV          0
#define STREAM_HAL_RAW_TYPE_ME           1
#define STREAM_HAL_FILENAME_LEN          256

/***********************OVERLAY SPECIFIC******************************/
/* Stream ID for Overlay */
typedef enum stream_hal_overlay_streamID
{
    STREAM_HAL_STREAM_1 = 0,
    STREAM_HAL_STREAM_2 = 1,
    STREAM_HAL_STREAM_3 = 2,
    STREAM_HAL_STREAM_4 = 3,
    STREAM_HAL_MAX_STREAM_NUM = 4
} stream_hal_overlay_streamID;

/* Area ID for Overlay */
typedef enum stream_hal_overlay_areaID
{
    STREAM_HAL_AREA_1 = 0,
    STREAM_HAL_AREA_2 = 1,
    STREAM_HAL_AREA_3 = 2,
    STREAM_HAL_AREA_4 = 3,
    STREAM_HAL_MAX_AREA_NUM = 4
} stream_hal_overlay_areaID;

/* Info about overlay */
typedef struct stream_hal_overlay_info
{
    stream_hal_overlay_streamID streamID;
    stream_hal_overlay_areaID areaID;
    int x;
    int y;
    char BMPfilename[1024];
    int alpha;
} stream_hal_overlay_info;

/***********************OVERLAY SPECIFIC******************************/
/**********************LENS DESTORTION CONTROL***********************/
#if defined(S5L) || defined(S3L) || defined(S2L35M)
typedef struct stream_hal_ldc_param
{
    u32 warp_mode;
    u32 max_fov;
    u32 max_radius;
    u32 hor_panor_range;
#ifndef S2L35M
    u32 ver_panor_range;
#endif
#if 0
    u32 projection_mode : 0;
    u32 pitch : 0;
    u32 yaw : 0;
    u32 roi_x : 0;
    u32 roi_y : 0;
    u32 lens_enter_in_max_input_x : 0
    u32 lens_enter_in_max_input_y : 0
#endif
} stream_hal_ldc_param;

#endif
/*********************************************************************/
/* Error codes */
typedef enum _streamHalErr_t
{
    STREAM_HAL_FAILURE = -1,
    STREAM_HAL_SUCCESS = 0,
    STREAM_HAL_FRAME_NOT_READY=1,
    STREAM_HAL_INVALID_PARAM,
    STREAM_HAL_OPERATION_NOT_SUPPORTED,
    STREAM_HAL_UNKNOWN,
} streamHalErr_t;

/* profile */
enum
{
    STREAM_HAL_IMG_BL_PROFILE,    // baseline profile
    STREAM_HAL_IMG_ML_PROFILE,    // main profile
    STREAM_HAL_IMG_HL_PROFILE,    // high profile
};

/** @brief Stream HAL buffers */
enum {
    MAIN_BUFFER = 0,
    SECOND_BUFFER,
    THIRD_BUFFER,
    FOURTH_BUFFER,
    LAST_BUFFER = FOURTH_BUFFER,
};

/**
 * @struct stream_hal_vin_param
 * @brief Structure to define video input parameters.
 */
typedef struct stream_hal_vin_param
{
    u32 vsrc_id;
    u32 vin_mode;
    u32 hdr_mode;
    u32 vin_fps;
    u32 flip;
    u32 mirror;
    u32 bayer_pattern;
} stream_hal_vin_param;

typedef struct stream_hal_system_resource_limit
{
    u8 encode_mode;
    u8 max_num_encode;
    u8 max_num_cap_sources;
    u8 exposure_num;
    struct iav_window buf_max_size[STREAM_HAL_SRC_BUFFER_NUM_MAX];
    struct iav_window stream_max_size[STREAM_HAL_STREAM_NUM_MAX];
    u8 stream_max_M[STREAM_HAL_STREAM_NUM_MAX];
    u8 stream_max_N[STREAM_HAL_STREAM_NUM_MAX];
    u8 lens_warp_enable;
    #ifdef S5L
    u8 large_downscale_enable;
    u8 enc_dummy_latency;
    #else
    u8 large_downscale;
    u16 enc_dummy_latency;
    #endif
    u32 stream_dummy_latency_flag;
    u16 max_padding_width;
    s8 extra_dram_buf[STREAM_HAL_SRC_BUFFER_NUM_MAX];
    u8 stream_codec_enable[STREAM_HAL_STREAM_NUM_MAX];
} stream_hal_system_resource_limit;

typedef struct stream_hal_source_buffer_setup
{
    struct iav_window size[STREAM_HAL_SRC_BUFFER_NUM_MAX];
    struct iav_rect input[STREAM_HAL_SRC_BUFFER_NUM_MAX];
    enum iav_srcbuf_type type[STREAM_HAL_SRC_BUFFER_NUM_MAX];
} stream_hal_source_buffer_setup;

typedef struct stream_hal_encoder_param
{
    enum iav_stream_type type;
    enum iav_srcbuf_id buf_id;
    struct iav_rect enc_win;

    u32 gop_structure : 8;
    u32 M : 8;
    u32 N : 16;
    u32 idr_interval : 8;
    u32 profile : 8;
    s32 deblocking_filter_alpha : 4;
    s32 deblocking_filter_beta : 4;
    u32 deblocking_filter_enable : 2;
    u32 wp_mode : 2;
    u32 mv_threshold : 1;
    u32 dblk_custom_flag : 1;
    u32 long_start_code : 1;
    u32 reserved : 1;
    u32 QLevel;
} stream_hal_encoder_param;

typedef struct  __attribute__((__packed__)) stream_hal_bitrate_config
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
/*
#ifdef S5L
    u8 skip_flag_mode;
#endif
*/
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
} stream_hal_bitrate_config;

typedef struct __attribute__((__packed__)) stream_hal_frame_info
{
    s16 stream_id;                    // -1~3, -1 means read all stream frames
    u16 stream_type;                // refer to enum iav_stream_type
    u32 pic_type;                    // refer to enum iav_pic_type
    u8 *frame_ptr;                    // the frame buffer pointer
    u32 frame_num;
    u32 frame_size;
    u32 jpeg_quality;
    u32 width;
    u32 height;
    u32 frame_timestamp;            // Frame timestamp, in milliseconds
    u64 arm_pts;
    u64 dsp_pts;
} stream_hal_frame_info;

typedef struct stream_hal_raw_info
{
    u8 *y_addr;                    // YUV420: Must allocate buffer with size width * height
    u8 *uv_addr;                    // YUV420: Must allocate buffer with size width * height / 2
    u32 width;
    u32 height;
    u32 pitch;
    u32 seq_num;
    u32 format;                    // only for YUV frame
    u32 flag;                    // VCA buffer flag
    u64 dsp_pts;
    u64 mono_pts;
} stream_hal_raw_info;

typedef struct __attribute__((__packed__)) stream_hal_stream_config
{
    u16 stream_type;    // 1=H264, 2=MJPEG
    u32 width;            // unit is pixel
    u32 height;            // unit is pixel
    u32 frame_rate;        // 1~30
    u32 gov_length;        // 2~150
    u32 profile;        // 66=Baseline 77=Main 100=High
    u32 quality_type;    // 0=Constant bit rate(default) 1=Fix quality, variable bit rate 2=ABR
    u32 quality_level;    // 1=Very low 2=Low 3=Normal 4=High 5=Very high
    u32 bit_rate;        // unit is Kbps (64,128,256,384,512,768,1000,2000)
    int map_buffer_id;    //0->main_buffer,1->second_buffer,2->third_buffer,3->forth_buffer
} stream_hal_stream_config;

typedef struct  __attribute__((__packed__)) stream_hal_audio_config
{
    u16 audio_enable_flag; // 0= Disable, 1= Enable Audio
    u16 stream_type;       // 1= G.711, 2=G.726, 3=LPCM, 5=AAC
    u32 sample_rate;       //Audio sample rate e.g:Supported rates - 8000 and 16000
} stream_hal_audio_config;

typedef struct stream_hal_YUV_buffer_info
{
    u32 buffer_width;
    u32 buffer_height;
    u32 buffer_type;
} stream_hal_YUV_buffer_info;

/**
* @struct stream_hal_zoom_info
* @brief Structure to store zoom information
*/
typedef struct stream_hal_zoom_info
{
    int x; //x offset of window
    int y; // y offset of window
    int width; // width of window
    int height; // height of window
} stream_hal_zoom_info;

/**
 * @brief Retrieve the current value of the hardware (HW) timer.
 * 
 * This function provides access to the current value of the system's
 * hardware timer. The returned value is typically used for tasks requiring
 * precise time measurements.
 * 
 * @return The current value of the HW timer in milliseconds.
 */
unsigned long stream_hal_get_msec(void);

/*
@desc       : API to initialize DSP
            * Init hw timer
            * Open the device iav
            * Init VIN
            * Setup system resource limitation
            * Set source buffer size
@param      : The stucture of vin parameter
            : The stucture of system reosurce limitation
@ret        :  0: STREAM_HAL_SUCCESS
            : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_dsp_init(stream_hal_vin_param *p_vin_param, stream_hal_system_resource_limit *p_resource_limit, stream_hal_source_buffer_setup *p_source_buffer_setup);

/*
@desc        : API to cleanup and close all the initialized DSP resources.
@param       : void
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_dsp_close();

/*
@desc        : API to get source buffer
@param(out)  : The stucture of source buffer setup
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_get_source_buffer(stream_hal_source_buffer_setup *p_source_buffer_setup);

/*
@desc        : API to get the encode parameters of the specific video stream profile
@param       : Flag used to identify video stream profile, valid range is 0~3
@param(out)  : The encode parameters of the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_get_encoder_param(int stream_id, stream_hal_encoder_param *p_encoder_param);

/*
@desc        : API to set the encode parameters of the specific video stream profile
@param       : Flag used to identify video stream profile, valid range is 0~3
             : Encode parameters to be set to the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_encoder_param(int stream_id, stream_hal_encoder_param *p_encoder_param);

#if defined(S5L) || defined(S3L) || defined(S2L35M)
/*
@desc           : API for lens distortion control 
@param          :  iv handle
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/

streamHalErr_t  stream_hal_set_ldc_param(stream_hal_ldc_param *p_ldc_param);
#endif

/*
@desc           : API to start encode of a stream
@param          : streamId(1 << 0) for the main stream (1 << 1) for the second stream (1 << 2) for the third stream
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t  stream_hal_start_stream_encode(u32 streamid);

/*
@desc           : API to stop encode of a stream.this function will get encode state, if it's encoding, then stop it, otherwise, return 0 and do nothing
@param          : streamId(1 << 0) for the main stream (1 << 1) for the second stream (1 << 2) for the third stream
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t  stream_hal_stop_stream_encode(u32 streamid);

#ifdef S5L
/*
@desc           : API to abort encode of a stream.
@param          : streamId(1 << 0) for the main stream (1 << 1) for the second stream (1 << 2) for the third stream
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/

streamHalErr_t stream_hal_abort_stream_encode(u32 streamid);
#endif

/*
@desc        : API to start encode
@param       : void
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_start_encode();

/*
@desc        : API to stop encode
@param       : void
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_stop_encode();

/*
@desc             : API to read video frames
@param(in/out)    : stream_id used to identify stream need to read. Structure to save the frame information
@ret              :  0: STREAM_HAL_SUCCESS
                  : -1: STREAM_HAL_FAILURE
                  :  1: STREAM_FRAME_NOT_READY
*/
streamHalErr_t stream_hal_read_frame(stream_hal_frame_info *p_frame_info);

/*
@desc        : API to initialize the resource before read YUV/ME video frames
@param       : source buffer_id
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_raw_init(u16 buffer_id, bool bypass_gdmacopy);

/*
@desc        : API to close the interface used to read YUV/ME video frames
@param       : void
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_raw_close(void);

/*
@desc        : API to read raw video frames
@param       : Flag used to identify source buffer
             : Flag used to identify data type, STREAM_HAL_RAW_TYPE_YUV: YUV data, STREAM_HAL_RAW_TYPE_ME: ME data
@param(out)  : structure to save the raw video frame information
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
             :  1: STREAM_FRAME_NOT_READY
*/
streamHalErr_t stream_hal_read_raw_frame(int buffer_id, int data_type, stream_hal_raw_info *p_raw_info, bool bypass_gdmacopy);

/*
@desc        : API to get the bitrate configuration of the specific video stream profile
@param       : Flag used to identify video stream profile, valid range is 0~3
@param(out)  : The bitrate configuration of the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_get_bitrate_config(int stream_id, stream_hal_bitrate_config *p_bitrate_config);

/*
@desc        : API to set the bitrate configuration of the specific video stream profile
@param       : Flag used to identify video stream profile, valid range is 0~3
             : Bitrate configuration to be set to the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_bitrate_config(int stream_id, stream_hal_bitrate_config *p_bitrate_config);

/*
@desc        : API to adjust the GOP of the specific video stream profile
@param       : Flag used to identify video stream profile, valid range is 0~3
             : GOP to be set to the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_gop(int stream_id, u32 gop);

#if defined(S5L)
/*
@desc           : API to adjust the dummy latency of the specific video stream profile
@param          : Flag used to identify video stream profile, valid range is 0~3
                : stream_dummy_latency to be set to the video stream profile
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_dummy_latency(int stream_id, u32 stream_dummy_latency);
#endif
/*
@desc        : API to adjust the fps of the specific video stream profile
@param       : Flag used to identify video stream profile, valid range is 0~3
             : Frame rate to be set to the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_fps(int stream_id, u32 fps);

/*
@desc        : API to force keyframe of the specific video stream profile
@param       : Flag used to identify video stream profile, valid range is 0~3
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_force_key_frame(int stream_id);

/*
@desc        : API to check if the stream is in encoding state or not
@param       : Flag used to identify video stream profile, valid range is 0~3
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_check_stream_state( int stream_id );

/*
@desc        : API to read the specified stream config
@param       : Flag used to identify video stream profile, valid range is 0~3
             : Configuration of the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_get_stream_config(int stream_id, stream_hal_stream_config* p_stream_config);

/*
@desc        : API to set the stream config of specified stream id
@param       : Flag used to identify video stream profile, valid range is 0~3
             : Configuration of the video stream profile
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_stream_config(int stream_id, stream_hal_stream_config* p_stream_config);

/*
@desc        : API to set source buffer
             : The buffer id
@param(out)  : The stucture of source buffer setup
@ret         :  0: STREAM_HAL_SUCCESS
             : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_source_buffer(int buffer_id, stream_hal_source_buffer_setup *p_source_buffer_setup);

/*
@desc           : API to get the camera device handler
                : Nil
@param(out)     : Nil
@ret            : Camera handler
*/
int stream_hal_get_camera_handler();

/*
@desc           : API to map overlay buffer to the process
                : Nil
@param(out)     : Nil
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_init_overlay(void);

/*
@desc           : API to set overlay information
                : info overlay information
@param(out)     : Nil
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_set_overlay(stream_hal_overlay_info* info);

/*
@desc           : API to disable overlay
                : stream ID
                : area ID
@param(out)     : Nil
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_disable_overlay(stream_hal_overlay_streamID streamID, stream_hal_overlay_areaID areaID);

/*
@desc           : API to check the IAV state
@param          : void
@ret            :  0: STREAM_HAL_SUCCESS
                : -1: STREAM_HAL_FAILURE
*/
streamHalErr_t stream_hal_check_iav_state();

/**
* @brief   API to adjust the zoom of the corresponding buffer
*
* @param[in] buf_id     Flag used to identify video buffer profile
* @param[in] width      Width of zoom window
* @param[in] height     Height of zoom window
* @param[in] x          Horizontal offset of zoom window
* @param[in] y          Vertical offset of zoom window
*
* @return STREAM_HAL_SUCCESS if successfully set zoom
*         STREAM_HAL_FAILURE otherwise
*/
streamHalErr_t stream_hal_set_zoom(int buf_id, int width, int height, int x, int y);

/**
* @brief        API to get the zoom of the corresponding buffer
*
* @param[in]    buf_id Flag used to identify video stream profile, valid range is 0~3
* @param[out]   p_stream_zoom Struct to store window zoom
*
* @return STREAM_HAL_SUCCESS if successfully get zoom
*         STREAM_HAL_FAILURE otherwise
*/
streamHalErr_t stream_hal_get_zoom(int buf_id, stream_hal_zoom_info *p_stream_zoom);

#endif /* #ifndef _STREAM_HAL_API_H_ */
