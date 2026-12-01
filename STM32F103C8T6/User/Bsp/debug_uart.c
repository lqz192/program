/**
 * @file    debug_uart.c
 * @brief   板级调试串口（USART1）日志发送实现。
 */

#include "debug_uart.h"
#include "usart.h"
#include <string.h>

#define DEBUG_UART_TX_TIMEOUT_MS 10U  // 调试串口超时时间 (ms)，兼顾 115200 bps 下完整日志输出。

void send_line(const char *line)
{
    if (line == NULL)
    {
        return;
    }

    size_t length = strlen(line);
    if (length == 0U || length > 256U)
    {
        return;
    }

    if (huart1.gState == HAL_UART_STATE_READY)
    {
        static const uint8_t crlf[2] = { '\r', '\n' };
        if (HAL_UART_Transmit(&huart1, (const uint8_t *)line, (uint16_t)length, DEBUG_UART_TX_TIMEOUT_MS) == HAL_OK)
        {
            (void)HAL_UART_Transmit(&huart1, crlf, sizeof(crlf), DEBUG_UART_TX_TIMEOUT_MS);
        }
    }
}
