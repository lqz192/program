/**
 * @file    tof_cal.c
 * @brief   VL53L0X 器件校准、NVM 偏移保护与连续测距配置实现。
 */

#include "tof_cal.h"
#include "i2c.h"

#define TOF_HAL_I2C_ADDR    (0x29U << 1U)   // STM32 HAL 使用左移 1 位后的 7 位器件地址。
#define TOF_MODEL_ID_VALUE  0xEEU           // VL53L0X 固定型号 ID。
#define TOF_MEAS_PERIOD_MS  100U            // 连续定时测距间隔，单位 ms。

static bool offset_saved;                   // 首次上电已成功备份 NVM 偏移校准值标志。
static int32_t saved_offset_um;             // 备份的出厂偏移校准值，单位 um。

// 把 VL53L0X 激光测距模块配置好并开始测量。任何一步失败就立刻返回 `false`，全部成功才返回 `true`
/*
 *绑定 I2C 地址和 I2C2 句柄
读取型号 ID
若读取失败或型号不是 VL53L0X：
    返回失败
执行 DataInit
若失败：
    返回失败
若还没有保存过偏移校准：
    读取并保存偏移
    若失败：返回失败
否则：
    把上次保存的偏移写回芯片
    若失败：返回失败
依次执行：
    静态初始化
    参考 SPAD 校准
    参考电压/相位校准
    设为按时间间隔连续测距
    设置测量周期
    开始测量
若以上全部成功：返回成功
否则：返回失败*/
bool tof_configure_and_start(VL53L0X_DEV device)
{
    uint8_t model_id = 0U;
    uint32_t spad_count = 0U;
    uint8_t spad_is_aperture = 0U;
    uint8_t vhv_settings = 0U;
    uint8_t phase_cal = 0U;

    // 先把设备结构体绑到总线上
    device->I2cDevAddr = TOF_HAL_I2C_ADDR;
    device->I2cHandle = &hi2c2;

    // 接着读型号寄存器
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

    // ST API 约束：持续通电下重复调用 DataInit() 必须保存/恢复偏移校准，防止测距产生偏移误差。
    // 处理偏移校准。ST 的 API 有一条约束：
    // 模块一直通电时，如果重复调用 `DataInit()`，内部偏移校准会被改掉，测距会逐渐偏掉。
    if (!offset_saved)
    {
        if (VL53L0X_GetOffsetCalibrationDataMicroMeter(device, &saved_offset_um) != VL53L0X_ERROR_NONE)
        {
            return false;
        }
        offset_saved = true;
    }
    else
    {
        if (VL53L0X_SetOffsetCalibrationDataMicroMeter(device, saved_offset_um) != VL53L0X_ERROR_NONE)
        {
            return false;
        }
    }

    //`StaticInit` 做静态初始化；`PerformRefSpadManagement` 校准参考 SPAD（芯片内部的感光单元）；
    //`PerformRefCalibration` 做电压和相位参考校准；然后把工作模式设成“按时间间隔连续测距”，
    //测量周期写成 `TOF_MEAS_PERIOD_MS`（你项目里是 100 毫秒），最后 `StartMeasurement` 真正开始测。
    //全部返回 `VL53L0X_ERROR_NONE`，函数才返回 `true`
    return VL53L0X_StaticInit(device) == VL53L0X_ERROR_NONE &&
           VL53L0X_PerformRefSpadManagement(device, &spad_count, &spad_is_aperture) == VL53L0X_ERROR_NONE &&
           VL53L0X_PerformRefCalibration(device, &vhv_settings, &phase_cal) == VL53L0X_ERROR_NONE &&
           VL53L0X_SetDeviceMode(device, VL53L0X_DEVICEMODE_CONTINUOUS_TIMED_RANGING) == VL53L0X_ERROR_NONE &&
           VL53L0X_SetInterMeasurementPeriodMilliSeconds(device, TOF_MEAS_PERIOD_MS) == VL53L0X_ERROR_NONE &&
           VL53L0X_StartMeasurement(device) == VL53L0X_ERROR_NONE;
}
