/**
 * @file    app_hub.c
 * @brief   STM32F767 主控总入口、硬件端口映射与周期调度实现。
 */

#include "app_hub.h"
#include "app_hub_cmd.h"
#include "app_hub_node.h"
#include "app_hub_pc.h"
#include "app_hub_report.h"
#include "app_hub_store.h"
#include "usart.h"

#define HUB_POLL_PHASE_BASE_MS  100U    // 错相基准周期 (ms)，与节点默认轮询周期一致。
#define HUB_NODE_COUNT          3U      // 从节点数量。

/**
 * @brief  三路从节点静态硬件与交错相位配置。
 */
typedef struct
{
    UART_HandleTypeDef *uart;
    uint16_t node_id;
    uint32_t init_lead_ms;      // 启动提前量，用于错开各路轮询相位。
} hub_node_config;

static const hub_node_config node_configs[HUB_NODE_COUNT] = {
    { &huart2, 1U, HUB_POLL_PHASE_BASE_MS },        // 节点 1（USART2）：首个周期立即轮询。
    { &huart6, 2U, HUB_POLL_PHASE_BASE_MS / 2U },   // 节点 2（USART6）：错开 50 ms。
    { &huart3, 3U, HUB_POLL_PHASE_BASE_MS / 4U }    // 节点 3（USART3）：错开 75 ms。
};

static hub_node nodes[HUB_NODE_COUNT];
static uint32_t last_summary_ms;

link_uart *app_hub_find_node_link(const UART_HandleTypeDef *uart)
{
    for (size_t index = 0U; index < HUB_NODE_COUNT; ++index)
    {
        if (nodes[index].link.uart == uart)
        {
            return &nodes[index].link;
        }
    }
    return NULL;
}

link_uart *app_hub_find_uart_link(const UART_HandleTypeDef *uart)
{
    if (uart == &huart1)
    {
        return app_hub_pc_link();
    }
    return app_hub_find_node_link(uart);
}

void app_hub_init(void)
{
    uint32_t now_ms = HAL_GetTick();
    app_hub_store_init();
    app_hub_pc_init(&huart1, now_ms);
    last_summary_ms = now_ms;

    for (size_t index = 0U; index < HUB_NODE_COUNT; ++index)
    {
        app_hub_node_init(&nodes[index], node_configs[index].uart,
                          node_configs[index].node_id,
                          node_configs[index].init_lead_ms, now_ms);
    }
}

/**
 * @brief  按当前输出模式与轮询周期定时向上位机发送 SUMMARY 汇总帧。
 */
static void service_summary_report(uint32_t now_ms)
{
    hub_output_mode mode = app_hub_store_get_mode();
    if (mode != hub_mode_summary && mode != hub_mode_both)
    {
        return;
    }

    uint32_t period_ms = app_hub_store_get_poll_ms();
    if (now_ms - last_summary_ms < period_ms)
    {
        return;
    }

    last_summary_ms = now_ms;
    char summary[LINK_LINE_CAPACITY];
    if (app_hub_report_summary(summary, sizeof(summary), now_ms))
    {
        app_hub_pc_send(summary);
    }
}

void app_hub_run(void)
{
    uint32_t now_ms = HAL_GetTick();
    app_hub_pc_poll(now_ms);
    app_hub_cmd_poll(nodes, HUB_NODE_COUNT);

    for (size_t index = 0U; index < HUB_NODE_COUNT; ++index)
    {
        app_hub_node_service(&nodes[index]);
    }

    service_summary_report(HAL_GetTick());
}
