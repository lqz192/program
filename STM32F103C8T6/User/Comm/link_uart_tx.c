/**
 * @file    link_uart_tx.c
 * @brief   F103 从节点 UART 发送环形队列入队与发送接口实现。
 */

#include "link_uart_internal.h"
#include <string.h>

#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

/**
 * @brief  将字节序列写入发送环形队列（调用方须持有临界区保护，支持跨环尾拆分）。
 */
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

bool link_uart_send(link_uart *link, const char *line)
{
    size_t length = strlen(line);
    char suffix[LINK_CRC_SUFFIX_LEN];
    if (!link_build_crc_suffix(line, length, suffix))
    {
        return false;
    }

    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    uint16_t pending = (uint16_t)(link->tx_head - link->tx_tail);
    bool queued = length + sizeof(suffix) <= LINK_TX_RING_SIZE - pending;
    if (queued)
    {
        append_tx_bytes(link, line, length);
        append_tx_bytes(link, suffix, sizeof(suffix));
        link_uart_kick_tx_dma(link);
    }

    if (primask == 0U)
    {
        __enable_irq();
    }
    return queued;
}
