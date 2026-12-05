/**
 * @file    app_hub_pc.h
 * @brief   F767 Hub 上位机串口双向收发、诊断事件与丢包统计接口。
 */

#ifndef APP_HUB_PC_H
#define APP_HUB_PC_H

#include "link_uart.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  初始化连接上位机的双向 UART DMA 链路与丢包统计状态。
 */
void app_hub_pc_init(UART_HandleTypeDef *uart, uint32_t now_ms);

/**
 * @brief  轮询推进上位机链路 DMA 发送并周期上报丢包数。
 */
void app_hub_pc_poll(uint32_t now_ms);

/**
 * @brief  从上位机接收环形队列提取一行完整控制指令。
 */
bool app_hub_pc_take(char line[LINK_LINE_CAPACITY]);

/**
 * @brief  向 PC 链路非阻塞发送一行纯文本，队列满时累计丢包计数。
 */
void app_hub_pc_send(const char *line);

/**
 * @brief  格式化并发送从节点链路诊断事件（如 TIMEOUT / TX_ERR / RX_START_ERR）。
 */
void app_hub_pc_log_event(const char *event, uint16_t node_id, uint16_t seq);

/**
 * @brief  读取自启动或上次重置以来累计的 PC 发送丢包总数。
 */
uint32_t app_hub_pc_drop_count(void);

/**
 * @brief  清零 PC 串口链路统计计数。
 */
void app_hub_pc_reset_stats(void);

/**
 * @brief  获取 PC 输出链路上下文指针（供 HAL 回调路由使用）。
 */
link_uart *app_hub_pc_link(void);

#endif  /* APP_HUB_PC_H */
