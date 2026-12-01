/**
 * @file    app_tof.c
 * @brief   VL53L0X 激光测距周期轮询与发布应用实现。
 */

#include "app_tof.h"
#include "app_encoder.h"
#include "app_node_link.h"
#include "debug_uart.h"
#include "stm32f1xx_hal.h"
#include "tof.h"
#include <stdbool.h>

#define TOF_POLL_MS         10U     // 查询测距结果的轮询周期，单位 ms。
#define TOF_RETRY_MS        1000U   // 启动失败后的重试周期，单位 ms。
#define TOF_RESULT_TMO_MS   500U    // 持续未产生新测距结果判定超时的阈值，单位 ms。

static bool sensor_ready;           // 传感器启动状态标志。
static uint32_t last_poll_ms;       // 上次轮询时刻，单位 ms。
static uint32_t last_result_ms;     // 上次产生结果时刻，单位 ms。

// 校准期间复用主循环的两项独立任务；两者均不访问测距 I2C 总线，也不重入 app_tof_run。
static void service_during_calibration(void)
{
    app_node_link_run();
    app_encoder_run();
}

// 尝试把传感器配好并开始测量，同时记下当前时间，供后面轮询使用。
/*app_tof_init():
    调用 tof_start(校准期间的后台回调)
    用返回值更新 sensor_ready

    若启动失败：
        串口输出 "TOF START_ERR"

    last_poll_ms ← 当前系统时间（毫秒）
    last_result_ms ← last_poll_ms*/

void app_tof_init(void)
{
    sensor_ready = tof_start(service_during_calibration);
    if (!sensor_ready)
    {
        send_line("TOF START_ERR");
    }
    last_poll_ms = HAL_GetTick();
    last_result_ms = last_poll_ms;
}

//传感器已经启动成功，就按 `TOF_POLL_MS` 去取距离；还没就绪，就按更长的 `TOF_RETRY_MS` 重试启动。
/*app_tof_run():
    now_ms ← 当前系统时间
    间隔 ← 传感器已就绪 ? TOF_POLL_MS : TOF_RETRY_MS

    若 now_ms - last_poll_ms 小于间隔：
        直接返回
    若传感器未就绪：
        调用 app_tof_init()
        返回
    last_poll_ms ← now_ms
    调用 tof_poll 读取距离
    若结果为等待中：
        若 now_ms - last_result_ms 已达到超时时间：
            标记传感器未就绪
            清空节点2缓存，原因 "TOF TIMEOUT"
    若结果有效：
        last_result_ms ← now_ms
        发布 "TOF mm=距离"
    若结果无效：
        last_result_ms ← now_ms
        清空节点2缓存，原因 "TOF INVALID"
    若通信错误或未知状态：
        标记传感器未就绪
        清空节点2缓存，原因 "TOF I2C_ERR"*/
void app_tof_run(void)
{
    uint32_t now_ms = HAL_GetTick();
    uint32_t period_ms = sensor_ready ? TOF_POLL_MS : TOF_RETRY_MS;

    if (now_ms - last_poll_ms < period_ms)
    {
        return;
    }
    if (!sensor_ready)
    {
        app_tof_init();
        return;
    }

    last_poll_ms = now_ms;
    uint16_t distance_mm = 0U;

    switch (tof_poll(&distance_mm))
    {
    case tof_pending:
        if (now_ms - last_result_ms >= TOF_RESULT_TMO_MS)
        {
            sensor_ready = false;
            app_node_sample_clear(node_second, "TOF TIMEOUT");
        }
        break;

    case tof_valid:
        last_result_ms = now_ms;
        app_node_sample_publish(node_second, "TOF mm=%u", (unsigned)distance_mm);
        break;

    case tof_invalid:
        last_result_ms = now_ms;
        app_node_sample_clear(node_second, "TOF INVALID");
        break;

    case tof_io_error:
    default:
        sensor_ready = false;
        app_node_sample_clear(node_second, "TOF I2C_ERR");
        break;
    }
}
