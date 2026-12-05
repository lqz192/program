/**
 * @file    app_node_cache.c
 * @brief   F103 从节点双槽传感器采样缓存与调试串口输出实现。
 */

#include "app_node_cache.h"
#include "debug_uart.h"
#include "main.h"
#include <stdarg.h>
#include <stdio.h>

#define NODE_SAMPLE_EXPIRE_MS   500U    // 缓存样本有效期 (ms)，超时后上报 "NA"。
#define NODE_SAMPLE_TEXT_SIZE   96U     // 单槽位缓存文本最大长度（含 NUL）。

/**
 * @brief  单槽采样缓存记录。
 */
typedef struct
{
    char text[NODE_SAMPLE_TEXT_SIZE];   // 传感器文本（不含换行），空串表示无效。
    uint32_t sample_ms;                 // 最近一次更新的时间戳。
} node_sample_record;

static node_sample_record records[2];   // 两路传感器的最新采样缓存。

const char *app_node_sample_text(node_slot slot, uint32_t now_ms)
{
    if (slot > node_second ||
        records[slot].text[0] == '\0' ||
        now_ms - records[slot].sample_ms > NODE_SAMPLE_EXPIRE_MS)
    {
        return "NA";
    }
    return records[slot].text;
}

void app_node_sample_publish(node_slot slot, const char *fmt, ...)
{
    if (slot > node_second || fmt == NULL)
    {
        return;
    }

    va_list args;
    va_start(args, fmt);
    int length = vsnprintf(records[slot].text, sizeof(records[slot].text), fmt, args);
    va_end(args);

    if (length <= 0 || (size_t)length >= sizeof(records[slot].text))
    {
        records[slot].text[0] = '\0';  // 格式化失败或超长时置无效，防止截断脏数据外发。
        return;
    }

    records[slot].sample_ms = HAL_GetTick();
    debug_uart_log_sample(records[slot].text);
}

void app_node_sample_clear(node_slot slot, const char *err_line)
{
    if (slot <= node_second)
    {
        records[slot].text[0] = '\0';  // 传感器出错时立即撤销旧缓存。
    }
    send_line(err_line);
}
