/**
 * @file    app_hub_report.c
 * @brief   F767 Hub SUMMARY 多传感器汇总与 STAT 节点健康统计格式化实现。
 */

#include "app_hub_report.h"
#include "app_hub_store.h"
#include <stdio.h>

/**
 * @brief  判断指定通道数据在当前有效期阈值内是否仍然新鲜有效。
 */
static bool is_fresh(bool valid, uint32_t updated_ms, uint32_t now_ms, uint32_t stale_ms)
{
    return valid && (now_ms - updated_ms <= stale_ms);
}

/**
 * @brief  向 SUMMARY 缓冲区渐进追加单个字段（新鲜时输出数值，否则输出 NA）。
 */
static bool append_opt_i32(char *out, size_t out_size, size_t *pos,
                           const char *prefix, bool fresh, int32_t val)
{
    int written = fresh
                  ? snprintf(out + *pos, out_size - *pos, "%s%ld", prefix, (long)val)
                  : snprintf(out + *pos, out_size - *pos, "%sNA", prefix);
    if (written < 0 || (size_t)written >= out_size - *pos)
    {
        return false;
    }
    *pos += (size_t)written;
    return true;
}

bool app_hub_report_summary(char *out, size_t out_size, uint32_t now_ms)
{
    if (out == NULL || out_size == 0U)
    {
        return false;
    }

    int head = snprintf(out, out_size, "SUMMARY,ts=%lu", (unsigned long)now_ms);
    if (head < 0 || (size_t)head >= out_size)
    {
        return false;
    }
    size_t pos = (size_t)head;
    const hub_telemetry *t = app_hub_store_telemetry();
    uint32_t stale_ms = app_hub_store_get_stale_ms();

    bool imu_ok = is_fresh(t->imu_valid, t->imu_updated_ms, now_ms, stale_ms);
    bool adc_ok = is_fresh(t->adc_valid, t->adc_updated_ms, now_ms, stale_ms);
    bool enc_ok = is_fresh(t->enc_valid, t->enc_updated_ms, now_ms, stale_ms);
    bool tof_ok = is_fresh(t->tof_valid, t->tof_updated_ms, now_ms, stale_ms);
    bool lps_ok = is_fresh(t->lps_valid, t->lps_updated_ms, now_ms, stale_ms);
    bool ms_ok = is_fresh(t->ms_valid, t->ms_updated_ms, now_ms, stale_ms);

    return append_opt_i32(out, out_size, &pos, ",ax=", imu_ok, t->ax) &&
           append_opt_i32(out, out_size, &pos, ",ay=", imu_ok, t->ay) &&
           append_opt_i32(out, out_size, &pos, ",az=", imu_ok, t->az) &&
           append_opt_i32(out, out_size, &pos, ",gx=", imu_ok, t->gx) &&
           append_opt_i32(out, out_size, &pos, ",gy=", imu_ok, t->gy) &&
           append_opt_i32(out, out_size, &pos, ",gz=", imu_ok, t->gz) &&
           append_opt_i32(out, out_size, &pos, ",adc=", adc_ok, t->adc_mv) &&
           append_opt_i32(out, out_size, &pos, ",enc=", enc_ok, t->enc_count) &&
           append_opt_i32(out, out_size, &pos, ",tof=", tof_ok, t->tof_mm) &&
           append_opt_i32(out, out_size, &pos, ",lps_p=", lps_ok, t->lps_p_pa) &&
           append_opt_i32(out, out_size, &pos, ",lps_t=", lps_ok, t->lps_t_centi) &&
           append_opt_i32(out, out_size, &pos, ",ms_p=", ms_ok, t->ms_p_pa) &&
           append_opt_i32(out, out_size, &pos, ",ms_t=", ms_ok, t->ms_t_centi);
}

bool app_hub_report_stat(uint16_t node_id, uint32_t tx_stalls, char *out, size_t out_size)
{
    const hub_node_stats *stats = app_hub_store_node_stats(node_id);
    if (stats == NULL || out == NULL || out_size == 0U)
    {
        return false;
    }

    int len = snprintf(out, out_size,
                       "STAT,n=%u,en=%u,online=%u,rtt=%lu,rx=%lu,tmo=%lu,bad=%lu,tx_err=%lu,stall=%lu",
                       (unsigned)node_id, stats->enabled ? 1U : 0U, stats->online ? 1U : 0U,
                       (unsigned long)stats->last_rtt_ms, (unsigned long)stats->rx_frames,
                       (unsigned long)stats->timeouts, (unsigned long)stats->bad_frames,
                       (unsigned long)stats->tx_errors, (unsigned long)tx_stalls);
    return len > 0 && (size_t)len < out_size;
}
