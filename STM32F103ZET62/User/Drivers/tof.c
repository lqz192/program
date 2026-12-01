/**
 * @file    tof.c
 * @brief   VL53L0X 激光测距传感器 I2C 启动与轮询接口实现。
 */

#include "tof.h"
#include "tof_cal.h"

static VL53L0X_Dev_t tof_device;    // ST 官方 API 设备上下文。

// `tof_start` 负责配置并开始测量，校准期间通过回调保持外部后台服务运行。
bool tof_start(void (*service_background)(void))
{
    tof_device.service_background = service_background;
    bool configured = tof_configure_and_start(&tof_device);
    tof_device.service_background = NULL;
    return configured;
}

//`tof_poll` 负责查看有没有新的有效距离。
/*tof_poll(距离输出):
    查询测量数据是否就绪
    若通信失败：
        返回通信错误
    若数据尚未就绪：
        返回等待中
    读取本次测距结果
    清除完成中断标志
    若这两步任一失败：
        返回通信错误
    若测量状态无效：
        返回数据无效
    把距离（毫米）写入输出参数
    返回数据有效*/
tof_status tof_poll(uint16_t *distance_mm)
{
    uint8_t data_ready = 0U;
    if (VL53L0X_GetMeasurementDataReady(&tof_device, &data_ready) != VL53L0X_ERROR_NONE)
    {
        return tof_io_error;
    }
    if (data_ready == 0U)
    {
        return tof_pending;
    }

    VL53L0X_RangingMeasurementData_t measurement;
    if (VL53L0X_GetRangingMeasurementData(&tof_device, &measurement) != VL53L0X_ERROR_NONE ||
        VL53L0X_ClearInterruptMask(&tof_device, 0U) != VL53L0X_ERROR_NONE)
    {
        return tof_io_error;
    }
    if (measurement.RangeStatus != 0U)
    {
        return tof_invalid;
    }

    *distance_mm = measurement.RangeMilliMeter;
    return tof_valid;
}
