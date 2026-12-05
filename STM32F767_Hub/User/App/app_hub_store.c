/**
 * @file    app_hub_store.c
 * @brief   F767 Hub 本地传感器缓存、节点统计与配置参数管理实现。
 */

#include "app_hub_store.h"
#include <string.h>

static uint32_t poll_period_ms = HUB_DEFAULT_POLL_MS;
static hub_output_mode output_mode = hub_mode_summary;
static hub_node_stats node_stats[HUB_STORE_NODE_COUNT];
static hub_telemetry telemetry;

void app_hub_store_init(void)
{
    poll_period_ms = HUB_DEFAULT_POLL_MS;
    output_mode = hub_mode_summary;
    memset(node_stats, 0, sizeof(node_stats));
    memset(&telemetry, 0, sizeof(telemetry));
    for (size_t i = 0U; i < HUB_STORE_NODE_COUNT; ++i)
    {
        node_stats[i].enabled = true;
    }
}

uint32_t app_hub_store_get_poll_ms(void)
{
    return poll_period_ms;
}

bool app_hub_store_set_poll_ms(uint32_t period_ms)
{
    if (period_ms < HUB_MIN_POLL_MS || period_ms > HUB_MAX_POLL_MS)
    {
        return false;
    }
    poll_period_ms = period_ms;
    return true;
}

uint32_t app_hub_store_get_stale_ms(void)
{
    uint32_t scaled = poll_period_ms + HUB_DATA_STALE_MARGIN_MS;
    return (scaled > HUB_DATA_MIN_STALE_MS) ? scaled : HUB_DATA_MIN_STALE_MS;
}

hub_output_mode app_hub_store_get_mode(void)
{
    return output_mode;
}

void app_hub_store_set_mode(hub_output_mode mode)
{
    output_mode = mode;
}

hub_node_stats *app_hub_store_node_stats(uint16_t node_id)
{
    if (node_id == 0U || node_id > HUB_STORE_NODE_COUNT)
    {
        return NULL;
    }
    return &node_stats[node_id - 1U];
}

hub_telemetry *app_hub_store_telemetry(void)
{
    return &telemetry;
}

void app_hub_store_reset_stats(void)
{
    for (size_t i = 0U; i < HUB_STORE_NODE_COUNT; ++i)
    {
        bool en = node_stats[i].enabled;
        bool on = node_stats[i].online;
        uint32_t last_rx = node_stats[i].last_rx_hub_ms;
        memset(&node_stats[i], 0, sizeof(node_stats[i]));
        node_stats[i].enabled = en;
        node_stats[i].online = on;
        node_stats[i].last_rx_hub_ms = last_rx;
    }
}

void app_hub_store_invalidate_node(uint16_t node_id)
{
    hub_node_stats *stats = app_hub_store_node_stats(node_id);
    if (stats != NULL)
    {
        stats->online = false;
    }

    if (node_id == 1U)
    {
        telemetry.imu_valid = false;
        telemetry.adc_valid = false;
    }
    else if (node_id == 2U)
    {
        telemetry.enc_valid = false;
        telemetry.tof_valid = false;
    }
    else if (node_id == 3U)
    {
        telemetry.lps_valid = false;
        telemetry.ms_valid = false;
    }
}
