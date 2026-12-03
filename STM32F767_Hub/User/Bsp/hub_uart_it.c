/**
 * @file    hub_uart_it.c
 * @brief   F767 Hub HAL UART 中断回调适配与链路路由实现。
 */

#include "app_hub.h"
#include "link_uart.h"

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *uart, uint16_t size)
{
    link_uart *link = app_hub_find_node_link(uart);
    if (link != NULL)
    {
        link_uart_on_rx_event(link, size);
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart)
{
    link_uart *link = app_hub_find_uart_link(uart);
    if (link != NULL)
    {
        link_uart_on_tx_cplt(link);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    link_uart *link = app_hub_find_uart_link(uart);
    if (link != NULL)
    {
        link_uart_on_error(link);
    }
}
