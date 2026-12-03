/**
 * @file    link_uart_tx_recover.c
 * @brief   F767 Hub 串口错误后的 TX DMA 流安全终止与队列恢复实现。
 */

#include "link_uart_internal.h"

#define LINK_TX_RETRY_MS    5U
#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

/* 在主循环中确认 TX DMA 流已物理停止后再释放环形队列中的故障帧。 */
static bool recover_tx_frame(link_uart *link)
{
    DMA_HandleTypeDef *dma = link->uart->hdmatx;

    // 禁止 UART 发送请求并终止底层 DMA；HAL_DMA_Abort 需要 SysTick 时基，保持中断开启。
    if (HAL_UART_AbortTransmit(link->uart) != HAL_OK)
    {
        return false;
    }

    if (dma != NULL)
    {
        if (dma->State == HAL_DMA_STATE_BUSY && HAL_DMA_Abort(dma) != HAL_OK)
        {
            return false;
        }
        if (READ_BIT(dma->Instance->CR, DMA_SxCR_EN) != 0U)
        {
            __HAL_DMA_DISABLE_IT(dma, DMA_IT_TC | DMA_IT_HT | DMA_IT_TE | DMA_IT_DME);
            __HAL_DMA_DISABLE_IT(dma, DMA_IT_FE);
            __HAL_DMA_DISABLE(dma);
        }
        if (dma->State != HAL_DMA_STATE_READY &&
            READ_BIT(dma->Instance->CR, DMA_SxCR_EN) == 0U)
        {
            (void)HAL_DMA_Init(dma);
        }
    }

    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    if (!link->tx_recover_needed)
    {
        if (primask == 0U)
        {
            __enable_irq();
        }
        return true;  // 恢复前完成中断已收尾，避免重复推进队尾。
    }

    bool dma_idle = (dma == NULL) ||
                    (READ_BIT(dma->Instance->CR, DMA_SxCR_EN) == 0U &&
                     dma->State == HAL_DMA_STATE_READY &&
                     dma->Lock == HAL_UNLOCKED);
    bool tx_idle = (HAL_UART_GetState(link->uart) & HAL_UART_STATE_BUSY_TX) != HAL_UART_STATE_BUSY_TX;
    if (!dma_idle || !tx_idle)
    {
        if (primask == 0U)
        {
            __enable_irq();
        }
        return false;
    }

    // 确认硬件流已停稳后跳过损坏帧正文，保留换行符使对端重新对齐。
    while (link->tx_tail != link->tx_head &&
           link->tx_ring[link->tx_tail & LINK_TX_RING_MASK] != '\n')
    {
        ++link->tx_tail;
    }
    link->tx_dma_len = 0U;
    link->tx_recover_needed = false;
    link->tx_failed_ms = HAL_GetTick();
    link->tx_retry_needed = true;

    if (primask == 0U)
    {
        __enable_irq();
    }
    return true;
}

void link_uart_tx_on_error(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (link->tx_dma_len > 0U &&
        (HAL_UART_GetState(link->uart) & HAL_UART_STATE_BUSY_TX) != HAL_UART_STATE_BUSY_TX)
    {
        // 中断上下文只标记待恢复，保留 tx_tail 与 tx_dma_len 交由主循环确认停流。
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
    bool recover_due = link->tx_recover_needed &&
                       (!link->tx_retry_needed ||
                        HAL_GetTick() - link->tx_failed_ms >= LINK_TX_RETRY_MS);
    if (primask == 0U)
    {
        __enable_irq();
    }

    if (recover_due && !recover_tx_frame(link))
    {
        primask = __get_PRIMASK();
        __disable_irq();
        if (link->tx_recover_needed)
        {
            link->tx_failed_ms = HAL_GetTick();
            link->tx_retry_needed = true;
        }
        if (primask == 0U)
        {
            __enable_irq();
        }
        return;
    }

    link_uart_kick_tx_dma(link);
}
