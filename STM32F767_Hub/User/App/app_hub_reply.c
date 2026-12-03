/**
 * @file    app_hub_reply.c
 * @brief   F767 Hub 从节点应答解析、协议校验与 PC 转发实现。
 */

#include "app_hub_reply.h"
#include "app_hub_pc.h"
#include <string.h>

void app_hub_process_replies(hub_node *node, char line[LINK_LINE_CAPACITY])
{
    uint32_t received_ms = 0U;
    link_frame reply;

    while (link_uart_take(&node->link, line, &received_ms))
    {
        if (node->state == hub_node_waiting_reply &&
            received_ms - node->sent_ms < HUB_RESPONSE_TIMEOUT_MS &&
            link_parse(line, &reply) &&
            reply.node == node->node && reply.seq == node->seq)
        {
            bool is_pong = !node->probed && strcmp(reply.type, "PONG") == 0 && reply.payload == NULL;
            bool is_data = node->probed && strcmp(reply.type, "DATA") == 0 &&
                           reply.payload != NULL && strchr(reply.payload, '|') != NULL;
            if (is_pong || is_data)
            {
                node->state = hub_node_idle;
                node->probed = true;
                node->timeout_count = 0U;
                app_hub_pc_send(line);  // 转发剥离校验尾的合法数据至上位机。
            }
        }
    }
}
