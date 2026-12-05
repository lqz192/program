/**
 * @file    app_lps22hb.c
 * @brief   LPS22HB 传感器周期采集与 I2C1 总线自愈应用实现。
 */

#include "app_lps22hb.h"
#include "app_node_link.h"
#include "debug_uart.h"
#include "i2c.h"
#include "i2c_bus.h"
#include "lps22hb.h"
#include <stdbool.h>

#define LPS22HB_DEV_ADDR        0x5CU   // SDO 接地为 0x5C，接高电平改为 0x5D。
#define LPS22HB_SAMPLE_MS       200U    // 正常采样周期，单位 ms。
#define LPS22HB_RETRY_MS        1000U   // 初始化/通信故障后的重连周期，单位 ms。
#define LPS22HB_RESULT_TMO_MS   1000U   // 持续未就绪判定传感器可能复位的超时阈值，单位 ms。
#define LPS22HB_ERR_LOG_MS      1000U   // 重复错误日志节流间隔，单位 ms。

static bool sensor_ready;
static uint32_t last_action_ms;
static uint32_t last_result_ms;
static uint32_t last_err_log_ms;
static bool err_logged;

void app_lps22hb_init(void)
{
    if (i2c_bus_is_busy(&hi2c1))
    {
        (void)i2c_bus_recover(&hi2c1);
    }

    sensor_ready = lps22hb_init(&hi2c1, LPS22HB_DEV_ADDR);
    if (sensor_ready)
    {
        err_logged = false;
        send_line("LPS22HB READY");
    }
    else
    {
        (void)i2c_bus_recover(&hi2c1);
        debug_uart_log_throttled(&last_err_log_ms, &err_logged,
                                 LPS22HB_ERR_LOG_MS, "LPS22HB INIT_ERR");
    }

    last_action_ms = HAL_GetTick();
    last_result_ms = last_action_ms;
}

void app_lps22hb_run(void)
{
    uint32_t now_ms = HAL_GetTick();
    uint32_t period_ms = sensor_ready ? LPS22HB_SAMPLE_MS : LPS22HB_RETRY_MS;

    if (now_ms - last_action_ms < period_ms)
    {
        return;
    }
    if (!sensor_ready)
    {
        app_lps22hb_init();
        return;
    }

    last_action_ms = now_ms;
    int32_t pressure_pa = 0;
    int32_t temperature_centi = 0;
    lps22hb_status status = lps22hb_read(&hi2c1, LPS22HB_DEV_ADDR,
                                         &pressure_pa, &temperature_centi);

    if (status == lps22hb_not_ready)
    {
        // 偶发未就绪继续等待；持续超时则认为传感器已掉电复位并退回重新初始化。
        if (now_ms - last_result_ms >= LPS22HB_RESULT_TMO_MS)
        {
            sensor_ready = false;
            app_node_sample_clear(node_first, NULL);
            debug_uart_log_throttled(&last_err_log_ms, &err_logged,
                                     LPS22HB_ERR_LOG_MS, "LPS22HB TIMEOUT");
        }
        return;
    }
    if (status != lps22hb_ok)
    {
        sensor_ready = false;
        (void)i2c_bus_recover(&hi2c1);
        app_node_sample_clear(node_first, NULL);  // 通信失败立即撤销第一槽旧数据。
        debug_uart_log_throttled(&last_err_log_ms, &err_logged,
                                 LPS22HB_ERR_LOG_MS, "LPS22HB READ_ERR");
        return;
    }

    last_result_ms = now_ms;
    err_logged = false;
    app_node_sample_publish(node_first, "LPS22HB p_pa=%ld t_centi=%ld",
                            (long)pressure_pa, (long)temperature_centi);
}
