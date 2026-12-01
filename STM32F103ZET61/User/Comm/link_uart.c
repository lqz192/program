/**
 * @file    link_uart.c
 * @brief   F103 从节点 UART 链路初始化与统一错误分发实现。
 */

#include "link_uart_internal.h"
#include <string.h>

bool link_uart_start(link_uart *link, UART_HandleTypeDef *uart)
{
    memset(link, 0, sizeof(*link));
    link->uart = uart;
    __HAL_UART_CLEAR_OREFLAG(uart);
    return link_uart_rx_start(link);
}

void link_uart_on_error(link_uart *link)
{
    link_uart_rx_on_error(link);
    link_uart_tx_on_error(link);
}
