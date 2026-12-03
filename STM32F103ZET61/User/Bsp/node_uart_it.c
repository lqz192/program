/**
 * @file    node_uart_it.c
 * @brief   F103 从节点板间通信串口 (USART2) HAL 中断回调路由实现。
 */

#include "app_node_link.h"
#include "link_uart.h"
#include "usart.h"

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *uart, uint16_t size)
{
    if (uart == &huart2)
    {
        link_uart_on_rx_event(app_node_link_uart(), size);
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart)
{
    if (uart == &huart2)
    {
        link_uart_on_tx_cplt(app_node_link_uart());
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    if (uart == &huart2)
    {
        link_uart_on_error(app_node_link_uart());
    }
}
