/**
 * @file    encoder.h
 * @brief   TIM8 正交编码器计数驱动接口。
 */

#ifndef ENCODER_H
#define ENCODER_H

#include "stm32f1xx_hal.h"
#include <stdint.h>

/**
 * @brief  清零 TIM8 硬件计数器及内部 32 位软件累计位置。
 */
void encoder_reset(void);

/**
 * @brief  清零计数并启动 TIM8 硬件正交编码器模式（仅在初始化阶段调用）。
 * @retval HAL_StatusTypeDef HAL 编码器启动状态。
 */
HAL_StatusTypeDef encoder_start(void);

/**
 * @brief  读取 32 位扩展累计脉冲计数值（处理 16 位硬件回卷）。
 * @retval int32_t 累计计数值。
 */
int32_t encoder_read_count(void);

#endif  /* ENCODER_H */
