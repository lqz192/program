/**
 * @file    app_hub_store.h
 * @brief   F767 Hub 本地传感器数据快照、节点统计与运行配置存储接口。
 */

#ifndef APP_HUB_STORE_H
#define APP_HUB_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HUB_STORE_NODE_COUNT        3U
#define HUB_DEFAULT_POLL_MS         100U
#define HUB_MIN_POLL_MS             30U
#define HUB_MAX_POLL_MS             5000U
#define HUB_DATA_MIN_STALE_MS       1000U   // 高频轮询下的最小样本有效期基线，单位 ms。
#define HUB_DATA_STALE_MARGIN_MS    300U    // 覆盖单轮 TX 排队、75 ms 应答超时与错相抖动的余量，单位 ms。

typedef enum
{
    hub_mode_raw = 0,   // 透传模式：原样转发从节点 DATA 帧。
    hub_mode_summary,   // 汇总模式：定时输出带统一 Hub 时间戳的 SUMMARY 快照（默认）。
    hub_mode_both       // 混合模式：同时输出原始 DATA 转发与定时 SUMMARY 快照。
} hub_output_mode;

typedef struct
{
    bool enabled;
    bool online;
    uint32_t last_rx_hub_ms;
    uint32_t last_rtt_ms;
    uint32_t rx_frames;
    uint32_t timeouts;
    uint32_t bad_frames;
    uint32_t tx_errors;
} hub_node_stats;

typedef struct
{
    bool imu_valid;
    uint32_t imu_updated_ms;
    uint32_t imu_node_ms;
    int32_t ax;
    int32_t ay;
    int32_t az;
    int32_t gx;
    int32_t gy;
    int32_t gz;

    bool adc_valid;
    uint32_t adc_updated_ms;
    int32_t adc_raw;
    int32_t adc_mv;

    bool enc_valid;
    uint32_t enc_updated_ms;
    int32_t enc_count;

    bool tof_valid;
    uint32_t tof_updated_ms;
    int32_t tof_mm;

    bool lps_valid;
    uint32_t lps_updated_ms;
    int32_t lps_p_pa;
    int32_t lps_t_centi;

    bool ms_valid;
    uint32_t ms_updated_ms;
    int32_t ms_p_pa;
    int32_t ms_t_centi;
} hub_telemetry;

/**
 * @brief  初始化网关数据模型、统计信息与默认运行配置（默认 SUMMARY 模式）。
 */
void app_hub_store_init(void);

/**
 * @brief  获取当前全局轮询与汇总周期 (ms)。
 */
uint32_t app_hub_store_get_poll_ms(void);

/**
 * @brief  校验并更新全局轮询周期 (HUB_MIN_POLL_MS..HUB_MAX_POLL_MS)。
 */
bool app_hub_store_set_poll_ms(uint32_t period_ms);

/**
 * @brief  计算当前配置下的 SUMMARY 样本有效阈值 (ms)，覆盖轮询周期与应答余量。
 */
uint32_t app_hub_store_get_stale_ms(void);

/**
 * @brief  获取当前上位机输出模式。
 */
hub_output_mode app_hub_store_get_mode(void);

/**
 * @brief  设置上位机输出模式。
 */
void app_hub_store_set_mode(hub_output_mode mode);

/**
 * @brief  按节点编号 (1~3) 获取统计结构体指针。
 */
hub_node_stats *app_hub_store_node_stats(uint16_t node_id);

/**
 * @brief  获取本地六通道传感器聚合遥测缓存指针。
 */
hub_telemetry *app_hub_store_telemetry(void);

/**
 * @brief  清零各节点通信计数（保留当前使能与在线状态）。
 */
void app_hub_store_reset_stats(void);

/**
 * @brief  在节点离线或停用时立即作废该节点所属传感器缓存标志。
 */
void app_hub_store_invalidate_node(uint16_t node_id);

#endif  /* APP_HUB_STORE_H */
