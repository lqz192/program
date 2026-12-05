/**
 * @file    app_tof_internal.h
 * @brief   VL53L0X 测距轮询主任务与非阻塞软复位/I2C2 自愈模块之间的内部接口。
 */

#ifndef APP_TOF_INTERNAL_H
#define APP_TOF_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  VL53L0X 耗时长校准期间在主循环让出的独立后台服务入口（由 app_tof.c 提供）。
 */
void app_tof_service_bg(void);

/**
 * @brief  复位故障日志状态并尝试上电首次启动 VL53L0X，失败则转入重试退避。
 * @param  step_ms_out   输出最近一次步进时间戳。
 * @param  result_ms_out 输出最近一次有效结果基准时间戳。
 * @retval true 传感器已启动进入运行态；false 已进入非阻塞恢复状态机。
 */
bool app_tof_recovery_start(uint32_t *step_ms_out, uint32_t *result_ms_out);

/**
 * @brief  进入非阻塞故障恢复状态机：清二槽、尝试解锁 I2C2 并节流报错。
 * @param  err_line 需输出的错误文本（可为 NULL）。
 */
void app_tof_recovery_fail(const char *err_line);

/**
 * @brief  判断当前是否处于非阻塞恢复状态，并在恢复中推进软复位/启动状态机。
 * @param  now_ms        当前系统毫秒时钟。
 * @param  step_ms_out   恢复成功切换至运行态时更新步进时间戳。
 * @param  result_ms_out 恢复成功切换至运行态时更新超时基准时间戳。
 * @retval true 正在恢复或刚步进状态机（调用方应本轮返回）；false 已处于正常运行态。
 */
bool app_tof_recovery_busy(uint32_t now_ms, uint32_t *step_ms_out, uint32_t *result_ms_out);

/**
 * @brief  节流记录无效测距日志。
 */
void app_tof_recovery_log_invalid(void);

/**
 * @brief  在收到有效测距值后清除连续错误日志抑制标志。
 */
void app_tof_recovery_clear_err_log(void);

#endif  /* APP_TOF_INTERNAL_H */
