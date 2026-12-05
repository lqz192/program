/**
 * @file    app_ms5837_internal.h
 * @brief   MS5837 采样主任务与非阻塞初始化/I2C2 自愈子模块之间的内部接口。
 */

#ifndef APP_MS5837_INTERNAL_H
#define APP_MS5837_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  复位初始化与故障恢复状态，并立即发起首轮非阻塞复位初始化。
 */
void app_ms5837_recover_reset(void);

/**
 * @brief  确保传感器就绪；未就绪时推进非阻塞初始化或故障退避重连状态机。
 * @param  now_ms 当前系统毫秒时钟。
 * @retval true 传感器已就绪可采样；false 仍在初始化或故障退避期。
 */
bool app_ms5837_ensure_ready(uint32_t now_ms);

/**
 * @brief  记录一次读数成功，重置错误日志节流状态。
 */
void app_ms5837_recover_on_read_ok(void);

/**
 * @brief  处理采样阶段通信失败：撤销就绪标志、执行 I2C2 解锁、清槽位并节流报错。
 */
void app_ms5837_recover_on_read_err(void);

#endif  /* APP_MS5837_INTERNAL_H */
