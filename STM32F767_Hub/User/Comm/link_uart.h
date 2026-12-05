/**
 * @file    link_uart.h
 * @brief   基于 UART DMA + IDLE + 双环形队列与 CRC-16 校验的板间通信接口。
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
#define LINK_RX_TS_SIZE     64U   // 接收换行时间戳队列容量（必须为 2 的幂）。

/**
 * @brief  单路 UART 的 DMA 与双环形队列收发上下文。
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
    uint32_t rx_ts_ring[LINK_RX_TS_SIZE];
    volatile uint16_t ts_head;
    volatile uint16_t ts_tail;
    char line[LINK_LINE_CAPACITY];
    uint16_t used;
    bool discard;
    bool rx_drop_until_lf;              // 当前行已溢出，等待换行后重新接收。
    volatile uint32_t rx_overflow_count;// 因字节或时间戳队列满而丢弃的行数。
    bool rx_enabled;
    volatile bool rx_restart_needed;
    uint32_t last_restart_ms;
    uint8_t tx_ring[LINK_TX_RING_SIZE];
    volatile uint16_t tx_head;
    volatile uint16_t tx_tail;
    volatile uint16_t tx_dma_len;
    volatile bool tx_recover_needed;    // 发送出错或超时待主循环恢复。
    volatile bool tx_recovering;        // 主循环正在中止恢复，阻塞中断启动下一笔 DMA。
    volatile bool tx_retry_needed;
    volatile uint32_t tx_failed_ms;
    volatile uint32_t tx_deadline_ms;   // 当前 DMA 发送段的截止时刻，单位 ms。
    volatile uint32_t tx_stall_count;   // 因发送超时而成功恢复的累计次数。
    volatile bool tx_timed_out;
} link_uart;

/**
 * @brief  初始化收发上下文并启动循环 DMA + IDLE 接收。
 * @param  link 链路上下文指针。
 * @param  uart HAL UART 句柄。
 * @retval true 成功；false 失败。
 */
bool link_uart_start(link_uart *link, UART_HandleTypeDef *uart);

/**
 * @brief  仅初始化发送队列上下文（供纯发送调试串口使用）。
 * @param  link 链路上下文指针。
 * @param  uart HAL UART 句柄。
 */
void link_uart_init_tx_only(link_uart *link, UART_HandleTypeDef *uart);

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
 * @brief  从接收环形队列取出一行完整数据并推进低频恢复与发送。
 * @param  link        链路上下文指针。
 * @param  line        输出缓冲区，容量至少为 LINK_LINE_CAPACITY。
 * @param  received_ms 输出最近一次接收时间戳（可为 NULL）。
 * @retval true 成功提取一行；false 暂无完整行。
 */
bool link_uart_take(link_uart *link, char line[LINK_LINE_CAPACITY], uint32_t *received_ms);

/**
 * @brief  轮询推进发送环形队列的 DMA 传输（供纯发送链路使用）。
 * @param  link 链路上下文指针。
 */
void link_uart_poll_tx(link_uart *link);

/**
 * @brief  空闲时立即附加 CRC 校验尾并启动整条请求；失败时不保留请求。
 * @param  link       链路上下文指针。
 * @param  line       待发送协议正文。
 * @param  started_ms 输出实际启动发送时刻（可为 NULL）。
 * @retval true 请求已成功启动 DMA 发送；false 队列非空或发送忙碌。
 */
bool link_uart_try_send(link_uart *link, const char *line, uint32_t *started_ms);

/**
 * @brief  仅追加换行符并写入发送队列异步发送（供 PC 调试口输出纯文本）。
 * @param  link 链路上下文指针。
 * @param  line 待发送文本。
 * @retval true 成功入队；false 队列已满。
 */
bool link_uart_send_plain(link_uart *link, const char *line);

#endif  /* LINK_UART_H */
