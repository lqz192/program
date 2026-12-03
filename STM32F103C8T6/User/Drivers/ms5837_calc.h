/**
 * @file    ms5837_calc.h
 * @brief   MS5837-02BA PROM 校准校验与气压温度补偿纯算法接口。
 */

#ifndef MS5837_CALC_H
#define MS5837_CALC_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  校验 MS5837 PROM 校准系数数组是否非零且满足 CRC-4 校验。
 */
bool ms5837_prom_valid(const uint16_t prom[8]);

/**
 * @brief  按 MS5837-02BA 一阶与低温二阶补偿公式换算气压 (Pa) 与温度 (0.01 °C)。
 */
void ms5837_compensate(const uint16_t prom[8], uint32_t d1_raw, uint32_t d2_raw,
                       int32_t *pressure_pa, int32_t *temperature_centi);

#endif  /* MS5837_CALC_H */
