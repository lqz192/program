/**
 * @file    app_hub_node.c
 * @brief   F767 Hub 单路从节点超时管理与轮询调度状态机实现。
 */

#include "app_hub_node.h"
#include "app_hub_pc.h"
#include "app_hub_reply.h"
#include <stdio.h>

#define HUB_POLL_PERIOD_MS          100U    // 单路节点轮询周期 (ms)。
#define HUB_MAX_TIMEOUTS            5U      // 连续超时达到上限后退回 PING 重新握手。
#define HUB_TX_RETRY_MS             5U      // 发送启动失败后的重试间隔 (ms)。
#define HUB_TX_START_TIMEOUT_MS     30U     // 单次请求等待 DMA 启动超时 (ms)。

void app_hub_node_init(hub_node *node, UART_HandleTypeDef *uart, uint16_t node_id,
                       uint32_t init_lead_ms, uint32_t now_ms)
{
    node->node = node_id;
    node->seq = 0U;
    node->last_request_ms = now_ms - init_lead_ms;
    node->last_tx_attempt_ms = 0U;
    node->sent_ms = 0U;
    node->state = hub_node_idle;
    node->probed = false;
    node->timeout_count = 0U;
    if (!link_uart_start(&node->link, uart))
    {
        app_hub_pc_log_event("RX_START_ERR", node->node, node->seq);
    }
}

void app_hub_node_service(hub_node *node)
{
    char line[LINK_LINE_CAPACITY];
    uint32_t timeout_check_ms = HAL_GetTick();  // 记录开始检查接收队列的时刻。

    app_hub_process_replies(node, line);

    bool link_ready = !node->link.rx_restart_needed;
    uint32_t now_ms = HAL_GetTick();

    if (node->state == hub_node_waiting_reply)
    {
        if (timeout_check_ms - node->sent_ms < HUB_RESPONSE_TIMEOUT_MS)
        {
            return;
        }
        node->state = hub_node_idle;
        ++node->timeout_count;
        if (node->timeout_count >= HUB_MAX_TIMEOUTS)
        {
            node->probed = false;  // 多次超时退回 PING 握手。
            node->timeout_count = 0U;
        }
        app_hub_pc_log_event("TIMEOUT", node->node, node->seq);
    }

    if (node->state == hub_node_idle)
    {
        if (!link_ready || now_ms - node->last_request_ms < HUB_POLL_PERIOD_MS)
        {
            return;
        }
        ++node->seq;
        node->last_request_ms = now_ms;
        node->state = hub_node_tx_pending;
    }
    else
    {
        if (now_ms - node->last_request_ms >= HUB_TX_START_TIMEOUT_MS)
        {
            node->state = hub_node_idle;
            node->probed = false;
            app_hub_pc_log_event("TX_ERR", node->node, node->seq);
            return;
        }
        if (!link_ready || now_ms - node->last_tx_attempt_ms < HUB_TX_RETRY_MS)
        {
            return;
        }
    }

    node->last_tx_attempt_ms = now_ms;
    snprintf(line, sizeof(line), "%s,%u,%u", node->probed ? "GET" : "PING",
             (unsigned)node->node, (unsigned)node->seq);
    if (link_uart_try_send(&node->link, line, &node->sent_ms))
    {
        node->state = hub_node_waiting_reply;
    }
}
