/**
 * @file    link_uart.c
 * @brief   F767 Hub UART 链路生命周期管理与统一错误分发实现。
 */

#include "link_uart_internal.h"
#include <string.h>

static void init_link(link_uart *link, UART_HandleTypeDef *uart, bool rx_enabled)
{
    memset(link, 0, sizeof(*link));
    link->uart = uart;
    link->rx_enabled = rx_enabled;
}

bool link_uart_start(link_uart *link, UART_HandleTypeDef *uart)
{
    init_link(link, uart, true);
    __HAL_UART_CLEAR_OREFLAG(uart);
    return link_uart_rx_start(link);
}

void link_uart_init_tx_only(link_uart *link, UART_HandleTypeDef *uart)
{
    init_link(link, uart, false);
}

void link_uart_on_error(link_uart *link)
{
    __HAL_UART_CLEAR_OREFLAG(link->uart);

    if (link->rx_enabled)
    {
        link_uart_rx_on_error(link);
    }
    link_uart_tx_on_error(link);
}
