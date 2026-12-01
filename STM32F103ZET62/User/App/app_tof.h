/**
 * @file    app_tof.h
 * @brief   VL53L0X 激光测距周期轮询与发布应用接口。
 */

#ifndef APP_TOF_H
#define APP_TOF_H

/**
 * @brief  初始化 I2C2 上的 VL53L0X 传感器并记录基准时间。
 */
void app_tof_init(void);

/**
 * @brief  主循环周期轮询激光测距结果并发布到第二槽位。
 */
void app_tof_run(void);

#endif  /* APP_TOF_H */
