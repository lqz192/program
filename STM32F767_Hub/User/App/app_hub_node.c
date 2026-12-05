/**
 * @file    app_hub_node.c
 * @brief   F767 Hub 单路从节点生命周期管理、CMD 排队与轮询入口实现。
 */

#include "app_hub_node.h"
#include "app_hub_node_fsm.h"
#include "app_hub_pc.h"
#include "app_hub_reply.h"
#include <string.h>

void app_hub_node_init(hub_node *node, UART_HandleTypeDef *uart, uint16_t node_id,
                       uint32_t init_lead_ms, uint32_t now_ms)
{
    node->node = node_id;
    node->seq = 0U;
    node->last_request_ms = now_ms - init_lead_ms;
    node->tx_pending_since_ms = 0U;
    node->last_tx_attempt_ms = 0U;
    node->sent_ms = 0U;
    node->state = hub_node_idle;
    node->probed = false;
    node->timeout_count = 0U;
    node->cmd_pending = false;
    node->active_is_cmd = false;
    node->cmd_action[0] = '\0';
    if (!link_uart_start(&node->link, uart))
    {
        app_hub_pc_log_event("RX_START_ERR", node->node, node->seq);
    }
}

bool app_hub_node_queue_cmd(hub_node *node, const char *action)
{
    const hub_node_stats *stats = (node != NULL) ? app_hub_store_node_stats(node->node) : NULL;
    if (stats == NULL || !stats->enabled || action == NULL ||
        node->cmd_pending || node->active_is_cmd)
    {
        return false;
    }

    size_t len = strlen(action);
    if (len == 0U || len >= sizeof(node->cmd_action) ||
        strchr(action, ',') != NULL || strchr(action, '*') != NULL)
    {
        return false;
    }

    memcpy(node->cmd_action, action, len + 1U);
    node->cmd_pending = true;
    return true;
}

void app_hub_node_set_enabled(hub_node *node, bool enabled)
{
    hub_node_stats *stats = (node != NULL) ? app_hub_store_node_stats(node->node) : NULL;
    if (stats == NULL)
    {
        return;
    }

    stats->enabled = enabled;
    if (!enabled)
    {
        node->state = hub_node_idle;
        node->probed = false;
        node->timeout_count = 0U;
        node->cmd_pending = false;
        node->active_is_cmd = false;
        app_hub_store_invalidate_node(node->node);
    }
}

void app_hub_node_service(hub_node *node)
{
    char line[LINK_LINE_CAPACITY];
    uint32_t timeout_check_ms = HAL_GetTick();

    app_hub_process_replies(node, line);

    hub_node_stats *stats = app_hub_store_node_stats(node->node);
    if (app_hub_node_check_timeout(node, stats, timeout_check_ms))
    {
        return;
    }

    if (stats == NULL || !stats->enabled)
    {
        return;
    }

    app_hub_node_step_tx(node, stats, HAL_GetTick(), line, sizeof(line));
}
