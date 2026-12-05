/**
 * @file    ms5837.h
 * @brief   MS5837-02BA 水压温度传感器非阻塞初始化与采样驱动接口。
 */

#ifndef MS5837_H
#define MS5837_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  MS5837-02BA 非阻塞轮询状态。
 * @note   驱动内一阶/二阶补偿公式仅适用于 MS5837-02BA 型号，不适用于 30BA。
 */
typedef enum
{
    ms5837_ok = 0,    // 初始化完成，或本轮 D1/D2 转换与补偿计算已完成，输出有效。
    ms5837_pending,   // 复位等待或 ADC 转换仍在进行中，需后续继续轮询。
    ms5837_io_error   // I2C 通信、PROM CRC4 校验或 ADC 读数异常。
} ms5837_status;

/**
 * @brief  复位驱动内部初始化与采样状态机。
 */
void ms5837_reset_state(void);

/**
 * @brief  推进 MS5837-02BA 非阻塞初始化状态机（复位 -> 等待 10 ms -> 读 PROM 并校验 CRC4）。
 * @param  bus HAL I2C 总线句柄指针。
 * @retval ms5837_status 初始化进度或结果状态。
 */
ms5837_status ms5837_init_poll(I2C_HandleTypeDef *bus);

/**
 * @brief  推进 MS5837-02BA 非阻塞采样状态机，完成后输出气压与温度。
 * @param  bus               HAL I2C 总线句柄指针。
 * @param  pressure_pa       输出绝对气压，单位 Pa。
 * @param  temperature_centi 输出温度，单位 0.01 °C。
 * @retval ms5837_status     当前轮询状态。
 */
ms5837_status ms5837_poll(I2C_HandleTypeDef *bus,
                          int32_t *pressure_pa, int32_t *temperature_centi);

#endif  /* MS5837_H */
