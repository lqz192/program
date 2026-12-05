/**
 * @file    link_uart_tx_recover.c
 * @brief   串口发送错误与超时后的队列恢复及轮询状态机实现。
 */

#include "link_uart_internal.h"

#define LINK_TX_RETRY_MS    5U                      // 超时恢复失败或故障后的退避间隔 (ms)。
#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

/**
 * @brief  在恢复互斥标记保护下停止硬件流并跳过故障帧正文。
 * @note   调用前须已在临界区内将 link->tx_recovering 置为 true。
 */
static bool recover_tx_frame(link_uart *link)
{
    // tx_recovering 已置位，即使开中断期间触发完成回调也不会启动下一笔 DMA。
    bool aborted = link_uart_tx_abort_hw(link);

    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    bool recovered = false;
    if (!link->tx_recover_needed)
    {
        // 开中断或中止前完成回调已正常收尾，保留完整队列状态直接放行后续发送。
        recovered = true;
    }
    else if (aborted && link_uart_tx_hw_idle(link))
    {
        if (link->tx_timed_out && link->tx_stall_count < UINT32_MAX)
        {
            ++link->tx_stall_count;
        }
        link->tx_timed_out = false;

        // 硬件停稳后跳过损坏帧正文，保留结尾换行符使对端从下一帧重新对齐。
        while (link->tx_tail != link->tx_head &&
               link->tx_ring[link->tx_tail & LINK_TX_RING_MASK] != '\n')
        {
            ++link->tx_tail;
        }
        link->tx_dma_len = 0U;
        link->tx_recover_needed = false;
        link->tx_failed_ms = HAL_GetTick();
        link->tx_retry_needed = true;
        recovered = true;
    }
    else
    {
        link->tx_failed_ms = HAL_GetTick();
        link->tx_retry_needed = true;
    }

    link->tx_recovering = false;
    if (primask == 0U)
    {
        __enable_irq();
    }
    return recovered;
}

void link_uart_tx_on_error(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (link->tx_dma_len > 0U &&
        (HAL_UART_GetState(link->uart) & HAL_UART_STATE_BUSY_TX) != HAL_UART_STATE_BUSY_TX)
    {
        // 中断上下文只标记待恢复，避免在关中断路径中阻塞等待 HAL_DMA_Abort 超时。
        link->tx_recover_needed = true;
    }
    if (primask == 0U)
    {
        __enable_irq();
    }
}

void link_uart_poll_tx(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    uint32_t now_ms = HAL_GetTick();
    if (!link->tx_recover_needed && link->tx_dma_len != 0U &&
        (int32_t)(now_ms - link->tx_deadline_ms) >= 0)
    {
        link->tx_recover_needed = true;
        link->tx_timed_out = true;
        link->tx_deadline_ms = now_ms + LINK_TX_RETRY_MS;
    }

    bool recover_due = link->tx_recover_needed &&
                       (!link->tx_retry_needed ||
                        now_ms - link->tx_failed_ms >= LINK_TX_RETRY_MS);
    if (recover_due)
    {
        // 先标记恢复中再开中断，防止完成回调抢跑新传输后被中止逻辑误杀。
        link->tx_recovering = true;
    }
    if (primask == 0U)
    {
        __enable_irq();
    }

    if (recover_due && !recover_tx_frame(link))
    {
        return;
    }

    link_uart_kick_tx_dma(link);
}
