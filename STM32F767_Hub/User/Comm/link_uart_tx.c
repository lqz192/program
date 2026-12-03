/**
 * @file    link_uart_tx.c
 * @brief   F767 Hub UART 发送环形队列入队与对外发送接口实现。
 */

#include "link_uart_internal.h"
#include <string.h>

#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

/* 调用方持有发送队列临界区，允许一次跨过环尾。 */
static void append_tx_bytes(link_uart *link, const char *bytes, size_t length)
{
    size_t index = link->tx_head & LINK_TX_RING_MASK;
    size_t first = LINK_TX_RING_SIZE - index;
    if (first > length)
    {
        first = length;
    }
    memcpy(&link->tx_ring[index], bytes, first);
    if (length > first)
    {
        memcpy(link->tx_ring, bytes + first, length - first);
    }
    link->tx_head += (uint16_t)length;
}

/* 正文和帧尾一起入队。Hub 的即时请求只在 DMA 已经启动时返回成功。 */
static bool enqueue_frame(link_uart *link, const char *body, size_t body_len,
                          const char *suffix, size_t suffix_len, uint32_t *started_ms)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    uint16_t pending = (uint16_t)(link->tx_head - link->tx_tail);
    bool queued = body_len + suffix_len <= LINK_TX_RING_SIZE - pending &&
                  (started_ms == NULL || pending == 0U);
    if (queued)
    {
        if (started_ms != NULL)
        {
            // 空队列从头写，使即时请求能由一次连续 DMA 发出。
            link->tx_tail = 0U;
            link->tx_head = 0U;
        }
        append_tx_bytes(link, body, body_len);
        append_tx_bytes(link, suffix, suffix_len);
        link_uart_kick_tx_dma(link);
        if (started_ms != NULL)
        {
            queued = link->tx_dma_len != 0U;
            if (queued)
            {
                *started_ms = HAL_GetTick();
            }
            else
            {
                link->tx_head = link->tx_tail;
            }
        }
    }
    if (primask == 0U)
    {
        __enable_irq();
    }
    return queued;
}

bool link_uart_try_send(link_uart *link, const char *line, uint32_t *started_ms)
{
    size_t length = strlen(line);
    char suffix[LINK_CRC_SUFFIX_LEN];
    if (!link_build_crc_suffix(line, length, suffix))
    {
        return false;
    }
    return enqueue_frame(link, line, length, suffix, sizeof(suffix), started_ms);
}

bool link_uart_send_plain(link_uart *link, const char *line)
{
    size_t length = strlen(line);
    return length <= LINK_LINE_CAPACITY && enqueue_frame(link, line, length, "\n", 1U, NULL);
}
