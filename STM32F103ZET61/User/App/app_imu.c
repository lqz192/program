/**
 * @file    app_imu.c
 * @brief   MPU6050 六轴周期采集与 I2C1 总线自愈应用实现。
 */

#include "app_imu.h"
#include "app_node_link.h"
#include "debug_uart.h"
#include "i2c.h"
#include "i2c_bus.h"
#include "mpu6050.h"
#include <stdbool.h>

#define IMU_DEV_ADDR        0x68U   // AD0 接地为 0x68，接高电平改为 0x69。
#define IMU_SAMPLE_MS       100U    // 正常采样周期，单位 ms。
#define IMU_RETRY_MS        1000U   // 初始化/通信故障后的重连周期，单位 ms。
#define IMU_ERR_LOG_MS      1000U   // 重复错误日志节流间隔，单位 ms。

static bool sensor_ready;
static uint32_t last_action_ms;
static uint32_t last_err_log_ms;
static bool err_logged;

void app_imu_init(void)
{
    if (i2c_bus_is_busy(&hi2c1))
    {
        (void)i2c_bus_recover(&hi2c1);
    }

    mpu6050_status status = mpu6050_init(&hi2c1, IMU_DEV_ADDR);
    sensor_ready = (status == mpu6050_ok);
    if (sensor_ready)
    {
        err_logged = false;
        send_line("MPU6050 READY id=0x68");
    }
    else
    {
        if (status == mpu6050_i2c_error)
        {
            (void)i2c_bus_recover(&hi2c1);
        }
        debug_uart_log_throttled(&last_err_log_ms, &err_logged, IMU_ERR_LOG_MS,
                                 status == mpu6050_bad_id ? "MPU6050 INIT_ERR BAD_ID"
                                                          : "MPU6050 INIT_ERR I2C");
    }
    last_action_ms = HAL_GetTick();
}

void app_imu_run(void)
{
    uint32_t now_ms = HAL_GetTick();
    uint32_t period_ms = sensor_ready ? IMU_SAMPLE_MS : IMU_RETRY_MS;

    if (now_ms - last_action_ms < period_ms)
    {
        return;
    }
    if (!sensor_ready)
    {
        app_imu_init();
        return;
    }

    last_action_ms = now_ms;
    mpu6050_data raw_data;
    if (mpu6050_read_data(&hi2c1, IMU_DEV_ADDR, &raw_data) != mpu6050_ok)
    {
        sensor_ready = false;
        (void)i2c_bus_recover(&hi2c1);
        app_node_sample_clear(node_first, NULL);  // 通信失败立即撤销第一槽旧样本。
        debug_uart_log_throttled(&last_err_log_ms, &err_logged,
                                 IMU_ERR_LOG_MS, "MPU6050 READ_ERR I2C");
        return;
    }

    err_logged = false;
    app_node_sample_publish(node_first,
                            "IMU_RAW ms=%lu AX=%d AY=%d AZ=%d GX=%d GY=%d GZ=%d",
                            (unsigned long)now_ms,
                            raw_data.ax, raw_data.ay, raw_data.az,
                            raw_data.gx, raw_data.gy, raw_data.gz);
}
