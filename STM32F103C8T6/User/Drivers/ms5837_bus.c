/**
 * @file    ms5837_bus.c
 * @brief   MS5837-02BA I2C 底层命令与原始数据读写实现。
 */

#include "ms5837_bus.h"

#define MS5837_ADDR             (0x76U << 1U)   // STM32 HAL 使用左移 1 位后的 I2C 地址。
#define MS5837_CMD_RESET        0x1EU           // 器件复位命令。
#define MS5837_CMD_ADC_READ     0x00U           // 读取 24 位 ADC 结果命令。
#define MS5837_CMD_CONV_D1_1024 0x44U           // OSR1024 压力转换命令。
#define MS5837_CMD_CONV_D2_1024 0x54U           // OSR1024 温度转换命令。
#define MS5837_CMD_PROM_BASE    0xA0U           // PROM 校准字基地址。
#define MS5837_TIMEOUT_MS       10U             // 单次 I2C 事务超时时间，单位 ms。
#define MS5837_RESET_WAIT_MS    10U             // 上电/复位后等待 PROM 装载的时间，单位 ms。

static bool send_command(I2C_HandleTypeDef *bus, uint8_t command)
{
    return HAL_I2C_Master_Transmit(bus, MS5837_ADDR, &command, 1U, MS5837_TIMEOUT_MS) == HAL_OK;
}

bool ms5837_bus_reset(I2C_HandleTypeDef *bus)
{
    if (!send_command(bus, MS5837_CMD_RESET))
    {
        return false;
    }
    HAL_Delay(MS5837_RESET_WAIT_MS);
    return true;
}

bool ms5837_bus_read_prom(I2C_HandleTypeDef *bus, uint16_t prom[8])
{
    for (uint8_t index = 0U; index < 7U; ++index)
    {
        uint8_t data[2];
        if (!send_command(bus, (uint8_t)(MS5837_CMD_PROM_BASE + index * 2U)) ||
            HAL_I2C_Master_Receive(bus, MS5837_ADDR, data, sizeof(data), MS5837_TIMEOUT_MS) != HAL_OK)
        {
            return false;
        }
        prom[index] = (uint16_t)(((uint16_t)data[0] << 8U) | data[1]);
    }
    prom[7] = 0U;
    return true;
}

bool ms5837_bus_start_d1(I2C_HandleTypeDef *bus)
{
    return send_command(bus, MS5837_CMD_CONV_D1_1024);
}

bool ms5837_bus_start_d2(I2C_HandleTypeDef *bus)
{
    return send_command(bus, MS5837_CMD_CONV_D2_1024);
}

bool ms5837_bus_read_adc(I2C_HandleTypeDef *bus, uint32_t *result)
{
    uint8_t data[3];
    if (!send_command(bus, MS5837_CMD_ADC_READ) ||
        HAL_I2C_Master_Receive(bus, MS5837_ADDR, data, sizeof(data), MS5837_TIMEOUT_MS) != HAL_OK)
    {
        return false;
    }
    *result = ((uint32_t)data[0] << 16U) | ((uint32_t)data[1] << 8U) | (uint32_t)data[2];
    return *result != 0U;  // ADC 转换未就绪或总线异常时读回全零。
}
