/**
 ****************************************************************************************************
 * @file        app.h
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2025-01-13
 * @brief       app.h文件
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 * @attention
 * 
 * 实验平台:正点原子 N647开发板
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 * 
 ****************************************************************************************************
 */

#ifndef __APP_H
#define __APP_H

#include "stm32n6xx_hal.h"

extern volatile int32_t g_991_app_state;
extern volatile uint32_t g_991_user1_button_state;
extern volatile int32_t g_991_enroll_state;
extern volatile uint32_t g_991_enroll_sample_count;
extern volatile uint32_t g_991_enroll_capture_pending;
extern volatile float g_991_recognition_similarity;
extern volatile int32_t g_991_recognition_state;
extern float g_991_enroll_embedding[];

void app_run(void);
void app_dcmipp_pipe_vsync_cb(void);
void app_dcmipp_pipe_frame_cb(void);

#endif
