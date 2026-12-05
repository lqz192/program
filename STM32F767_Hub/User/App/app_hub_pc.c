/**
 * @file    app_hub_pc.c
 * @brief   F767 Hub 上位机串口双向收发、诊断事件与丢包统计实现。
 */

#include "app_hub_pc.h"
#include <stdio.h>

#define HUB_DROP_REPORT_MS  1000U   // 上报 PC 串口发送丢包计数的时间间隔 (ms)。

static link_uart pc_link;           // 连接 PC 调试助手的非阻塞收发链路。
static uint32_t pc_tx_drop_count;
static uint32_t total_pc_drop_count;
static uint32_t last_drop_report_ms;

/**
 * @brief  周期上报自上次发送成功以来因发送队列满而丢弃的行数。
 */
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
    pc_tx_drop_count = 0U;
    total_pc_drop_count = 0U;
    last_drop_report_ms = now_ms;
    if (!link_uart_start(&pc_link, uart))
    {
        app_hub_pc_send("PC_RX_START_ERR");
    }
}

void app_hub_pc_poll(uint32_t now_ms)
{
    link_uart_poll_tx(&pc_link);
    report_pc_drops(now_ms);
}

bool app_hub_pc_take(char line[LINK_LINE_CAPACITY])
{
    return link_uart_take(&pc_link, line, NULL);
}

void app_hub_pc_send(const char *line)
{
    if (!link_uart_send_plain(&pc_link, line))
    {
        if (pc_tx_drop_count < UINT32_MAX)
        {
            ++pc_tx_drop_count;
        }
        if (total_pc_drop_count < UINT32_MAX)
        {
            ++total_pc_drop_count;
        }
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

uint32_t app_hub_pc_drop_count(void)
{
    return total_pc_drop_count;
}

void app_hub_pc_reset_stats(void)
{
    pc_tx_drop_count = 0U;
    total_pc_drop_count = 0U;
    pc_link.rx_overflow_count = 0U;
    pc_link.tx_stall_count = 0U;
}

link_uart *app_hub_pc_link(void)
{
    return &pc_link;
}
