/**
 * @file    i2c_bus_bitbang.c
 * @brief   STM32F1 I2C 总线锁死时的 GPIO 开漏 9 时钟脉冲与 STOP 位波形释放实现。
 */

#include "i2c_bus_internal.h"
#include <stddef.h>

#define I2C_RECOVER_HALF_US     5U  // 约 100 kHz 模拟时钟半周期 (us)。
#define I2C_RECOVER_CLOCKS      9U  // 8 位数据 + 1 位 ACK 所需最大解锁脉冲数。

/**
 * @brief  利用始终使能的 SysTick 向下计数器实现不随编译优化等级漂移的微秒级延时。
 */
static void delay_us(uint32_t us)
{
    uint32_t ticks_per_us = SystemCoreClock / 1000000U;
    if (ticks_per_us == 0U)
    {
        ticks_per_us = 1U;
    }
    uint32_t target_ticks = us * ticks_per_us;
    uint32_t reload = SysTick->LOAD + 1U;
    uint32_t prev = SysTick->VAL;
    uint32_t elapsed = 0U;

    while (elapsed < target_ticks)
    {
        uint32_t curr = SysTick->VAL;
        uint32_t delta = (curr <= prev) ? (prev - curr) : (prev + reload - curr);
        elapsed += delta;
        prev = curr;
    }
}

/**
 * @brief  使能目标引脚所在 GPIO 端口时钟。
 */
static void enable_gpio_clock(const GPIO_TypeDef *port)
{
    if (port == GPIOB)
    {
        __HAL_RCC_GPIOB_CLK_ENABLE();
    }
}

bool i2c_bus_bitbang_release(GPIO_TypeDef *port, uint16_t scl_pin, uint16_t sda_pin)
{
    if (port == NULL)
    {
        return false;
    }

    enable_gpio_clock(port);

    // 先写高电平释放锁存器再切换开漏输出，避免引脚切换瞬间误拉低总线。
    HAL_GPIO_WritePin(port, scl_pin | sda_pin, GPIO_PIN_SET);

    GPIO_InitTypeDef gpio = { 0 };
    gpio.Pin = scl_pin | sda_pin;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(port, &gpio);
    delay_us(I2C_RECOVER_HALF_US);

    for (uint8_t pulse = 0U; pulse < I2C_RECOVER_CLOCKS; ++pulse)
    {
        if (HAL_GPIO_ReadPin(port, sda_pin) == GPIO_PIN_SET)
        {
            break;
        }
        HAL_GPIO_WritePin(port, scl_pin, GPIO_PIN_RESET);
        delay_us(I2C_RECOVER_HALF_US);
        HAL_GPIO_WritePin(port, scl_pin, GPIO_PIN_SET);
        delay_us(I2C_RECOVER_HALF_US);
    }

    // 构造 STOP 条件：先拉低 SDA，释放 SCL 并确认其确实回高后，再释放 SDA。
    HAL_GPIO_WritePin(port, sda_pin, GPIO_PIN_RESET);
    delay_us(I2C_RECOVER_HALF_US);
    HAL_GPIO_WritePin(port, scl_pin, GPIO_PIN_SET);
    delay_us(I2C_RECOVER_HALF_US);
    bool scl_high = (HAL_GPIO_ReadPin(port, scl_pin) == GPIO_PIN_SET);

    // 无论 SCL 是否成功回高，都必须释放 SDA，避免 MCU 自身继续拉低总线。
    HAL_GPIO_WritePin(port, sda_pin, GPIO_PIN_SET);
    delay_us(I2C_RECOVER_HALF_US);

    return scl_high &&
           HAL_GPIO_ReadPin(port, scl_pin) == GPIO_PIN_SET &&
           HAL_GPIO_ReadPin(port, sda_pin) == GPIO_PIN_SET;
}
