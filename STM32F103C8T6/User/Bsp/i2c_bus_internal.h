/**
 * @file    i2c_bus_internal.h
 * @brief   STM32F1 I2C 总线管理与 GPIO 位操作解锁模块之间的内部接口。
 */

#ifndef I2C_BUS_INTERNAL_H
#define I2C_BUS_INTERNAL_H

#include "i2c_bus.h"

/**
 * @brief  使用开漏 GPIO 模拟最多 9 个 SCL 时钟脉冲，并在确认 SCL 回高后发出 STOP 条件。
 * @param  port    GPIO 端口基地址。
 * @param  scl_pin SCL 引脚掩码。
 * @param  sda_pin SDA 引脚掩码。
 * @retval true 结束后 SCL 与 SDA 均回到高电平；false 任一总线线被外部拉低或参数无效。
 */
bool i2c_bus_bitbang_release(GPIO_TypeDef *port, uint16_t scl_pin, uint16_t sda_pin);

#endif  /* I2C_BUS_INTERNAL_H */
