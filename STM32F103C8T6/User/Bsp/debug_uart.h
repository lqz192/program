/**
 * @file    debug_uart.h
 * @brief   板级调试串口（USART1）日志发送与节流控制接口。
 */

#ifndef DEBUG_UART_H
#define DEBUG_UART_H

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

#define DEBUG_UART_SAMPLE_LOG_DEFAULT   0U  // 0 表示默认关闭周期样本本地输出，避免阻塞主循环。

/**
 * @brief  通过调试串口（USART1）发送单行日志（自动追加 CRLF 换行符）。
 * @param  line 待发送文本指针（不含结尾换行符）。
 */
void send_line(const char *line);

/**
 * @brief  在运行时启用或关闭周期性传感器样本的本地调试输出。
 */
void debug_uart_set_sample_log(bool enabled);

/**
 * @brief  查询当前周期性样本本地调试输出状态。
 */
bool debug_uart_get_sample_log(void);

/**
 * @brief  受开关控制的周期性采样日志输出（关闭时直接返回）。
 */
void debug_uart_log_sample(const char *line);

/**
 * @brief  按设定周期节流输出重复错误日志（首次立即输出，之后每 interval_ms 最多输出一次）。
 */
void debug_uart_log_throttled(uint32_t *last_log_ms, bool *has_logged,
                              uint32_t interval_ms, const char *line);

#endif  /* DEBUG_UART_H */
