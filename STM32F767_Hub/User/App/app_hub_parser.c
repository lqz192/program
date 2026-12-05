/**
 * @file    app_hub_parser.c
 * @brief   F767 Hub 从节点 DATA 帧槽位切割、键值解析与本地遥测更新实现。
 */

#include "app_hub_parser.h"
#include "app_hub_store.h"
#include <limits.h>
#include <stdbool.h>
#include <string.h>

/**
 * @brief  解析以 NUL、空格或槽位分隔符结尾的有符号 32 位十进制整数。
 */
static bool parse_i32_token(const char *cursor, int32_t *out)
{
    bool negative = (*cursor == '-');
    if (negative || *cursor == '+')
    {
        ++cursor;
    }
    if (*cursor < '0' || *cursor > '9')
    {
        return false;
    }

    int64_t value = 0;
    for (; *cursor >= '0' && *cursor <= '9'; ++cursor)
    {
        value = value * 10 + (int64_t)(*cursor - '0');
        if ((!negative && value > INT32_MAX) || (negative && -value < INT32_MIN))
        {
            return false;
        }
    }
    if (*cursor != '\0' && *cursor != ' ' && *cursor != '|')
    {
        return false;
    }

    *out = negative ? (int32_t)(-value) : (int32_t)value;
    return true;
}

/**
 * @brief  在单槽文本中按空格分词查找指定前缀键并提取对应整型值。
 */
static bool find_kv_i32(const char *slot, const char *key_eq, int32_t *out)
{
    size_t key_len = strlen(key_eq);
    for (const char *scan = slot; *scan != '\0'; )
    {
        while (*scan == ' ')
        {
            ++scan;
        }
        if (*scan == '\0')
        {
            break;
        }
        if (strncmp(scan, key_eq, key_len) == 0)
        {
            return parse_i32_token(scan + key_len, out);
        }
        while (*scan != '\0' && *scan != ' ' && *scan != '|')
        {
            ++scan;
        }
    }
    return false;
}

/**
 * @brief  核对槽位标签前缀并依次解析所需键值列表；槽位为 "NA" 时立即作废有效标志。
 */
static bool parse_slot_kvs(const char *slot, const char *tag_prefix, bool *valid_flag,
                           const char *const keys[], size_t key_count, int32_t vals[])
{
    if (slot[0] == '\0' || strcmp(slot, "NA") == 0)
    {
        *valid_flag = false;
        return false;
    }
    if (strncmp(slot, tag_prefix, strlen(tag_prefix)) != 0)
    {
        return false;
    }

    for (size_t i = 0U; i < key_count; ++i)
    {
        if (!find_kv_i32(slot, keys[i], &vals[i]))
        {
            return false;
        }
    }
    return true;
}

void app_hub_parse_data(uint16_t node_id, const char *payload, uint32_t hub_ms)
{
    const char *sep = (payload != NULL) ? strchr(payload, '|') : NULL;
    if (sep == NULL)
    {
        return;
    }

    size_t slot0_len = (size_t)(sep - payload);
    char slot0[96];
    if (slot0_len >= sizeof(slot0))
    {
        slot0_len = sizeof(slot0) - 1U;
    }
    memcpy(slot0, payload, slot0_len);
    slot0[slot0_len] = '\0';

    const char *slot1 = sep + 1;
    hub_telemetry *t = app_hub_store_telemetry();
    int32_t vals[7] = { 0 };

    if (node_id == 1U)
    {
        static const char *const imu_keys[7] = {
            "ms=", "AX=", "AY=", "AZ=", "GX=", "GY=", "GZ="
        };
        if (parse_slot_kvs(slot0, "IMU_RAW ", &t->imu_valid, imu_keys, 7U, vals))
        {
            t->imu_node_ms = (uint32_t)vals[0];
            t->ax = vals[1];
            t->ay = vals[2];
            t->az = vals[3];
            t->gx = vals[4];
            t->gy = vals[5];
            t->gz = vals[6];
            t->imu_updated_ms = hub_ms;
            t->imu_valid = true;
        }

        static const char *const adc_keys[2] = { "raw=", "mv=" };
        if (parse_slot_kvs(slot1, "ADC ", &t->adc_valid, adc_keys, 2U, vals))
        {
            t->adc_raw = vals[0];
            t->adc_mv = vals[1];
            t->adc_updated_ms = hub_ms;
            t->adc_valid = true;
        }
    }
    else if (node_id == 2U)
    {
        static const char *const enc_key[1] = { "count=" };
        if (parse_slot_kvs(slot0, "ENC ", &t->enc_valid, enc_key, 1U, vals))
        {
            t->enc_count = vals[0];
            t->enc_updated_ms = hub_ms;
            t->enc_valid = true;
        }

        static const char *const tof_key[1] = { "mm=" };
        if (parse_slot_kvs(slot1, "TOF ", &t->tof_valid, tof_key, 1U, vals))
        {
            t->tof_mm = vals[0];
            t->tof_updated_ms = hub_ms;
            t->tof_valid = true;
        }
    }
    else if (node_id == 3U)
    {
        static const char *const baro_keys[2] = { "p_pa=", "t_centi=" };
        if (parse_slot_kvs(slot0, "LPS22HB ", &t->lps_valid, baro_keys, 2U, vals))
        {
            t->lps_p_pa = vals[0];
            t->lps_t_centi = vals[1];
            t->lps_updated_ms = hub_ms;
            t->lps_valid = true;
        }
        if (parse_slot_kvs(slot1, "MS5837 ", &t->ms_valid, baro_keys, 2U, vals))
        {
            t->ms_p_pa = vals[0];
            t->ms_t_centi = vals[1];
            t->ms_updated_ms = hub_ms;
            t->ms_valid = true;
        }
    }
}
