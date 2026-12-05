/**
 * @file    app_node_cmd.c
 * @brief   F103 从节点日志开关与扩展板间指令执行实现。
 */

#include "app_node_cmd.h"
#include "debug_uart.h"
#include <string.h>

static app_node_cmd_fn custom_cmd_handler;  // 当前节点注册的可选专属命令回调。

void app_node_set_cmd_handler(app_node_cmd_fn handler)
{
    custom_cmd_handler = handler;
}

bool app_node_cmd_exec(const char *action)
{
    if (action == NULL)
    {
        return false;
    }
    if (strcmp(action, "LOG_ON") == 0)
    {
        debug_uart_set_sample_log(true);
        return true;
    }
    if (strcmp(action, "LOG_OFF") == 0)
    {
        debug_uart_set_sample_log(false);
        return true;
    }
    if (custom_cmd_handler != NULL)
    {
        return custom_cmd_handler(action);
    }
    return false;
}
