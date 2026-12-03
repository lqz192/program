/**
 * @file    link_crc.h
 * @brief   板间通信帧 CRC-16/CCITT 校验计算、校验尾生成与校验接口。
 */

#ifndef LINK_CRC_H
#define LINK_CRC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LINK_LINE_CAPACITY   224U                       // 接收行缓冲最大长度（含 *XXXX 校验尾与结尾 NUL）。
#define LINK_CRC_SUFFIX_LEN  6U                         // 协议校验尾长度（'*' + 4 位十六进制 CRC + '\n'）。
#define LINK_MAX_BODY_LEN    (LINK_LINE_CAPACITY - LINK_CRC_SUFFIX_LEN)  // 带 CRC 协议正文最大长度（218 字节）。

/**
 * @brief  为待发送的协议正文生成 *XXXX CRC-16 校验尾与换行符。
 * @param  body   协议正文指针（不含校验尾与换行符）。
 * @param  length 正文长度（1..LINK_MAX_BODY_LEN）。
 * @param  suffix 输出缓冲区，固定 6 字节（*XXXX\n）。
 * @retval true 生成成功；false 参数非法或长度越界。
 */
bool link_build_crc_suffix(const char *body, size_t length, char suffix[LINK_CRC_SUFFIX_LEN]);

/**
 * @brief  校验行尾 *XXXX CRC-16，并在校验通过后原地截断校验尾。
 * @param  line 接收到的完整行数据（必须可写）。
 * @retval true 校验通过；false 校验尾缺失、格式非法或 CRC 不匹配。
 */
bool link_verify_crc(char *line);

#endif  /* LINK_CRC_H */
