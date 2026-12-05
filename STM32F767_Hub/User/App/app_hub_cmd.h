/**
 * @file    app_hub_cmd.h
 * @brief   F767 Hub 上位机串口控制指令解析与路由接口。
 */

#ifndef APP_HUB_CMD_H
#define APP_HUB_CMD_H

#include "app_hub_node.h"
#include <stddef.h>

/**
 * @brief  消费并执行 PC 接收队列中的全部控制命令。
 */
void app_hub_cmd_poll(hub_node *nodes, size_t node_count);

#endif  /* APP_HUB_CMD_H */
