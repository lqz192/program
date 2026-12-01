/**
 * @file    app_hub.h
 * @brief   STM32F767 主控三路 F103 节点轮询调度器接口。
 */

#ifndef APP_HUB_H
#define APP_HUB_H

#include "main.h"

struct link_uart;

/**
 * @brief  初始化三路从节点链路与 PC 调试链路，启动 DMA 接收。
 */
void app_hub_init(void);

/**
 * @brief  主循环轮询任务，负责从节点调度、应答处理与数据转发。
 */
void app_hub_run(void);

/**
 * @brief  按 UART 句柄查找对应的从节点链路（不含 PC 口）。
 */
struct link_uart *app_hub_find_node_link(const UART_HandleTypeDef *uart);

/**
 * @brief  按 UART 句柄查找包含 PC 口在内的链路上下文。
 */
struct link_uart *app_hub_find_uart_link(const UART_HandleTypeDef *uart);

#endif  /* APP_HUB_H */
