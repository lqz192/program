/**
 * @file    tof_cal.h
 * @brief   VL53L0X 器件校准（SPAD/VHV/Phase/NVM 偏移）与连续测距启动接口。
 */

#ifndef TOF_CAL_H
#define TOF_CAL_H

#include "vl53l0x_api.h"
#include <stdbool.h>

/**
 * @brief  绑定总线地址、保存/恢复 NVM 偏移校准并启动 VL53L0X 连续定时测距。
 * @param  device ST VL53L0X 设备句柄指针。
 * @retval true 配置并启动成功；false 器件未响应或校准失败。
 */
bool tof_configure_and_start(VL53L0X_DEV device);

#endif  /* TOF_CAL_H */
