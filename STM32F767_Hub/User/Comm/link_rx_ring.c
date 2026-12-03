/**
 * @file    link_rx_ring.c
 * @brief   F767 Hub 软件接收环形队列、时间戳队列与 ASCII 行装配实现。
 */

#include "link_uart_internal.h"
#include <string.h>

#define LINK_RX_RING_MASK   (LINK_RX_RING_SIZE - 1U)
#define LINK_RX_TS_MASK     (LINK_RX_TS_SIZE - 1U)

void link_uart_rx_push(link_uart *link, const uint8_t *data, uint16_t length, uint32_t event_ms)
{
    for (uint16_t i = 0U; i < length; ++i)
    {
        uint8_t byte = data[i];
        bool end_of_line = byte == '\n';
        if (link->rx_drop_until_lf)
        {
            link->rx_drop_until_lf = !end_of_line;
            continue;
        }

        uint16_t used = (uint16_t)(link->rx_write - link->rx_tail);
        if (used >= LINK_RX_RING_SIZE ||
            (end_of_line && (uint16_t)(link->ts_head - link->ts_tail) >= LINK_RX_TS_SIZE))
        {
            // 只撤销当前未提交的行，主循环仍可读取先前排队的完整行。
            link->rx_write = link->rx_head;
            link->rx_drop_until_lf = !end_of_line;
            if (link->rx_overflow_count < UINT32_MAX)
            {
                ++link->rx_overflow_count;
            }
            continue;
        }

        link->rx_ring[link->rx_write & LINK_RX_RING_MASK] = byte;
        ++link->rx_write;
        if (end_of_line)
        {
            link->rx_ts_ring[link->ts_head & LINK_RX_TS_MASK] = event_ms;
            ++link->ts_head;
            __DMB();
            link->rx_head = link->rx_write;
        }
    }
}

bool link_uart_rx_pop_line(link_uart *link, char line[LINK_LINE_CAPACITY], uint32_t *received_ms)
{
    while (link->rx_tail != link->rx_head)
    {
        uint8_t byte = link->rx_ring[link->rx_tail & LINK_RX_RING_MASK];
        __DMB();  // 局部副本就绪后，才允许中断复用这个槽位。
        ++link->rx_tail;

        if (byte == '\n')
        {
            uint32_t frame_ms = link->rx_ts_ring[link->ts_tail & LINK_RX_TS_MASK];
            __DMB();
            ++link->ts_tail;
            bool valid_line = (!link->discard && link->used != 0U);
            if (valid_line)
            {
                link->line[link->used] = '\0';
                memcpy(line, link->line, (size_t)link->used + 1U);
                if (received_ms != NULL)
                {
                    *received_ms = frame_ms;
                }
            }
            link->used = 0U;
            link->discard = false;
            if (valid_line)
            {
                return true;
            }
        }
        else if (byte != '\r' && !link->discard)
        {
            if (byte < 32U || byte > 126U || link->used >= LINK_LINE_CAPACITY - 1U)
            {
                link->discard = true;
            }
            else
            {
                link->line[link->used++] = (char)byte;
            }
        }
    }

    return false;
}
