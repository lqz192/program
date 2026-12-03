/**
 * @file    link_crc.c
 * @brief   板间通信帧 CRC-16/CCITT 计算、校验尾生成与校验实现。
 */

#include "link_crc.h"
#include <string.h>

/**
 * @brief  计算字节序列的 CRC-16/CCITT-FALSE 校验码（初值 0xFFFF，多项式 0x1021）。
 */
static uint16_t crc16_ccitt(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0U; i < length; ++i)
    {
        crc ^= (uint16_t)((uint16_t)data[i] << 8U);
        for (uint8_t bit = 0U; bit < 8U; ++bit)
        {
            if ((crc & 0x8000U) != 0U)
            {
                crc = (uint16_t)((crc << 1U) ^ 0x1021U);
            }
            else
            {
                crc = (uint16_t)(crc << 1U);
            }
        }
    }
    return crc;
}

/**
 * @brief  解析单字符十六进制数值。
 */
static bool hex_nibble(char ch, uint8_t *out)
{
    if (ch >= '0' && ch <= '9')
    {
        *out = (uint8_t)(ch - '0');
        return true;
    }
    if (ch >= 'A' && ch <= 'F')
    {
        *out = (uint8_t)(ch - 'A' + 10);
        return true;
    }
    if (ch >= 'a' && ch <= 'f')
    {
        *out = (uint8_t)(ch - 'a' + 10);
        return true;
    }
    return false;
}

bool link_build_crc_suffix(const char *body, size_t length, char suffix[LINK_CRC_SUFFIX_LEN])
{
    if (body == NULL || suffix == NULL || length == 0U || length > LINK_MAX_BODY_LEN)
    {
        return false;
    }

    uint16_t crc = crc16_ccitt((const uint8_t *)body, length);
    static const char hex[] = "0123456789ABCDEF";
    suffix[0] = '*';
    suffix[1] = hex[crc >> 12U];
    suffix[2] = hex[(crc >> 8U) & 0xFU];
    suffix[3] = hex[(crc >> 4U) & 0xFU];
    suffix[4] = hex[crc & 0xFU];
    suffix[5] = '\n';
    return true;
}

bool link_verify_crc(char *line)
{
    char *star = strrchr(line, '*');
    if (star == NULL || star == line || strlen(star + 1) != 4U)
    {
        return false;
    }

    uint16_t rx_crc = 0U;
    for (uint8_t i = 0U; i < 4U; ++i)
    {
        uint8_t nibble = 0U;
        if (!hex_nibble(star[1U + i], &nibble))
        {
            return false;
        }
        rx_crc = (uint16_t)((rx_crc << 4U) | nibble);
    }

    uint16_t calc_crc = crc16_ccitt((const uint8_t *)line, (size_t)(star - line));
    if (rx_crc != calc_crc)
    {
        return false;
    }

    *star = '\0';  // 校验通过后截断校验尾。
    return true;
}
