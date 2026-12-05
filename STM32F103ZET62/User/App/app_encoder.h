/**
 * @file    app_encoder.h
 * @brief   正交编码器周期采样与发布应用接口。
 */

#ifndef APP_ENCODER_H
#define APP_ENCODER_H

#include <stdbool.h>

/**
 * @brief  初始化 TIM8 编码器接口并记录基准时间。
 */
void app_encoder_init(void);

/**
 * @brief  主循环周期轮询编码器计数值并发布到第一槽位。
 */
void app_encoder_run(void);

/**
 * @brief  响应板间 CMD 控制命令（支持 "ZERO_ENC" 归零）。
 */
bool app_encoder_handle_cmd(const char *action);

#endif  /* APP_ENCODER_H */
