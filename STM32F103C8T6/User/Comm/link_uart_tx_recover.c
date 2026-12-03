/**
 * @file    link_uart_tx_recover.c
 * @brief   F103 从节点发送 DMA 超时卡死检测与硬件恢复实现。
 */

#include "link_uart_internal.h"

#define LINK_TX_RETRY_MS    5U                      // 超时恢复失败或故障后的退避间隔 (ms)。
#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

/* 调用者已屏蔽中断。恢复期间只操作当前链路的发送 DMA。 */
static bool recover_tx_frame(link_uart *link, uint32_t now_ms)
{
    DMA_HandleTypeDef *dma = link->uart->hdmatx;  // 取得 TX DMA 句柄。

    if (HAL_UART_AbortTransmit(link->uart) != HAL_OK)
    {
        return false;  // 尚未停稳，保留队列，稍后继续恢复。
    }

    /* UART 的 DMAT 位可能已经清零，但底层 DMA 句柄仍处于 BUSY。 */
    if (dma->State == HAL_DMA_STATE_BUSY && HAL_DMA_Abort(dma) != HAL_OK)
    {
        return false;
    }

    __HAL_DMA_DISABLE_IT(dma, DMA_IT_TC | DMA_IT_HT | DMA_IT_TE);
    __HAL_DMA_DISABLE(dma);

    if (READ_BIT(dma->Instance->CCR, DMA_CCR_EN) != 0U ||
        dma->State != HAL_DMA_STATE_READY || dma->Lock != HAL_UNLOCKED)
    {
        return false;  // 确认硬件和 HAL 均已释放通道后，才能复用队列。
    }

    __HAL_DMA_CLEAR_FLAG(dma, __HAL_DMA_GET_GI_FLAG_INDEX(dma));

    /* 跳过故障帧剩余正文，留下换行符，让接收端结束可能收到的半帧。 */
    while (link->tx_tail != link->tx_head &&
           link->tx_ring[link->tx_tail & LINK_TX_RING_MASK] != '\n')
    {
        ++link->tx_tail;
    }

    link->tx_dma_len = 0U;         // 允许后续 DMA 段启动。
    link->tx_failed_ms = now_ms;   // 从本次恢复时刻计算重试间隔。
    link->tx_retry_needed = true;  // 沿用已有的发送重试机制。
    return true;
}

void link_uart_tx_on_error(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (link->tx_dma_len > 0U &&
        (HAL_UART_GetState(link->uart) & HAL_UART_STATE_BUSY_TX) != HAL_UART_STATE_BUSY_TX)
    {
        (void)recover_tx_frame(link, HAL_GetTick());  // 停止发送 DMA 后，再处理故障帧。
    }
    if (primask == 0U)
    {
        __enable_irq();
    }
}

void link_uart_poll_tx(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();  // 保存调用前的中断状态。
    __disable_irq();                     // 防止检查超时过程中，TX 完成回调切换到下一段。

    uint32_t now_ms = HAL_GetTick();
    if (link->tx_dma_len != 0U &&
        (int32_t)(now_ms - link->tx_deadline_ms) >= 0)
    {
        /* 若本次停止失败，间隔一段时间再试，避免主循环连续触发。 */
        link->tx_deadline_ms = now_ms + LINK_TX_RETRY_MS;

        if (recover_tx_frame(link, now_ms) && link->tx_stall_count < UINT32_MAX)
        {
            ++link->tx_stall_count;     // 仅统计成功完成的超时恢复。
        }
    }

    if (primask == 0U)
    {
        __enable_irq();                 // 恢复原中断状态。
    }

    link_uart_kick_tx_dma(link);        // 推进正常发送或恢复后的重试。
}
