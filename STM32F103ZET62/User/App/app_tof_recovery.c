/**
 * @file    app_tof_recovery.c
 * @brief   VL53L0X 非阻塞软复位、启动重试与 I2C2 总线自愈状态机实现。
 */

#include "app_tof_internal.h"
#include "app_node_link.h"
#include "debug_uart.h"
#include "i2c.h"
#include "i2c_bus.h"
#include "stm32f1xx_hal.h"
#include "tof.h"
#include <stddef.h>

#define TOF_RETRY_MS        1000U   // 启动或故障后重试前的等待周期，单位 ms。
#define TOF_RESET_HOLD_MS   5U      // 软件复位保持低电平时间，单位 ms。
#define TOF_BOOT_WAIT_MS    10U     // 释放复位后等待芯片启动就绪时间，单位 ms。
#define TOF_ERR_LOG_MS      1000U   // 重复错误/无效日志节流间隔，单位 ms。

typedef enum
{
    tof_state_retry_wait = 0,  // 等待 1000 ms 后尝试总线解锁并断言软复位。
    tof_state_reset_hold,      // 保持软复位 5 ms。
    tof_state_boot_wait,       // 释放软复位后等待 10 ms 芯片启动。
    tof_state_running          // 正常工作状态，交由轮询模块采样。
} tof_app_state;

static tof_app_state app_state = tof_state_retry_wait;
static uint32_t fsm_step_ms;
static uint32_t last_err_log_ms;
static bool err_logged;

/**
 * @brief  尝试校准并启动 VL53L0X；成功切入运行态，失败转入重试退避。
 */
static bool try_start_sensor(uint32_t *step_ms_out, uint32_t *result_ms_out)
{
    if (!tof_start(app_tof_service_bg))
    {
        app_tof_recovery_fail("TOF START_ERR");
        return false;
    }

    uint32_t tick_ms = HAL_GetTick();
    if (step_ms_out != NULL)
    {
        *step_ms_out = tick_ms;
    }
    if (result_ms_out != NULL)
    {
        *result_ms_out = tick_ms;
    }
    err_logged = false;
    app_state = tof_state_running;
    send_line("TOF READY");
    return true;
}

void app_tof_recovery_fail(const char *err_line)
{
    app_state = tof_state_retry_wait;
    fsm_step_ms = HAL_GetTick();
    (void)i2c_bus_recover(&hi2c2);
    app_node_sample_clear(node_second, NULL);
    if (err_line != NULL)
    {
        debug_uart_log_throttled(&last_err_log_ms, &err_logged, TOF_ERR_LOG_MS, err_line);
    }
}

bool app_tof_recovery_start(uint32_t *step_ms_out, uint32_t *result_ms_out)
{
    err_logged = false;
    if (i2c_bus_is_busy(&hi2c2))
    {
        (void)i2c_bus_recover(&hi2c2);
    }
    return try_start_sensor(step_ms_out, result_ms_out);
}

bool app_tof_recovery_busy(uint32_t now_ms, uint32_t *step_ms_out, uint32_t *result_ms_out)
{
    switch (app_state)
    {
    case tof_state_running:
        return false;

    case tof_state_retry_wait:
        if (now_ms - fsm_step_ms < TOF_RETRY_MS)
        {
            return true;
        }
        if (i2c_bus_is_busy(&hi2c2) && !i2c_bus_recover(&hi2c2))
        {
            app_tof_recovery_fail("TOF BUS_LOCKED");
            return true;
        }
        if (!tof_soft_reset_set(false))
        {
            app_tof_recovery_fail("TOF RESET_ERR");
            return true;
        }
        fsm_step_ms = HAL_GetTick();
        app_state = tof_state_reset_hold;
        return true;

    case tof_state_reset_hold:
        if (now_ms - fsm_step_ms < TOF_RESET_HOLD_MS)
        {
            return true;
        }
        if (!tof_soft_reset_set(true))
        {
            app_tof_recovery_fail("TOF RELEASE_ERR");
            return true;
        }
        fsm_step_ms = HAL_GetTick();
        app_state = tof_state_boot_wait;
        return true;

    case tof_state_boot_wait:
        if (now_ms - fsm_step_ms >= TOF_BOOT_WAIT_MS)
        {
            (void)try_start_sensor(step_ms_out, result_ms_out);
        }
        return true;

    default:
        app_tof_recovery_fail(NULL);
        return true;
    }
}

void app_tof_recovery_log_invalid(void)
{
    debug_uart_log_throttled(&last_err_log_ms, &err_logged, TOF_ERR_LOG_MS, "TOF INVALID");
}

void app_tof_recovery_clear_err_log(void)
{
    err_logged = false;
}
