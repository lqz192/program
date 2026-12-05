/**
 * @file    ms5837_bus.h
 * @brief   MS5837-02BA I2C 底层命令与原始数据读写接口。
 */

#ifndef MS5837_BUS_H
#define MS5837_BUS_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  向 MS5837 发送复位命令后立即返回（由上层非阻塞等待 PROM 装载完成）。
 */
bool ms5837_bus_send_reset(I2C_HandleTypeDef *bus);

/**
 * @brief  读取 PROM 0~6 校准字并将第 7 字清零供 CRC-4 校验使用。
 */
bool ms5837_bus_read_prom(I2C_HandleTypeDef *bus, uint16_t prom[8]);

/**
 * @brief  发起 OSR1024 压力 D1 转换。
 */
bool ms5837_bus_start_d1(I2C_HandleTypeDef *bus);

/**
 * @brief  发起 OSR1024 温度 D2 转换。
 */
bool ms5837_bus_start_d2(I2C_HandleTypeDef *bus);

/**
 * @brief  读取 24 位 ADC 转换结果（全零判为异常）。
 */
bool ms5837_bus_read_adc(I2C_HandleTypeDef *bus, uint32_t *result);

#endif  /* MS5837_BUS_H */
