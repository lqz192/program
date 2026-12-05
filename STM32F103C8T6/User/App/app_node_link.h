/**
 * @file    app_node_link.h
 * @brief   F103 从节点板间通信与双槽采样缓存应用接口。
 */

#ifndef APP_NODE_LINK_H
#define APP_NODE_LINK_H

#include <stdbool.h>
#include <stdint.h>

struct link_uart;

/**
 * @brief  从节点传感器采样数据槽位。
 */
typedef enum
{
    node_first = 0,     // 第 1 路传感器槽位。
    node_second = 1     // 第 2 路传感器槽位。
} node_slot;

/**
 * @brief  从节点自定义板间命令处理回调类型。
 * @param  action 来自 Hub 的指令正文。
 * @retval true 执行成功；false 不支持或执行失败。
 */
typedef bool (*app_node_cmd_fn)(const char *action);

/**
 * @brief  初始化从节点通信并启动板间串口 DMA 接收。
 * @param  node_id 本机节点编号。
 */
void app_node_link_init(uint16_t node_id);

/**
 * @brief  主循环轮询任务，负责响应 Hub 的 PING / GET / CMD 请求并回传数据。
 */
void app_node_link_run(void);

/**
 * @brief  格式化并发布指定槽位的有效采样文本，同时按本地调试开关转发至调试串口。
 * @param  slot 目标槽位。
 * @param  fmt printf 格式字符串（不含结尾换行符）。
 */
void app_node_sample_publish(node_slot slot, const char *fmt, ...);

/**
 * @brief  清除指定槽位的旧采样缓存，并按需发送错误日志。
 * @param  slot 目标槽位。
 * @param  err_line 不含换行符的错误文本（可为 NULL）。
 */
void app_node_sample_clear(node_slot slot, const char *err_line);

/**
 * @brief  注册本节点专用的控制指令回调（传 NULL 取消注册）。
 */
void app_node_set_cmd_handler(app_node_cmd_fn handler);

/**
 * @brief  获取从节点板间串口通信上下文指针（供 HAL 中断回调使用）。
 */
struct link_uart *app_node_link_uart(void);

#endif  /* APP_NODE_LINK_H */
