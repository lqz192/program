/**
 * @file    app_hub_node.h
 * @brief   F767 Hub 单路从节点状态机与请求调度接口。
 */

#ifndef APP_HUB_NODE_H
#define APP_HUB_NODE_H

#include "link_uart.h"
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  单路从节点请求调度状态。
 */
typedef enum
{
    hub_node_idle = 0,          // 空闲态，等待下一轮轮询。
    hub_node_tx_pending,        // Hub 持有请求，等待下次启动尝试。
    hub_node_waiting_reply      // 请求已发出，等待从节点应答。
} hub_node_state;

/**
 * @brief  单路从节点链路调度上下文。
 */
typedef struct
{
    link_uart link;             // 链路收发上下文。
    uint16_t node;              // 目标节点编号。
    uint16_t seq;               // 请求序号。
    uint32_t last_request_ms;   // 上次发起请求的时间戳。
    uint32_t last_tx_attempt_ms;
    uint32_t sent_ms;           // 本轮请求实际启动发送的时间戳。
    hub_node_state state;       // 当前请求/等待状态。
    bool probed;                // true 表示握手成功进入 GET 模式；false 处于 PING 探测阶段。
    uint8_t timeout_count;      // 连续超时计数器。
} hub_node;

/**
 * @brief  初始化单路从节点调度上下文并启动对应 UART 接收。
 */
void app_hub_node_init(hub_node *node, UART_HandleTypeDef *uart, uint16_t node_id,
                       uint32_t init_lead_ms, uint32_t now_ms);

/**
 * @brief  推进单路节点的应答接收、超时判断与请求发送调度。
 */
void app_hub_node_service(hub_node *node);

#endif  /* APP_HUB_NODE_H */
