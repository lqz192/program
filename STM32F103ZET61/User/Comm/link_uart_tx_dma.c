/**
 * @file    link_uart_tx_dma.c
 * @brief   F103 从节点 UART 分段 TX DMA 启动与发送完成回调实现。
 */

#include "link_uart_internal.h"
#include <string.h>

#define LINK_TX_RETRY_MS    5U                      // 发送失败/超时恢复后的重试退避周期 (ms)。
#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

void link_uart_kick_tx_dma(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    uint32_t now_ms = HAL_GetTick();
    if (link->tx_dma_len == 0U && link->tx_head != link->tx_tail &&
        (!link->tx_retry_needed || now_ms - link->tx_failed_ms >= LINK_TX_RETRY_MS))
    {
        uint16_t tail_idx = link->tx_tail & LINK_TX_RING_MASK;
        uint16_t pending = (uint16_t)(link->tx_head - link->tx_tail);
        uint16_t contiguous = LINK_TX_RING_SIZE - tail_idx;
        uint16_t chunk = (pending < contiguous) ? pending : contiguous;
        uint8_t *first = &link->tx_ring[tail_idx];
        // 每笔 DMA 只发送同一帧的连续字节，回卷的帧分两段发送。
        const uint8_t *newline = (const uint8_t *)memchr(first, '\n', chunk);
        if (newline != NULL)
        {
            chunk = (uint16_t)(newline - first + 1);
        }
        if (HAL_UART_Transmit_DMA(link->uart, first, chunk) == HAL_OK)
        {
            uint32_t baud = link->uart->Init.BaudRate;               // 使用当前串口波特率。
            uint32_t wire_ms = (10000U * chunk + baud - 1U) / baud;  // 8N1 每字节 10 位，向上取整为 ms。
            link->tx_deadline_ms = now_ms + wire_ms + 10U;           // 为发送完成中断留出 10 ms 余量。
            link->tx_dma_len = chunk;
            link->tx_retry_needed = false;
        }
        else
        {
            link->tx_failed_ms = now_ms;
            link->tx_retry_needed = true;
        }
    }

    if (primask == 0U)
    {
        __enable_irq();
    }
}

void link_uart_on_tx_cplt(link_uart *link)
{
    link->tx_tail += link->tx_dma_len;
    link->tx_dma_len = 0U;
    link_uart_kick_tx_dma(link);
}
