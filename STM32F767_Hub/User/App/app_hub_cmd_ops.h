/**
 * @file    app_hub_cmd_ops.h
 * @brief   F767 Hub 上位机 ASCII 控制指令各子命令执行接口。
 */

#ifndef APP_HUB_CMD_OPS_H
#define APP_HUB_CMD_OPS_H

#include "app_hub_node.h"
#include <stddef.h>

/**
 * @brief  向上位机输出配置行与各路节点通信健康统计。
 */
void app_hub_cmd_op_status(const hub_node *nodes, size_t node_count);

/**
 * @brief  向节点 2 下发编码器零点清零指令。
 */
void app_hub_cmd_op_enc_zero(hub_node *nodes, size_t node_count);

/**
 * @brief  切换上位机输出模式 (RAW / SUMMARY / BOTH)。
 */
void app_hub_cmd_op_mode(const char *mode_arg);

/**
 * @brief  设置全局轮询与汇总周期 (30..5000 ms)。
 */
void app_hub_cmd_op_rate(const char *rate_arg);

/**
 * @brief  动态开启或关闭指定从节点轮询。
 */
void app_hub_cmd_op_node(hub_node *nodes, size_t node_count,
                         const char *node_arg, const char *en_arg);

/**
 * @brief  向指定从节点排队发送单条扩展板间指令。
 */
void app_hub_cmd_op_send(hub_node *nodes, size_t node_count,
                         const char *node_arg, const char *action);

#endif  /* APP_HUB_CMD_OPS_H */
