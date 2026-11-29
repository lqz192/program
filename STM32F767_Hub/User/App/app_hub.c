/**
 * @file    app_hub.c
 * @brief   STM32F767 主控三路 F103 节点轮询调度器实现。
 */

#include "app_hub.h"
#include "link_uart.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

#define HUB_POLL_PERIOD_MS          100U    // 单路节点轮询周期，单位 ms。
#define HUB_RESPONSE_TIMEOUT_MS     75U     // 单次请求等待应答的超时阈值，单位 ms。
#define HUB_MAX_TIMEOUTS            5U      // 连续超时达到此次数后退回 PING 重新握手。
#define HUB_NODE_COUNT              3U      // 主控轮询的从节点数量。

/**
 * @brief  单路 F103 节点链路的调度上下文。
 */
typedef struct
{
    link_uart link;             // 串口中断接收上下文与外设句柄。
    uint16_t node;              // 对端从节点编号。
    uint16_t seq;               // 当前请求序号（允许 uint16_t 自然回卷）。
    uint32_t last_request_ms;   // 上一次发送/调度请求的毫秒时刻。
    uint32_t sent_ms;           // 本轮请求发送完成的毫秒时刻。
    bool enabled;               // 串口接收中断初始化成功标志。
    bool waiting;               // 是否正在等待当前序号的应答。
    bool probed;                // true 表示已通过 PING/PONG 握手，进入 GET 模式。
    uint8_t timeout_count;      // 连续超时计数器。
} hub_node;

/**
 * @brief  三路串口节点的静态硬件与交错起始配置表。
 */
typedef struct
{
    UART_HandleTypeDef *uart;   // 链路绑定的 HAL UART 句柄。
    uint16_t node_id;           // 目标节点编号。
    uint32_t init_lead_ms;      // 初始化时的时间提前量，用于错开多路轮询相位。
} hub_node_config;

static const hub_node_config node_configs[HUB_NODE_COUNT] = {
    { &huart2, 1U, HUB_POLL_PERIOD_MS },        // 节点 1（USART2）：立即发起首次轮询。
    { &huart6, 2U, HUB_POLL_PERIOD_MS / 2U },   // 节点 2（USART6）：错开约 50 ms。
    { &huart3, 3U, HUB_POLL_PERIOD_MS / 4U }    // 节点 3（USART3）：错开约 75 ms。
};

static hub_node nodes[HUB_NODE_COUNT];

/**
 * @brief  通过串口句柄查找对应的节点上下文。
 * @param  uart HAL UART 句柄指针。
 * @retval 匹配的节点指针；未找到时返回 NULL。
 */
//find_node_by_uart() 根据 UART 句柄的地址，在 Hub 的 nodes 数组里找到绑定这个串口的节点。
//找到就返回该节点的指针，遍历完都找不到就返回 NULL。
static hub_node *find_node_by_uart(const UART_HandleTypeDef *uart)
{
    for (size_t index = 0U; index < HUB_NODE_COUNT; ++index)
    {
        if (nodes[index].link.uart == uart)
        {
            return &nodes[index];
        }
    }
    return NULL;
}

/**
 * @brief  向 PC 调试串口（USART1）输出一条链路诊断事件。
 */
//log_event() 把 事件名、节点号和序号 拼成一行调试日志，再通过 USART1 发送。
//例如，`event` 是 "TIMEOUT"、节点号是 2、序号是 18，日志就是 TIMEOUT n=2 seq=18。
static void log_event(const char *event, const hub_node *node)
{
    char line[48];
    int length = snprintf(line, sizeof(line), "%s n=%u seq=%u",
                          event, (unsigned)node->node, (unsigned)node->seq);
    if (length > 0 && (size_t)length < sizeof(line))
    {
        (void)link_uart_send(&huart1, line);
    }
}

/**
 * @brief  推进单路节点的接收匹配、超时处理与下轮请求调度。
 */
