/**
 * @file    ms5837_calc.c
 * @brief   MS5837-02BA PROM 校准 CRC-4 校验与气压温度补偿算法实现。
 */

#include "ms5837_calc.h"

static uint8_t prom_crc4(const uint16_t *prom)
{
    uint16_t remainder = 0U;
    for (uint8_t index = 0U; index < 16U; ++index)
    {
        uint16_t word = prom[index / 2U];
        if (index < 2U)
        {
            word &= 0x0FFFU;  // 第 0 字高 4 位为原 CRC 字段，计算时置零。
        }
        if (index >= 14U)
        {
            word = 0U;  // 第 7 字按协议补零参与计算。
        }

        uint8_t byte = (uint8_t)((index % 2U == 0U) ? (word >> 8U) : (word & 0xFFU));
        remainder ^= byte;  // 按 MS5837 的 PROM CRC-4 算法将输入字节异或到余数低位。
        for (uint8_t bit = 8U; bit > 0U; --bit)
        {
            if ((remainder & 0x8000U) != 0U)
            {
                remainder = (uint16_t)((remainder << 1U) ^ 0x3000U);
            }
            else
            {
                remainder = (uint16_t)(remainder << 1U);
            }
        }
    }
    return (uint8_t)(remainder >> 12U);
}

bool ms5837_prom_valid(const uint16_t prom[8])
{
    uint16_t coefficient_or = 0U;
    for (uint8_t index = 1U; index <= 6U; ++index)
    {
        coefficient_or |= prom[index];
    }
    // 防止全零校准系数误通过 CRC4=0 校验。
    return coefficient_or != 0U && prom_crc4(prom) == (uint8_t)(prom[0] >> 12U);
}

void ms5837_compensate(const uint16_t prom[8], uint32_t d1_raw, uint32_t d2_raw,
                       int32_t *pressure_pa, int32_t *temperature_centi)
{
    // 以下一阶与二阶补偿公式仅适用于 MS5837-02BA。
    int64_t delta_t = (int64_t)d2_raw - (int64_t)prom[5] * 256LL;
    int64_t temperature = 2000LL + delta_t * prom[6] / 8388608LL;
    int64_t sensitivity = (int64_t)prom[1] * 65536LL + (int64_t)prom[3] * delta_t / 128LL;
    int64_t offset = (int64_t)prom[2] * 131072LL + (int64_t)prom[4] * delta_t / 64LL;

    if (temperature < 2000LL)  // 低于 20 °C 时启用低温二阶补偿。
    {
        int64_t temperature_delta = temperature - 2000LL;
        int64_t temperature_square = temperature_delta * temperature_delta;
        int64_t ti = 11LL * (delta_t * delta_t) / 34359738368LL;
        temperature -= ti;
        offset -= 31LL * temperature_square / 8LL;
        sensitivity -= 63LL * temperature_square / 32LL;
    }

    *pressure_pa = (int32_t)(((int64_t)d1_raw * sensitivity / 2097152LL - offset) / 32768LL);
    *temperature_centi = (int32_t)temperature;
}
