/**
 * @file    app_hub_node_fsm.c
 * @brief   F767 Hub 单路从节点应答超时裁决与请求发送状态机实现。
 */

#include "app_hub_node_fsm.h"
#include "app_hub_pc.h"
#include "app_hub_reply.h"
#include <stdio.h>

#define HUB_MAX_TIMEOUTS            5U      // 连续超时达到上限后退回 PING 重新握手。
#define HUB_TX_RETRY_MS             5U      // 发送启动失败后的重试间隔 (ms)。
#define HUB_TX_START_TIMEOUT_MS     30U     // 单次请求等待 DMA 启动超时 (ms)。

bool app_hub_node_check_timeout(hub_node *node, hub_node_stats *stats, uint32_t timeout_check_ms)
{
    if (node->state != hub_node_waiting_reply)
    {
        return false;
    }
    if (timeout_check_ms - node->sent_ms < HUB_RESPONSE_TIMEOUT_MS)
    {
        return true;
    }

    node->state = hub_node_idle;
    if (stats != NULL && stats->timeouts < UINT32_MAX)
    {
        ++stats->timeouts;
    }

    app_hub_pc_log_event(node->active_is_cmd ? "CMD_TIMEOUT" : "TIMEOUT", node->node, node->seq);
    node->active_is_cmd = false;

    ++node->timeout_count;
    if (node->timeout_count >= HUB_MAX_TIMEOUTS)
    {
        node->probed = false;
        node->timeout_count = 0U;
        app_hub_store_invalidate_node(node->node);
    }
    return false;
}

/**
 * @brief  处理空闲请求入队与待发态启动超时保护，返回本轮是否允许尝试发送。
 */
static bool prepare_tx_pending(hub_node *node, hub_node_stats *stats,
                               uint32_t now_ms, bool link_ready)
{
    if (node->state == hub_node_idle)
    {
        uint32_t poll_ms = app_hub_store_get_poll_ms();
        bool poll_due = (now_ms - node->last_request_ms >= poll_ms);
        if (!link_ready || (!node->cmd_pending && !poll_due))
        {
            return false;
        }
        ++node->seq;
        node->tx_pending_since_ms = now_ms;
        if (node->cmd_pending)
        {
            node->cmd_pending = false;
            node->active_is_cmd = true;
        }
        else
        {
            node->active_is_cmd = false;
            node->last_request_ms = now_ms;
        }
        node->state = hub_node_tx_pending;
        return true;
    }

    if (now_ms - node->tx_pending_since_ms >= HUB_TX_START_TIMEOUT_MS)
    {
        node->state = hub_node_idle;
        node->probed = false;
        if (stats != NULL && stats->tx_errors < UINT32_MAX)
        {
            ++stats->tx_errors;
        }
        app_hub_pc_log_event(node->active_is_cmd ? "CMD_TX_ERR" : "TX_ERR",
                             node->node, node->seq);
        node->active_is_cmd = false;
        return false;
    }

    return link_ready && (now_ms - node->last_tx_attempt_ms >= HUB_TX_RETRY_MS);
}

void app_hub_node_step_tx(hub_node *node, hub_node_stats *stats, uint32_t now_ms,
                          char *line, size_t line_size)
{
    bool link_ready = !node->link.rx_restart_needed;
    if (!prepare_tx_pending(node, stats, now_ms, link_ready))
    {
        return;
    }

    node->last_tx_attempt_ms = now_ms;
    int len = node->active_is_cmd
              ? snprintf(line, line_size, "CMD,%u,%u,%s",
                         (unsigned)node->node, (unsigned)node->seq, node->cmd_action)
              : snprintf(line, line_size, "%s,%u,%u",
                         node->probed ? "GET" : "PING",
                         (unsigned)node->node, (unsigned)node->seq);

    if (len > 0 && (size_t)len < line_size && link_uart_try_send(&node->link, line, &node->sent_ms))
    {
        node->state = hub_node_waiting_reply;
    }
}
