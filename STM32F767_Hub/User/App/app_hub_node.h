/**
 * @file    app_hub_node.h
 * @brief   F767 Hub 单路从节点状态机、CMD 投递与请求调度接口。
 */

#ifndef APP_HUB_NODE_H
#define APP_HUB_NODE_H

#include "app_hub_store.h"
#include "link_uart.h"
#include <stdbool.h>
#include <stdint.h>

#define HUB_NODE_CMD_CAP    32U

/**
 * @brief  单路从节点请求调度状态。
 */
typedef enum
{
    hub_node_idle = 0,          // 空闲态，等待下一轮轮询或指令下发。
    hub_node_tx_pending,        // Hub 持有请求，等待下次启动尝试。
    hub_node_waiting_reply      // 请求已发出，等待从节点应答。
} hub_node_state;

/**
 * @brief  单路从节点链路调度上下文。
 */
typedef struct
{
    link_uart link;                 // 链路收发上下文。
    uint16_t node;                  // 目标节点编号。
    uint16_t seq;                   // 请求序号。
    uint32_t last_request_ms;       // 上次发起常规轮询周期的时间戳。
    uint32_t tx_pending_since_ms;   // 本轮进入待发送态的起点，用于判断 30 ms 启动超时。
    uint32_t last_tx_attempt_ms;    // 上次尝试启动 DMA 的时刻（控制 5 ms 重试节拍）。
    uint32_t sent_ms;               // 本轮请求实际启动发送的时间戳。
    hub_node_state state;           // 当前请求/等待状态。
    bool probed;                    // true 表示握手成功进入 GET 模式；false 处于 PING 探测阶段。
    uint8_t timeout_count;          // 连续超时计数器。
    bool cmd_pending;               // true 表示存在排队待发的板间控制命令。
    bool active_is_cmd;             // true 表示当前在途请求为 CMD。
    char cmd_action[HUB_NODE_CMD_CAP];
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

/**
 * @brief  向指定节点排队一条板间控制命令，将在下一空闲时隙发出。
 */
bool app_hub_node_queue_cmd(hub_node *node, const char *action);

/**
 * @brief  动态启停单路节点轮询（停用时立即清状态并作废节点缓存）。
 */
void app_hub_node_set_enabled(hub_node *node, bool enabled);

#endif  /* APP_HUB_NODE_H */
