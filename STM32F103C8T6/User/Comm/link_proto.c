/**
 * @file    link_proto.c
 * @brief   板间 ASCII 协议帧字段解析实现。
 */

#include "link_proto.h"
#include <string.h>

/**
 * @brief  从字符串游标处解析一个十进制 uint16_t 字段并推进游标。
 */
static bool read_u16(const char **cursor, uint16_t *out)
{
    const char *field = *cursor;
    uint32_t value = 0U;

    if (*field < '0' || *field > '9')
    {
        return false;  // 至少需要一位数字，拒绝空字段或负号。
    }

    do
    {
        value = value * 10U + (uint32_t)(*field++ - '0');
        if (value > UINT16_MAX)
        {
            return false;
        }
    } while (*field >= '0' && *field <= '9');

    *cursor = field;
    *out = (uint16_t)value;
    return true;
}

bool link_parse(char *line, link_frame *frame)
{
    if (!link_verify_crc(line))
    {
        return false;
    }

    const char *comma = strchr(line, ',');
    if (comma == NULL || comma == line || (size_t)(comma - line) >= sizeof(frame->type))
    {
        return false;
    }

    size_t type_length = (size_t)(comma - line);
    memcpy(frame->type, line, type_length);
    frame->type[type_length] = '\0';

    const char *field = comma + 1;
    if (!read_u16(&field, &frame->node) || *field != ',')
    {
        return false;
    }
    ++field;

    if (!read_u16(&field, &frame->seq))
    {
        return false;
    }

    if (*field == '\0')
    {
        frame->payload = NULL;
        return true;
    }
    if (*field != ',' || field[1] == '\0')
    {
        return false;
    }

    frame->payload = field + 1;
    return true;
}
