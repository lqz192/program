/**
 * @file    link_uart.h
 * @brief   F103 从节点基于 UART DMA + IDLE + 环形队列与 CRC-16 的通信接口。
 */

#ifndef LINK_UART_H
#define LINK_UART_H

#include "link_proto.h"
#include "main.h"
#include <stdbool.h>
#include <stdint.h>

#define LINK_RX_DMA_SIZE    256U  // 硬件循环接收 DMA 缓冲区长度（字节）。
#define LINK_RX_RING_SIZE   512U  // 软件接收环形队列容量（字节，必须为 2 的幂）。
#define LINK_TX_RING_SIZE   512U  // 软件发送环形队列容量（字节，必须为 2 的幂）。

/**
 * @brief  单路 UART 的 DMA 与环形队列收发上下文。
 */
typedef struct link_uart
{
    UART_HandleTypeDef *uart;
    uint8_t rx_dma_buf[LINK_RX_DMA_SIZE];
    uint16_t rx_dma_pos;
    uint8_t rx_ring[LINK_RX_RING_SIZE];
    uint16_t rx_write;                  // 中断暂存当前行的写入位置。
    volatile uint16_t rx_head;          // 最后一个已提交换行符之后的位置。
    volatile uint16_t rx_tail;
    char line[LINK_LINE_CAPACITY];
    uint16_t used;
    bool discard;
    bool rx_drop_until_lf;              // 当前行已溢出，等待换行后重新接收。
    volatile uint32_t rx_overflow_count;// 因接收队列满而丢弃的行数。
    volatile bool rx_restart_needed;
    uint32_t last_restart_ms;
    uint8_t tx_ring[LINK_TX_RING_SIZE];
    volatile uint16_t tx_head;
    volatile uint16_t tx_tail;
    volatile uint16_t tx_dma_len;
    volatile bool tx_recover_needed;    // 错误回调或发送超时标记，等待主循环安全停流恢复。
    volatile bool tx_recovering;        // 主循环正在中止恢复，阻塞中断启动下一笔 DMA。
    volatile bool tx_timed_out;         // 标记本次待恢复由发送超时触发，用于统计卡死次数。
    volatile uint32_t tx_deadline_ms;   // 当前 DMA 发送段的截止时刻，单位 ms。
    volatile uint32_t tx_stall_count;   // 因发送超时而成功恢复的累计次数。
    volatile bool tx_retry_needed;
    volatile uint32_t tx_failed_ms;
} link_uart;

/**
 * @brief  初始化收发上下文并启动循环 DMA + IDLE 接收。
 * @param  link 链路上下文指针。
 * @param  uart HAL UART 句柄。
 * @retval true 成功；false 失败。
 */
bool link_uart_start(link_uart *link, UART_HandleTypeDef *uart);

/**
 * @brief  DMA 接收事件回调处理，在 HAL_UARTEx_RxEventCallback 中调用。
 * @param  link 链路上下文指针。
 * @param  size 当前 DMA 接收缓冲区偏移位置。
 */
void link_uart_on_rx_event(link_uart *link, uint16_t size);

/**
 * @brief  DMA 发送完成回调处理，在 HAL_UART_TxCpltCallback 中调用。
 * @param  link 链路上下文指针。
 */
void link_uart_on_tx_cplt(link_uart *link);

/**
 * @brief  UART 错误回调处理，在 HAL_UART_ErrorCallback 中调用。
 * @param  link 链路上下文指针。
 */
void link_uart_on_error(link_uart *link);

/**
 * @brief  从接收环形队列取出一行完整数据并推进接收恢复与发送超时检查。
 * @param  link 链路上下文指针。
 * @param  line 输出缓冲区，容量至少为 LINK_LINE_CAPACITY。
 * @retval true 成功提取一行；false 暂无完整行。
 */
bool link_uart_take(link_uart *link, char line[LINK_LINE_CAPACITY]);

/**
 * @brief  检查发送 DMA 是否超时卡死并推进待发队列传输。
 * @param  link 链路上下文指针。
 */
void link_uart_poll_tx(link_uart *link);

/**
 * @brief  为数据帧追加 *XXXX CRC-16 校验尾与换行符，并写入发送队列异步发送。
 * @param  link 链路上下文指针。
 * @param  line 待发送协议文本（不含校验尾与换行符）。
 * @retval true 成功入队；false 队列已满或参数非法。
 */
bool link_uart_send(link_uart *link, const char *line);

#endif  /* LINK_UART_H */
