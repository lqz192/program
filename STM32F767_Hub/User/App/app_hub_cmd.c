/**
 * @file    app_hub_cmd.c
 * @brief   F767 Hub 上位机（USART1）ASCII 控制指令切分与路由实现。
 */

#include "app_hub_cmd.h"
#include "app_hub_cmd_ops.h"
#include "app_hub_pc.h"
#include "app_hub_store.h"
#include <string.h>

/**
 * @brief  按空白字符原地切分命令行，最多提取 3 段参数（第 3 段裁去尾部空白）。
 */
static size_t split_tokens(char *line, char *tokens[3])
{
    size_t count = 0U;
    char *cursor = line;

    while (*cursor != '\0' && count < 3U)
    {
        while (*cursor == ' ' || *cursor == '\t')
        {
            ++cursor;
        }
        if (*cursor == '\0')
        {
            break;
        }
        tokens[count++] = cursor;
        if (count == 3U)
        {
            char *end = cursor + strlen(cursor);
            while (end > cursor && (end[-1] == ' ' || end[-1] == '\t'))
            {
                --end;
            }
            *end = '\0';
            break;
        }
        while (*cursor != '\0' && *cursor != ' ' && *cursor != '\t')
        {
            ++cursor;
        }
        if (*cursor != '\0')
        {
            *cursor++ = '\0';
        }
    }

    return count;
}

/**
 * @brief  解析单条上位机文本行并路由至对应命令处理函数。
 */
static void execute_pc_line(char *line, hub_node *nodes, size_t node_count)
{
    char *tokens[3] = { NULL, NULL, NULL };
    size_t argc = split_tokens(line, tokens);
    if (argc == 0U)
    {
        return;
    }

    const char *op = tokens[0];
    if (argc == 1U && strcmp(op, "HELP") == 0)
    {
        app_hub_pc_send("OK CMDS: HELP|STATUS|RESET_STAT|MODE RAW/SUMMARY/BOTH|"
                        "RATE <ms>|NODE <1..3> ON/OFF|CMD <1..3> <act>|ENC_ZERO");
    }
    else if (argc == 1U && strcmp(op, "STATUS") == 0)
    {
        app_hub_cmd_op_status(nodes, node_count);
    }
    else if (argc == 1U && strcmp(op, "RESET_STAT") == 0)
    {
        app_hub_store_reset_stats();
        app_hub_pc_reset_stats();
        app_hub_pc_send("OK RESET_STAT");
    }
    else if (argc == 1U && strcmp(op, "ENC_ZERO") == 0)
    {
        app_hub_cmd_op_enc_zero(nodes, node_count);
    }
    else if (argc == 2U && strcmp(op, "MODE") == 0)
    {
        app_hub_cmd_op_mode(tokens[1]);
    }
    else if (argc == 2U && strcmp(op, "RATE") == 0)
    {
        app_hub_cmd_op_rate(tokens[1]);
    }
    else if (argc == 3U && strcmp(op, "NODE") == 0)
    {
        app_hub_cmd_op_node(nodes, node_count, tokens[1], tokens[2]);
    }
    else if (argc == 3U && strcmp(op, "CMD") == 0)
    {
        app_hub_cmd_op_send(nodes, node_count, tokens[1], tokens[2]);
    }
    else
    {
        app_hub_pc_send("ERR UNKNOWN_CMD try HELP");
    }
}

void app_hub_cmd_poll(hub_node *nodes, size_t node_count)
{
    char line[LINK_LINE_CAPACITY];
    while (app_hub_pc_take(line))
    {
        execute_pc_line(line, nodes, node_count);
    }
}
