/**
 * @file    app_hub_node_fsm.h
 * @brief   F767 Hub 单路从节点超时裁决与请求发送状态机子模块接口。
 */

#ifndef APP_HUB_NODE_FSM_H
#define APP_HUB_NODE_FSM_H

#include "app_hub_node.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief  处理应答等待态超时检测与重握手退避计数。
 * @retval true 仍在等待周期内，本轮应直接返回；false 已进入可发送判断阶段。
 */
bool app_hub_node_check_timeout(hub_node *node, hub_node_stats *stats, uint32_t timeout_check_ms);

/**
 * @brief  推进空闲入队、TX DMA 启动超时检测及请求帧组帧与触发发送。
 */
void app_hub_node_step_tx(hub_node *node, hub_node_stats *stats, uint32_t now_ms,
                          char *line, size_t line_size);

#endif  /* APP_HUB_NODE_FSM_H */
