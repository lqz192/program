/**
 * @file    app_ms5837_recover.c
 * @brief   MS5837-02BA 非阻塞初始化、故障退避重连与 I2C2 总线自愈实现。
 */

#include "app_ms5837_internal.h"
#include "app_node_link.h"
#include "debug_uart.h"
#include "i2c.h"
#include "i2c_bus.h"
#include "ms5837.h"
#include <stddef.h>

#define MS5837_RETRY_MS     1000U   // 初始化/通信故障后的重连周期，单位 ms。
#define MS5837_ERR_LOG_MS   1000U   // 重复错误日志节流间隔，单位 ms。

static bool sensor_ready;
static bool init_in_progress;
static uint32_t last_retry_ms;
static uint32_t last_err_log_ms;
static bool err_logged;

/**
 * @brief  推进一步非阻塞复位与 PROM 校准流程，失败时执行 I2C2 解锁与节流上报。
 */
static void step_init(void)
{
    if (i2c_bus_is_busy(&hi2c2) && !i2c_bus_recover(&hi2c2))
    {
        init_in_progress = false;
        last_retry_ms = HAL_GetTick();
        debug_uart_log_throttled(&last_err_log_ms, &err_logged,
                                 MS5837_ERR_LOG_MS, "MS5837 BUS_LOCKED");
        return;
    }

    ms5837_status status = ms5837_init_poll(&hi2c2);
    if (status == ms5837_pending)
    {
        return;
    }

    init_in_progress = false;
    last_retry_ms = HAL_GetTick();
    if (status == ms5837_ok)
    {
        sensor_ready = true;
        err_logged = false;
        send_line("MS5837 READY");
        return;
    }

    (void)i2c_bus_recover(&hi2c2);
    debug_uart_log_throttled(&last_err_log_ms, &err_logged,
                             MS5837_ERR_LOG_MS, "MS5837 INIT_ERR");
}

/**
 * @brief  复位驱动状态并发起新一轮非阻塞初始化。
 */
static void begin_init(void)
{
    ms5837_reset_state();
    init_in_progress = true;
    step_init();
}

void app_ms5837_recover_reset(void)
{
    sensor_ready = false;
    err_logged = false;
    begin_init();
}

bool app_ms5837_ensure_ready(uint32_t now_ms)
{
    if (sensor_ready)
    {
        return true;
    }
    if (init_in_progress)
    {
        step_init();
        return sensor_ready;
    }
    if (now_ms - last_retry_ms < MS5837_RETRY_MS)
    {
        return false;
    }

    begin_init();
    return sensor_ready;
}

void app_ms5837_recover_on_read_ok(void)
{
    err_logged = false;
}

void app_ms5837_recover_on_read_err(void)
{
    sensor_ready = false;
    last_retry_ms = HAL_GetTick();
    (void)i2c_bus_recover(&hi2c2);
    app_node_sample_clear(node_second, NULL);  // 通信失败立即撤销第二槽旧数据。
    debug_uart_log_throttled(&last_err_log_ms, &err_logged,
                             MS5837_ERR_LOG_MS, "MS5837 READ_ERR");
}
