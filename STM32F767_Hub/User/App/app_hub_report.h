/**
 * @file    app_hub_report.h
 * @brief   F767 Hub 上位机 SUMMARY 汇总帧与 STAT 统计帧格式化接口。
 */

#ifndef APP_HUB_REPORT_H
#define APP_HUB_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief  格式化带统一时间戳的 SUMMARY 汇总帧，无效或超期字段输出 NA。
 * @param  out      输出字符缓冲区。
 * @param  out_size 输出缓冲区容量（字节）。
 * @param  now_ms   当前 Hub 毫秒时钟。
 * @retval true 格式化成功；false 缓冲区无效或容量不足。
 */
bool app_hub_report_summary(char *out, size_t out_size, uint32_t now_ms);

/**
 * @brief  格式化单路节点健康统计行 STAT。
 * @param  node_id   节点编号 (1~3)。
 * @param  tx_stalls 发送超时恢复累计次数。
 * @param  out       输出字符缓冲区。
 * @param  out_size  输出缓冲区容量（字节）。
 * @retval true 格式化成功；false 节点无效或缓冲区容量不足。
 */
bool app_hub_report_stat(uint16_t node_id, uint32_t tx_stalls, char *out, size_t out_size);

#endif  /* APP_HUB_REPORT_H */
