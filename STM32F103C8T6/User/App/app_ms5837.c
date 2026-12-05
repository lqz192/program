/**
 * @file    app_ms5837.c
 * @brief   MS5837-02BA 周期采样调度与节点第二槽发布应用实现。
 */

#include "app_ms5837.h"
#include "app_ms5837_internal.h"
#include "app_node_link.h"
#include "i2c.h"
#include "ms5837.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MS5837_SAMPLE_MS    200U    // 正常采样周期，单位 ms。

static bool sampling;
static uint32_t last_sample_ms;

void app_ms5837_init(void)
{
    sampling = false;
    app_ms5837_recover_reset();
    last_sample_ms = HAL_GetTick();
}

void app_ms5837_run(void)
{
    uint32_t now_ms = HAL_GetTick();

    if (!app_ms5837_ensure_ready(now_ms))
    {
        last_sample_ms = HAL_GetTick();
        return;
    }

    if (!sampling)
    {
        if (now_ms - last_sample_ms < MS5837_SAMPLE_MS)
        {
            return;
        }
        last_sample_ms = now_ms;
        sampling = true;
    }

    int32_t pressure_pa = 0;
    int32_t temperature_centi = 0;
    ms5837_status status = ms5837_poll(&hi2c2, &pressure_pa, &temperature_centi);
    if (status == ms5837_pending)
    {
        return;  // ADC 转换等待期间让出主循环，保障串口应答实时性。
    }

    sampling = false;
    if (status != ms5837_ok)
    {
        app_ms5837_recover_on_read_err();
        return;
    }

    app_ms5837_recover_on_read_ok();
    app_node_sample_publish(node_second, "MS5837 p_pa=%ld t_centi=%ld",
                            (long)pressure_pa, (long)temperature_centi);
}
