/**
 * @file    app_tof.c
 * @brief   VL53L0X 激光测距周期轮询、超时判错与第二槽位发布实现。
 */

#include "app_tof.h"
#include "app_encoder.h"
#include "app_node_link.h"
#include "app_tof_internal.h"
#include "stm32f1xx_hal.h"
#include "tof.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TOF_POLL_MS         20U     // 查询测距结果的轮询周期，单位 ms。
#define TOF_RESULT_TMO_MS   500U    // 持续未产生新测距结果判定超时的阈值，单位 ms。

static uint32_t last_poll_ms;
static uint32_t last_result_ms;

void app_tof_service_bg(void)
{
    // 校准期间复用主循环的两项独立任务；两者均不访问测距 I2C 总线，也不重入 app_tof_run。
    app_node_link_run();
    app_encoder_run();
}

void app_tof_init(void)
{
    (void)app_tof_recovery_start(&last_poll_ms, &last_result_ms);
}

void app_tof_run(void)
{
    uint32_t now_ms = HAL_GetTick();

    if (app_tof_recovery_busy(now_ms, &last_poll_ms, &last_result_ms))
    {
        return;
    }

    if (now_ms - last_poll_ms < TOF_POLL_MS)
    {
        return;
    }

    last_poll_ms = now_ms;
    uint16_t distance_mm = 0U;

    switch (tof_poll(&distance_mm))
    {
    case tof_pending:
        if (now_ms - last_result_ms >= TOF_RESULT_TMO_MS)
        {
            app_tof_recovery_fail("TOF TIMEOUT");
        }
        break;

    case tof_valid:
        last_result_ms = now_ms;
        app_tof_recovery_clear_err_log();
        app_node_sample_publish(node_second, "TOF mm=%u", (unsigned)distance_mm);
        break;

    case tof_invalid:
        last_result_ms = now_ms;
        app_node_sample_clear(node_second, NULL);
        app_tof_recovery_log_invalid();
        break;

    case tof_io_error:
    default:
        app_tof_recovery_fail("TOF I2C_ERR");
        break;
    }
}
