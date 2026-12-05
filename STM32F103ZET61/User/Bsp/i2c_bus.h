/**
 * @file    i2c_bus.h
 * @brief   STM32F1 I2C 总线挂起恢复（9 脉冲时钟解锁、STOP 信号与外设复位）接口。
 */

#ifndef I2C_BUS_H
#define I2C_BUS_H

#include "main.h"
#include <stdbool.h>

/**
 * @brief  检查指定 I2C 句柄或硬件总线是否处于忙/异常状态。
 * @param  bus HAL I2C 总线句柄指针。
 * @retval true 总线处于忙或非 READY 状态；false 总线空闲。
 */
bool i2c_bus_is_busy(I2C_HandleTypeDef *bus);

/**
 * @brief  通过开漏 GPIO 模拟 9 个 SCL 时钟与 STOP 条件释放从机，再复位重初始化 I2C 外设。
 * @param  bus HAL I2C 总线句柄指针（支持 I2C1 PB6/PB7 与 I2C2 PB10/PB11）。
 * @retval true 恢复成功且 SCL 与 SDA 均已回到高电平；false 重初始化失败或总线仍被拉低。
 */
bool i2c_bus_recover(I2C_HandleTypeDef *bus);

#endif  /* I2C_BUS_H */
