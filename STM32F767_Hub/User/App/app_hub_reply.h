/**
 * @file    app_hub_reply.h
 * @brief   F767 Hub 从节点应答解析、协议校验与 PC 转发接口。
 */

#ifndef APP_HUB_REPLY_H
#define APP_HUB_REPLY_H

#include "app_hub_node.h"

#define HUB_RESPONSE_TIMEOUT_MS     75U     // 单次请求等待应答超时 (ms)。

/**
 * @brief  排空并校验从节点接收队列中的应答帧，合法应答转发至 PC 链路。
 */
void app_hub_process_replies(hub_node *node, char line[LINK_LINE_CAPACITY]);

#endif  /* APP_HUB_REPLY_H */
