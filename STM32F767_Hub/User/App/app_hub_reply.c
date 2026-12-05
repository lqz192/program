/**
 * @file    app_hub_reply.c
 * @brief   F767 Hub 从节点应答解析、数据入库与上位机按模式转发实现。
 */

#include "app_hub_reply.h"
#include "app_hub_parser.h"
#include "app_hub_pc.h"
#include <stdio.h>
#include <string.h>

void app_hub_process_replies(hub_node *node, char line[LINK_LINE_CAPACITY])
{
    uint32_t received_ms = 0U;
    link_frame reply;
    hub_node_stats *stats = app_hub_store_node_stats(node->node);

    while (link_uart_take(&node->link, line, &received_ms))
    {
        if (!link_parse(line, &reply))
        {
            if (stats != NULL && stats->bad_frames < UINT32_MAX)
            {
                ++stats->bad_frames;
            }
            continue;
        }

        if (node->state != hub_node_waiting_reply ||
            received_ms - node->sent_ms >= HUB_RESPONSE_TIMEOUT_MS ||
            reply.node != node->node || reply.seq != node->seq)
        {
            continue;
        }

        bool is_ack = node->active_is_cmd && strcmp(reply.type, "ACK") == 0 &&
                      reply.payload != NULL;
        bool is_pong = !node->active_is_cmd && !node->probed &&
                       strcmp(reply.type, "PONG") == 0 && reply.payload == NULL;
        bool is_data = !node->active_is_cmd && node->probed &&
                       strcmp(reply.type, "DATA") == 0 &&
                       reply.payload != NULL && strchr(reply.payload, '|') != NULL;
        if (!is_ack && !is_pong && !is_data)
        {
            continue;
        }

        node->state = hub_node_idle;
        node->timeout_count = 0U;

        if (stats != NULL)
        {
            stats->online = true;
            stats->last_rx_hub_ms = received_ms;
            stats->last_rtt_ms = received_ms - node->sent_ms;
            if (stats->rx_frames < UINT32_MAX)
            {
                ++stats->rx_frames;
            }
        }

        if (is_ack)
        {
            node->active_is_cmd = false;
            char ack_msg[64];
            (void)snprintf(ack_msg, sizeof(ack_msg), "ACK,n=%u,seq=%u,res=%s",
                           (unsigned)reply.node, (unsigned)reply.seq, reply.payload);
            app_hub_pc_send(ack_msg);
            continue;
        }

        node->probed = true;
        if (is_data)
        {
            app_hub_parse_data(node->node, reply.payload, received_ms);
        }

        hub_output_mode mode = app_hub_store_get_mode();
        if (mode == hub_mode_raw || mode == hub_mode_both)
        {
            app_hub_pc_send(line);
        }
    }
}
