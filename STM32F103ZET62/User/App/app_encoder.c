/**
 * @file    app_encoder.c
 * @brief   正交编码器周期采样与发布应用实现。
 */

#include "app_encoder.h"
#include "app_node_link.h"
#include "debug_uart.h"
#include "encoder.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define ENCODER_SAMPLE_MS   10U     // 硬件计数器采样周期（防 16 位溢出），单位 ms。
#define ENCODER_LOG_MS      100U    // 发布与日志输出周期，单位 ms。

static bool sensor_ready;           // 编码器启动状态标志。
static uint32_t last_sample_ms;     // 上次采样时刻，单位 ms。
static uint32_t last_log_ms;        // 上次发布日志时刻，单位 ms。

void app_encoder_init(void)
{
    uint32_t now_ms = HAL_GetTick();
    last_sample_ms = now_ms;
    last_log_ms = now_ms;
    sensor_ready = (encoder_start() == HAL_OK);
    if (!sensor_ready)
    {
        send_line("ENC START_ERR");
    }
}

void app_encoder_run(void)
{
    uint32_t now_ms = HAL_GetTick();
    if (!sensor_ready || now_ms - last_sample_ms < ENCODER_SAMPLE_MS)
    {
        return;
    }
    last_sample_ms = now_ms;

    int32_t count = encoder_read_count();
    if (now_ms - last_log_ms >= ENCODER_LOG_MS)
    {
        last_log_ms = now_ms;
        app_node_sample_publish(node_first, "ENC count=%ld", (long)count);
    }
}

bool app_encoder_handle_cmd(const char *action)
{
    if (action == NULL || strcmp(action, "ZERO_ENC") != 0 || !sensor_ready)
    {
        return false;
    }

    // 仅清零硬件与软件计数，不再重调启动函数以免在运行态 TIM8 上触发 HAL_ERROR。
    encoder_reset();
    uint32_t now_ms = HAL_GetTick();
    last_sample_ms = now_ms;
    last_log_ms = now_ms;
    app_node_sample_publish(node_first, "ENC count=0");
    return true;
}
