/**
 * @file    app_node_cmd.h
 * @brief   F103 从节点本地控制命令与节点专属指令分发接口。
 */

#ifndef APP_NODE_CMD_H
#define APP_NODE_CMD_H

#include "app_node_link.h"

/**
 * @brief  执行来自 Hub 的单条 CMD 指令正文（LOG_ON/LOG_OFF 或节点专属扩展命令）。
 * @param  action 来自 Hub 的指令正文。
 * @retval true 执行成功；false 不支持或执行失败。
 */
bool app_node_cmd_exec(const char *action);

#endif  /* APP_NODE_CMD_H */
