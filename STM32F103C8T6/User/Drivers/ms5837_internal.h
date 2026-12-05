/**
 * @file    ms5837_internal.h
 * @brief   MS5837-02BA 初始化状态机与周期采样状态机之间的内部接口。
 */

#ifndef MS5837_INTERNAL_H
#define MS5837_INTERNAL_H

#include "ms5837.h"

/**
 * @brief  复位周期采样 D1/D2 转换状态机。
 */
void ms5837_conv_reset(void);

/**
 * @brief  返回已装载的 PROM 校准数组只读指针（共 8 个字，供补偿模块使用）。
 */
const uint16_t *ms5837_calibration_data(void);

#endif  /* MS5837_INTERNAL_H */
