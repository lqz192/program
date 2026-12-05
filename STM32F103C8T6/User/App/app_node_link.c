/**
 * @file    app_node_link.c
 * @brief   F103 从节点板间协议初始化、轮询解析与应答发送实现。
 */

#include "app_node_cache.h"
#include "app_node_cmd.h"
#include "link_uart.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

static link_uart node_link;                     // 板间协议串口 (USART2) 收发上下文。
static volatile uint32_t node_tx_drop_count;    // 本次启动以来未能入队的应答数，可在调试器中查看。
static uint16_t local_node;                     // 本机节点编号。

link_uart *app_node_link_uart(void)
{
    return &node_link;
}

void app_node_link_init(uint16_t node_id)
{
    node_tx_drop_count = 0U;
    local_node = node_id;
    (void)link_uart_start(&node_link, &huart2);
}

void app_node_link_run(void)
{
    char line[LINK_LINE_CAPACITY];
    link_frame request;

    if (!link_uart_take(&node_link, line) || !link_parse(line, &request))
    {
        return;
    }
    if (request.node != local_node)
    {
        return;
    }

    int length = 0;
    if (strcmp(request.type, "PING") == 0 && request.payload == NULL)
    {
        length = snprintf(line, sizeof(line), "PONG,%u,%u",
                          (unsigned)local_node, (unsigned)request.seq);
    }
    else if (strcmp(request.type, "GET") == 0 && request.payload == NULL)
    {
        uint32_t now_ms = HAL_GetTick();
        length = snprintf(line, sizeof(line), "DATA,%u,%u,%s|%s",
                          (unsigned)local_node, (unsigned)request.seq,
                          app_node_sample_text(node_first, now_ms),
                          app_node_sample_text(node_second, now_ms));
    }
    else if (strcmp(request.type, "CMD") == 0 && request.payload != NULL)
    {
        bool ok = app_node_cmd_exec(request.payload);
        length = snprintf(line, sizeof(line), "ACK,%u,%u,%s",
                          (unsigned)local_node, (unsigned)request.seq, ok ? "OK" : "ERR");
    }
    else
    {
        return;
    }

    if (length > 0 && (size_t)length < sizeof(line) &&
        !link_uart_send(&node_link, line) && node_tx_drop_count < UINT32_MAX)
    {
        ++node_tx_drop_count;
    }
}
