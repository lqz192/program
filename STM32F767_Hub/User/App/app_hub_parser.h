/**
 * @file    app_hub_parser.h
 * @brief   F767 Hub 从节点 DATA 载荷键值解析与遥测入库接口。
 */

#ifndef APP_HUB_PARSER_H
#define APP_HUB_PARSER_H

#include <stdint.h>

/**
 * @brief  解析合法 DATA 载荷并写入网关本地数据模型（打上统一 Hub 时间戳）。
 * @param  node_id 来源节点编号 (1~3)。
 * @param  payload 含双槽 '|' 分隔符的 DATA 载荷文本。
 * @param  hub_ms  接收完成时刻的 Hub 毫秒时钟。
 */
void app_hub_parse_data(uint16_t node_id, const char *payload, uint32_t hub_ms);

#endif  /* APP_HUB_PARSER_H */
