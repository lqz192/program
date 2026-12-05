/**
 * @file    tof.c
 * @brief   VL53L0X 激光测距传感器 I2C 启动、软复位与轮询接口实现。
 */

#include "tof.h"
#include "i2c.h"
#include "tof_cal.h"
#include <stddef.h>

static VL53L0X_Dev_t tof_device = {
    .I2cHandle = &hi2c2,
    .I2cDevAddr = TOF_HAL_I2C_ADDR
};

bool tof_start(void (*service_background)(void))
{
    tof_device.service_background = service_background;
    bool configured = tof_configure_and_start(&tof_device);
    tof_device.service_background = NULL;  // 校准结束后立即清空回调，防止后续意外重入。
    return configured;
}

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

bool tof_soft_reset_set(bool released)
{
    return VL53L0X_WrByte(&tof_device, VL53L0X_REG_SOFT_RESET_GO2_SOFT_RESET_N,
                          released ? 1U : 0U) == VL53L0X_ERROR_NONE;
}
