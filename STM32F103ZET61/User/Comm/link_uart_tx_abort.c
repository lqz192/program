/**
 * @file    link_uart_tx_abort.c
 * @brief   F103 从节点 UART TX DMA 硬件通道安全停止与空闲检查实现。
 */

#include "link_uart_internal.h"

bool link_uart_tx_abort_hw(link_uart *link)
{
    DMA_HandleTypeDef *dma = link->uart->hdmatx;

    // HAL_UART_AbortTransmit / HAL_DMA_Abort 依赖 SysTick 时基，调用方需保持中断开启。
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
        if (READ_BIT(dma->Instance->CCR, DMA_CCR_EN) != 0U)
        {
            __HAL_DMA_DISABLE_IT(dma, DMA_IT_TC | DMA_IT_HT | DMA_IT_TE);
            __HAL_DMA_DISABLE(dma);
        }
        if (dma->State != HAL_DMA_STATE_READY &&
            READ_BIT(dma->Instance->CCR, DMA_CCR_EN) == 0U)
        {
            (void)HAL_DMA_Init(dma);
        }
    }

    return true;
}

bool link_uart_tx_hw_idle(link_uart *link)
{
    DMA_HandleTypeDef *dma = link->uart->hdmatx;
    bool dma_idle = (dma == NULL) ||
                    (READ_BIT(dma->Instance->CCR, DMA_CCR_EN) == 0U &&
                     dma->State == HAL_DMA_STATE_READY &&
                     dma->Lock == HAL_UNLOCKED);
    bool tx_idle = (HAL_UART_GetState(link->uart) & HAL_UART_STATE_BUSY_TX) != HAL_UART_STATE_BUSY_TX;
    if (!dma_idle || !tx_idle)
    {
        return false;
    }

    if (dma != NULL)
    {
        __HAL_DMA_CLEAR_FLAG(dma, __HAL_DMA_GET_GI_FLAG_INDEX(dma));
    }
    return true;
}
