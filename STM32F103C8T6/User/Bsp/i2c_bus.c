/**
 * @file    i2c_bus.c
 * @brief   STM32F1 I2C 总线忙检测、引脚映射与外设复位重初始化实现。
 */

#include "i2c_bus_internal.h"
#include <stddef.h>

typedef struct
{
    I2C_TypeDef *instance;
    GPIO_TypeDef *port;
    uint16_t scl_pin;
    uint16_t sda_pin;
} i2c_pin_map;

/**
 * @brief  根据 HAL I2C 外设实例解析对应的 GPIO 端口与 SCL/SDA 引脚。
 */
static bool resolve_pins(const I2C_HandleTypeDef *bus, i2c_pin_map *out)
{
    if (bus == NULL || out == NULL)
    {
        return false;
    }
    if (bus->Instance == I2C1)
    {
        *out = (i2c_pin_map){ I2C1, GPIOB, GPIO_PIN_6, GPIO_PIN_7 };
        return true;
    }
#ifdef I2C2
    if (bus->Instance == I2C2)
    {
        *out = (i2c_pin_map){ I2C2, GPIOB, GPIO_PIN_10, GPIO_PIN_11 };
        return true;
    }
#endif
    return false;
}

/**
 * @brief  通过 RCC 强制复位脉冲清除 I2C 外设内部残留总线状态。
 */
static void force_reset_i2c_rcc(const I2C_TypeDef *instance)
{
    if (instance == I2C1)
    {
        __HAL_RCC_I2C1_FORCE_RESET();
        __HAL_RCC_I2C1_RELEASE_RESET();
        return;
    }
#ifdef I2C2
    if (instance == I2C2)
    {
        __HAL_RCC_I2C2_FORCE_RESET();
        __HAL_RCC_I2C2_RELEASE_RESET();
    }
#endif
}

bool i2c_bus_is_busy(I2C_HandleTypeDef *bus)
{
    if (bus == NULL)
    {
        return true;
    }
    return HAL_I2C_GetState(bus) != HAL_I2C_STATE_READY ||
           __HAL_I2C_GET_FLAG(bus, I2C_FLAG_BUSY) != RESET;
}

bool i2c_bus_recover(I2C_HandleTypeDef *bus)
{
    i2c_pin_map pins;
    if (!resolve_pins(bus, &pins))
    {
        return false;
    }

    (void)HAL_I2C_DeInit(bus);
    bool lines_released = i2c_bus_bitbang_release(pins.port, pins.scl_pin, pins.sda_pin);

    force_reset_i2c_rcc(bus->Instance);
    if (HAL_I2C_Init(bus) != HAL_OK)
    {
        return false;
    }

    return lines_released && !i2c_bus_is_busy(bus);
}
