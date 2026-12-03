/**
 * @file    link_uart_tx_dma.c
 * @brief   F767 Hub UART TX 分段 DMA 启动与发送完成回调实现。
 */

#include "link_uart_internal.h"
#include <string.h>

#define LINK_TX_RETRY_MS    5U
#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

void link_uart_kick_tx_dma(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    uint32_t now_ms = HAL_GetTick();
    if (!link->tx_recover_needed && link->tx_dma_len == 0U && link->tx_head != link->tx_tail &&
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
    link->tx_recover_needed = false;
    link_uart_kick_tx_dma(link);
}
