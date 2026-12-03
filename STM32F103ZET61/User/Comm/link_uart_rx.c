/**
 * @file    link_uart_rx.c
 * @brief   F103 从节点 UART 循环 DMA 接收控制与 RX 故障恢复实现。
 */

#include "link_uart_internal.h"

#define LINK_RX_RETRY_MS    100U  // 接收 DMA 挂接失败后的低频重试周期 (ms)。

bool link_uart_rx_start(link_uart *link)
{
    link->rx_dma_pos = 0U;
    if (HAL_UARTEx_ReceiveToIdle_DMA(link->uart, link->rx_dma_buf, LINK_RX_DMA_SIZE) != HAL_OK)
    {
        link->rx_restart_needed = true;
        link->last_restart_ms = HAL_GetTick();
        return false;
    }
    link->rx_restart_needed = false;
    return true;
}

void link_uart_on_rx_event(link_uart *link, uint16_t size)
{
    if (size > LINK_RX_DMA_SIZE || size == link->rx_dma_pos)
    {
        return;
    }

    if (size > link->rx_dma_pos)
    {
        uint16_t delta = (uint16_t)(size - link->rx_dma_pos);
        link_uart_rx_push(link, &link->rx_dma_buf[link->rx_dma_pos], delta);
    }
    else
    {
        // DMA 循环回卷：先搬运后半段，再搬运头部前半段。
        uint16_t tail_part = (uint16_t)(LINK_RX_DMA_SIZE - link->rx_dma_pos);
        link_uart_rx_push(link, &link->rx_dma_buf[link->rx_dma_pos], tail_part);
        if (size > 0U)
        {
            link_uart_rx_push(link, &link->rx_dma_buf[0], size);
        }
    }

    link->rx_dma_pos = size;
}

void link_uart_rx_on_error(link_uart *link)
{
    uint32_t state = HAL_UART_GetState(link->uart);
    bool rx_stopped = (state & HAL_UART_STATE_BUSY_RX) != HAL_UART_STATE_BUSY_RX;
    uint32_t uart_err = HAL_UART_GetError(link->uart);
    if (rx_stopped ||
        (uart_err & (HAL_UART_ERROR_PE | HAL_UART_ERROR_NE | HAL_UART_ERROR_FE | HAL_UART_ERROR_ORE)) != 0U)
    {
        const uint8_t bad_marker = 0xFFU;
        // 仅在 RX 错误或已停收时读 DR 清标志，避免纯 TX DMA 出错时误吞正在接收的字节。
        __HAL_UART_CLEAR_OREFLAG(link->uart);
        link_uart_rx_push(link, &bad_marker, 1U);  // 插入非 ASCII 字符，隔离错误帧。
    }
    if (rx_stopped)
    {
        (void)link_uart_rx_start(link);
    }
}

bool link_uart_take(link_uart *link, char line[LINK_LINE_CAPACITY])
{
    if (link->rx_restart_needed && HAL_GetTick() - link->last_restart_ms >= LINK_RX_RETRY_MS)
    {
        (void)link_uart_rx_start(link);
    }
    link_uart_poll_tx(link);  // F103 主循环取接收帧时，也检查发送 DMA 是否超时。
    return link_uart_rx_pop_line(link, line);
}
