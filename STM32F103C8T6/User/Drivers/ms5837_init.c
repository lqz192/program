/**
 * @file    ms5837_init.c
 * @brief   MS5837-02BA 非阻塞复位、PROM 读取与 CRC4 初始化状态机实现。
 */

#include "ms5837_internal.h"
#include "ms5837_bus.h"
#include "ms5837_calc.h"

#define MS5837_RESET_WAIT_MS    10U  // 复位后等待 PROM 装载的时间，单位 ms。

typedef enum
{
    ms5837_init_idle = 0,   // 空闲态，下次轮询下发复位命令。
    ms5837_init_wait_reset  // 等待 10 ms PROM 装载期。
} ms5837_init_state;

static uint16_t calibration[8];                         // PROM 0~6 校准字及 CRC 计算用补零字。
static ms5837_init_state init_state = ms5837_init_idle;
static uint32_t init_start_ms;                          // 复位命令发出的毫秒时刻。

const uint16_t *ms5837_calibration_data(void)
{
    return calibration;
}

void ms5837_reset_state(void)
{
    init_state = ms5837_init_idle;
    ms5837_conv_reset();
}

ms5837_status ms5837_init_poll(I2C_HandleTypeDef *bus)
{
    uint32_t now_ms = HAL_GetTick();

    switch (init_state)
    {
    case ms5837_init_idle:
        if (!ms5837_bus_send_reset(bus))
        {
            return ms5837_io_error;
        }
        init_start_ms = HAL_GetTick();  // 命令实际发完后再计时，防总线事务吃掉等待窗口。
        init_state = ms5837_init_wait_reset;
        return ms5837_pending;

    case ms5837_init_wait_reset:
        if (now_ms - init_start_ms < MS5837_RESET_WAIT_MS)
        {
            return ms5837_pending;
        }
        init_state = ms5837_init_idle;
        ms5837_conv_reset();
        if (!ms5837_bus_read_prom(bus, calibration) || !ms5837_prom_valid(calibration))
        {
            return ms5837_io_error;
        }
        return ms5837_ok;
    }

    init_state = ms5837_init_idle;
    return ms5837_io_error;
}
