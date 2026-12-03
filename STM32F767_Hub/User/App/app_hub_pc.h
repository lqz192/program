/**
 * @file    app_hub_pc.h
 * @brief   F767 Hub 上位机调试输出链路、诊断事件与丢包统计接口。
 */

#ifndef APP_HUB_PC_H
#define APP_HUB_PC_H

#include "link_uart.h"
#include <stdint.h>

/**
 * @brief  初始化连接上位机的纯发送 UART 链路与丢包统计状态。
 */
void app_hub_pc_init(UART_HandleTypeDef *uart, uint32_t now_ms);

/**
 * @brief  轮询推进上位机链路 DMA 发送并周期上报丢包数。
 */
void app_hub_pc_poll(uint32_t now_ms);

/**
 * @brief  向 PC 链路非阻塞发送一行纯文本，队列满时累计丢包计数。
 */
void app_hub_pc_send(const char *line);

/**
 * @brief  格式化并发送从节点链路诊断事件（如 TIMEOUT / TX_ERR / RX_START_ERR）。
 */
void app_hub_pc_log_event(const char *event, uint16_t node_id, uint16_t seq);

/**
 * @brief  获取 PC 输出链路上下文指针（供 HAL 回调路由使用）。
 */
link_uart *app_hub_pc_link(void);

#endif  /* APP_HUB_PC_H */
