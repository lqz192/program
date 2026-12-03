/**
 * @file    app_hub_pc.c
 * @brief   F767 Hub 上位机调试输出链路、诊断事件与丢包统计实现。
 */

#include "app_hub_pc.h"
#include <stdio.h>

#define HUB_DROP_REPORT_MS  1000U   // 上报 PC 串口发送丢包计数的时间间隔 (ms)。

static link_uart pc_link;           // 连接 PC 调试助手的非阻塞发送链路。
static uint32_t pc_tx_drop_count;
static uint32_t last_drop_report_ms;

// 报告上一次成功排入报告后，因 PC 队列空间不足而丢弃的行数。
static void report_pc_drops(uint32_t now_ms)
{
    if (pc_tx_drop_count == 0U || now_ms - last_drop_report_ms < HUB_DROP_REPORT_MS)
    {
        return;
    }

    last_drop_report_ms = now_ms;
    char line[40];
    snprintf(line, sizeof(line), "PC_TX_DROP count=%lu", (unsigned long)pc_tx_drop_count);
    if (link_uart_send_plain(&pc_link, line))
    {
        pc_tx_drop_count = 0U;
    }
}

void app_hub_pc_init(UART_HandleTypeDef *uart, uint32_t now_ms)
{
    link_uart_init_tx_only(&pc_link, uart);
    pc_tx_drop_count = 0U;
    last_drop_report_ms = now_ms;
}

void app_hub_pc_poll(uint32_t now_ms)
{
    link_uart_poll_tx(&pc_link);
    report_pc_drops(now_ms);
}

void app_hub_pc_send(const char *line)
{
    if (!link_uart_send_plain(&pc_link, line) && pc_tx_drop_count < UINT32_MAX)
    {
        ++pc_tx_drop_count;
    }
}

void app_hub_pc_log_event(const char *event, uint16_t node_id, uint16_t seq)
{
    char line[48];
    int length = snprintf(line, sizeof(line), "%s n=%u seq=%u",
                          event, (unsigned)node_id, (unsigned)seq);
    if (length > 0 && (size_t)length < sizeof(line))
    {
        app_hub_pc_send(line);
    }
}

link_uart *app_hub_pc_link(void)
{
    return &pc_link;
}
