/**
 * @file    tof_cal.c
 * @brief   VL53L0X 器件校准、NVM 偏移保护与连续测距配置实现。
 */

#include "tof_cal.h"
#include "i2c.h"

#define TOF_MODEL_ID_VALUE  0xEEU           // VL53L0X 固定型号 ID。
#define TOF_MEAS_PERIOD_MS  100U            // 连续定时测距间隔，单位 ms。

static bool offset_saved;                   // 首次上电已成功备份 NVM 偏移校准值标志。
static int32_t saved_offset_um;             // 备份的出厂偏移校准值，单位 um。

bool tof_configure_and_start(VL53L0X_DEV device)
{
    uint8_t model_id = 0U;
    uint32_t spad_count = 0U;
    uint8_t spad_is_aperture = 0U;
    uint8_t vhv_settings = 0U;
    uint8_t phase_cal = 0U;

    device->I2cDevAddr = TOF_HAL_I2C_ADDR;
    device->I2cHandle = &hi2c2;

    if (VL53L0X_RdByte(device, VL53L0X_REG_IDENTIFICATION_MODEL_ID,
                       &model_id) != VL53L0X_ERROR_NONE ||
        model_id != TOF_MODEL_ID_VALUE)
    {
        return false;
    }

    if (VL53L0X_DataInit(device) != VL53L0X_ERROR_NONE)
    {
        return false;
    }

    // ST API 约束：不断电重调 DataInit() 会覆写内部偏移寄存器，需首次读取并在后续恢复。
    if (!offset_saved)
    {
        if (VL53L0X_GetOffsetCalibrationDataMicroMeter(device, &saved_offset_um) != VL53L0X_ERROR_NONE)
        {
            return false;
        }
        offset_saved = true;
    }
    else if (VL53L0X_SetOffsetCalibrationDataMicroMeter(device, saved_offset_um) != VL53L0X_ERROR_NONE)
    {
        return false;
    }

    return VL53L0X_StaticInit(device) == VL53L0X_ERROR_NONE &&
           VL53L0X_PerformRefSpadManagement(device, &spad_count, &spad_is_aperture) == VL53L0X_ERROR_NONE &&
           VL53L0X_PerformRefCalibration(device, &vhv_settings, &phase_cal) == VL53L0X_ERROR_NONE &&
           VL53L0X_SetDeviceMode(device, VL53L0X_DEVICEMODE_CONTINUOUS_TIMED_RANGING) == VL53L0X_ERROR_NONE &&
           VL53L0X_SetInterMeasurementPeriodMilliSeconds(device, TOF_MEAS_PERIOD_MS) == VL53L0X_ERROR_NONE &&
           VL53L0X_StartMeasurement(device) == VL53L0X_ERROR_NONE;
}
