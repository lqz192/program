/**
 * @file    debug_uart.h
 * @brief   板级调试串口（USART1）日志发送接口。
 */

#ifndef DEBUG_UART_H
#define DEBUG_UART_H

#include "main.h"

/**
 * @brief  通过调试串口（USART1）发送单行日志（自动追加 CRLF 换行符）。
 * @param  line 待发送文本指针（不含结尾换行符）。
 */
void send_line(const char *line);

#endif  /* DEBUG_UART_H */