//service_node() 是 Hub 管理单个节点的轮询函数。每轮按这个顺序执行：先收应答，再判超时，最后决定是否发下一条请求。
//尚未探测成功时发 PING，收到有效 PONG 后改发 GET，连续多次超时后回到 PING
static void service_node(hub_node *node, uint32_t now_ms)
{
    char line[LINK_LINE_CAPACITY];
    uint32_t received_ms = 0U;
    link_frame reply;

    // 先取走已就绪的完整帧并驱动低频恢复；即使当前接收链路暂待恢复，也不丢弃已收到的合法应答。
    bool has_line = link_uart_take(&node->link, line, &received_ms);
    node->enabled = !node->link.rx_restart_needed;

    if (has_line && node->waiting &&
        received_ms - node->sent_ms < HUB_RESPONSE_TIMEOUT_MS &&
        link_parse(line, &reply) &&
        reply.node == node->node && reply.seq == node->seq)
    {
        bool is_pong = !node->probed && strcmp(reply.type, "PONG") == 0 && reply.payload == NULL;
        bool is_data = node->probed && strcmp(reply.type, "DATA") == 0 &&
                       reply.payload != NULL && strchr(reply.payload, '|') != NULL;
        if (is_pong || is_data)
        {
            node->waiting = false;
            node->probed = true;
            node->timeout_count = 0U;
            (void)link_uart_send(&huart1, line);  // 将合法应答原样转发至上位机。
        }
    }

    if (node->waiting && now_ms - node->sent_ms >= HUB_RESPONSE_TIMEOUT_MS)
    {
        node->waiting = false;
        ++node->timeout_count;
        if (node->timeout_count >= HUB_MAX_TIMEOUTS)
        {
            node->probed = false;  // 连续多次超时后退回 PING，以探测节点重启或重新上线。
            node->timeout_count = 0U;
        }
        log_event("TIMEOUT", node);
    }

    if (!node->enabled || node->waiting || now_ms - node->last_request_ms < HUB_POLL_PERIOD_MS)
    {
        return;  // 接收未就绪、已有在途请求或未到轮询周期时，不发起新请求。
    }

    node->last_request_ms = now_ms;
    ++node->seq;
    int length = snprintf(line, sizeof(line), "%s,%u,%u",
                          node->probed ? "GET" : "PING",
                          (unsigned)node->node, (unsigned)node->seq);
    if (length > 0 && (size_t)length < sizeof(line) &&
        link_uart_send(node->link.uart, line))
    {
        node->sent_ms = HAL_GetTick();
        node->waiting = true;
    }
    else
    {
        log_event("TX_ERR", node);
    }
}

//app_hub_init() 按 node_configs 初始化 Hub 上的每个节点。
//它给各节点设置编号、安排第一次轮询的时间，并在对应的串口上启动单字节中断接收。
void app_hub_init(void)
{
    uint32_t now_ms = HAL_GetTick();

    for (size_t index = 0U; index < HUB_NODE_COUNT; ++index)
    {
        nodes[index].node = node_configs[index].node_id;
        nodes[index].last_request_ms = now_ms - node_configs[index].init_lead_ms;
        nodes[index].enabled = link_uart_start(&nodes[index].link, node_configs[index].uart);
        if (!nodes[index].enabled)
        {
            log_event("RX_START_ERR", &nodes[index]);
        }
    }
}

//app_hub_run() 是 Hub 主循环里管理所有节点的入口。
//每调用一次，它就从 nodes[0] 开始，按数组顺序给每个节点执行一次 service_node()。
void app_hub_run(void)
{
    for (size_t index = 0U; index < HUB_NODE_COUNT; ++index)
    {
        service_node(&nodes[index], HAL_GetTick());
    }
}

//这是 Hub 端的串口接收完成回调。它根据 HAL 传进来的 UART 句柄找到对应节点，再把收到的字节交给该节点自己的接收链路。
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *uart)
{
    hub_node *node = find_node_by_uart(uart);
    if (node != NULL)
    {
        link_uart_on_rx(&node->link);
    }
}

//这是 Hub 端的串口错误回调。HAL 传入发生错误的 UART 句柄，Hub 根据它找到对应节点，只对这个节点的接收链路执行恢复。
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    hub_node *node = find_node_by_uart(uart);
    if (node != NULL)
    {
        link_uart_on_error(&node->link);
    }
}
