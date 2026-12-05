/**
 * @file    link_uart_internal.h
 * @brief   F767 Hub UART 缓冲层、DMA 收发层与链路入口之间的内部接口。
 */

#ifndef LINK_UART_INTERNAL_H
#define LINK_UART_INTERNAL_H

#include "link_uart.h"

/**
 * @brief  重新挂载 UART 循环空闲中断 DMA 接收。
 */
bool link_uart_rx_start(link_uart *link);

/**
 * @brief  将串口接收字节暂存到环形队列，遇到换行后提交时间戳。
 */
void link_uart_rx_push(link_uart *link, const uint8_t *data, uint16_t length, uint32_t event_ms);

/**
 * @brief  从接收环形队列装配并提取一条完整 ASCII 行。
 */
bool link_uart_rx_pop_line(link_uart *link, char line[LINK_LINE_CAPACITY], uint32_t *received_ms);

/**
 * @brief  处理接收侧 UART/DMA 错误并按需重挂接收 DMA。
 */
void link_uart_rx_on_error(link_uart *link);

/**
 * @brief  检查发送队列并在发送通道空闲时启动下一段 DMA 传输。
 */
void link_uart_kick_tx_dma(link_uart *link);

/**
 * @brief  在开中断环境下请求停止发送 UART 与关联 TX DMA 硬件通道。
 */
bool link_uart_tx_abort_hw(link_uart *link);

/**
 * @brief  在关中断临界区内确认底层发送 DMA 与 UART 硬件已完全空闲。
 */
bool link_uart_tx_hw_idle(link_uart *link);

/**
 * @brief  处理发送侧故障并恢复发送队列状态。
 */
void link_uart_tx_on_error(link_uart *link);

#endif  /* LINK_UART_INTERNAL_H */
