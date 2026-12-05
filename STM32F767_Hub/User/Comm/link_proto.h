/**
 * @file    link_proto.h
 * @brief   板间 ASCII 协议帧格式定义与字段解析接口。
 */

#ifndef LINK_PROTO_H
#define LINK_PROTO_H

#include "link_crc.h"

/**
 * @brief  ASCII 协议帧解析后的字段结构。
 */
typedef struct
{
    char type[5];               // 命令类型字符串（PING / PONG / GET / DATA / CMD / ACK）。
    uint16_t node;              // 节点编号。
    uint16_t seq;               // 16 位请求/应答序号。
    const char *payload;        // 正文字符串指针，控制帧无正文时为 NULL。
} link_frame;

/**
 * @brief  校验 *XXXX CRC-16 校验尾并解析帧头字段（原地截断校验尾）。
 * @param  line  接收到的完整行数据（必须可写）。
 * @param  frame 解析结果输出指针。
 * @retval true 校验通过且格式正确；false CRC 错误或格式非法。
 */
bool link_parse(char *line, link_frame *frame);

#endif  /* LINK_PROTO_H */
