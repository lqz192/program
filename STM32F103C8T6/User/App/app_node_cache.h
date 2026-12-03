/**
 * @file    app_node_cache.h
 * @brief   F103 从节点双槽采样缓存内部查询接口。
 */

#ifndef APP_NODE_CACHE_H
#define APP_NODE_CACHE_H

#include "app_node_link.h"

/**
 * @brief  获取指定槽位的有效样本文本；若失效或超时则返回 "NA"。
 */
const char *app_node_sample_text(node_slot slot, uint32_t now_ms);

#endif  /* APP_NODE_CACHE_H */
