/**
 * @file    ms5837.c
 * @brief   MS5837-02BA 水压温度传感器非阻塞状态机驱动实现。
 */

#include "ms5837.h"
#include "ms5837_bus.h"
#include "ms5837_calc.h"

#define MS5837_CONV_WAIT_MS     4U  // OSR1024 转换等待时间（含时基余量），单位 ms。

typedef enum
{
    ms5837_state_idle = 0,  // 空闲态，下次轮询立即发起 D1 转换。
    ms5837_state_wait_d1,   // 等待压力 D1 转换完成。
    ms5837_state_wait_d2    // 等待温度 D2 转换完成。
} ms5837_conv_state;

static uint16_t calibration[8];                         // PROM 0~6 校准字及 CRC 计算用补零字。
static ms5837_conv_state conv_state = ms5837_state_idle;
static uint32_t conv_start_ms;                          // 当前转换命令发出的毫秒时刻。
static uint32_t d1_raw;                                 // 暂存压力原始 24 位 ADC 值。

bool ms5837_init(I2C_HandleTypeDef *bus)
{
    conv_state = ms5837_state_idle;
    return ms5837_bus_reset(bus) &&
           ms5837_bus_read_prom(bus, calibration) &&
           ms5837_prom_valid(calibration);
}

ms5837_status ms5837_poll(I2C_HandleTypeDef *bus,
                          int32_t *pressure_pa, int32_t *temperature_centi)
{
    uint32_t now_ms = HAL_GetTick();

    switch (conv_state)
    {
    case ms5837_state_idle:
        if (!ms5837_bus_start_d1(bus))
        {
            return ms5837_io_error;
        }
        conv_start_ms = HAL_GetTick();  // 在 D1 命令实际发送完成后起算等待时间。
        conv_state = ms5837_state_wait_d1;
        return ms5837_pending;

    case ms5837_state_wait_d1:
        if (now_ms - conv_start_ms < MS5837_CONV_WAIT_MS)
        {
            return ms5837_pending;
        }
        if (!ms5837_bus_read_adc(bus, &d1_raw) || !ms5837_bus_start_d2(bus))
        {
            conv_state = ms5837_state_idle;
            return ms5837_io_error;
        }
        conv_start_ms = HAL_GetTick();  // 在 D2 命令实际发送完成后起算等待时间。
        conv_state = ms5837_state_wait_d2;
        return ms5837_pending;

    case ms5837_state_wait_d2:
    {
        if (now_ms - conv_start_ms < MS5837_CONV_WAIT_MS)
        {
            return ms5837_pending;
        }
        uint32_t d2_raw = 0U;
        conv_state = ms5837_state_idle;
        if (!ms5837_bus_read_adc(bus, &d2_raw))
        {
            return ms5837_io_error;
        }
        ms5837_compensate(calibration, d1_raw, d2_raw, pressure_pa, temperature_centi);
        return ms5837_ok;
    }
    }

    conv_state = ms5837_state_idle;
    return ms5837_io_error;
}
