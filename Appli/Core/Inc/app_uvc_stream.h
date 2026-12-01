/**
  ******************************************************************************
  * @file    app_uvc_stream.h
  * @brief   Experimental YUY2 UVC stream for the USB-C device connector.
  ******************************************************************************
  */

#ifndef APP_UVC_STREAM_H
#define APP_UVC_STREAM_H

#include <stdint.h>

extern volatile int32_t g_991_uvc_state;
extern volatile uint32_t g_991_uvc_stream_active;
extern volatile uint32_t g_991_uvc_frame_count;
extern volatile uint32_t g_991_uvc_drop_count;
extern volatile uint32_t g_991_uvc_encode_error_count;
extern volatile uint32_t g_991_uvc_last_frame_size;
extern volatile uint32_t g_991_uvc_last_encode_ms;
extern volatile uint32_t g_991_uvc_first_frame_nal_mask;
extern volatile uint32_t g_991_uvc_last_frame_nal_mask;
extern volatile uint32_t g_991_uvc_last_intra_nal_mask;
extern volatile uint32_t g_991_uvc_header_retry_count;
extern volatile int32_t g_991_uvc_record_state;
extern volatile uint32_t g_991_uvc_record_request_count;
extern volatile uint32_t g_991_uvc_record_frame_count;
extern volatile uint32_t g_991_uvc_record_remaining_ms;
extern volatile uint32_t g_991_uvc_active_count;
extern volatile uint32_t g_991_uvc_inactive_count;
extern volatile uint32_t g_uvcl_packet_submit_count;
extern volatile uint32_t g_uvcl_payload_done_count;

int32_t app_uvc_stream_start(void);
int32_t app_uvc_record_request(uint32_t duration_ms);

#endif
