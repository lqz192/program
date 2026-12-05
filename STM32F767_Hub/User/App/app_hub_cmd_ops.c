/**
 * @file    app_hub_cmd_ops.c
 * @brief   F767 Hub 上位机控制命令参数校验、模式切换与节点下发执行实现。
 */

#include "app_hub_cmd_ops.h"
#include "app_hub_pc.h"
#include "app_hub_report.h"
#include "app_hub_store.h"
#include <stdio.h>
#include <string.h>

typedef struct
{
    const char *name;
    hub_output_mode mode;
    const char *reply;
} hub_mode_entry;

/**
 * @brief  解析严格无符号 32 位十进制整数，拒绝空白或非数字尾缀。
 */
static bool parse_u32(const char *str, uint32_t *out)
{
    if (str == NULL || *str < '0' || *str > '9')
    {
        return false;
    }

    uint64_t val = 0ULL;
    for (; *str >= '0' && *str <= '9'; ++str)
    {
        val = val * 10ULL + (uint64_t)(*str - '0');
        if (val > UINT32_MAX)
        {
            return false;
        }
    }
    if (*str != '\0')
    {
        return false;
    }

    *out = (uint32_t)val;
    return true;
}

/**
 * @brief  按节点编号查找 Hub 管理的从节点调度上下文。
 */
static hub_node *find_node_by_id(hub_node *nodes, size_t node_count, uint32_t node_id)
{
    for (size_t i = 0U; i < node_count; ++i)
    {
        if ((uint32_t)nodes[i].node == node_id)
        {
            return &nodes[i];
        }
    }
    return NULL;
}

/**
 * @brief  校验文本节点参数并定位对应从节点上下文。
 */
static hub_node *resolve_node_arg(hub_node *nodes, size_t node_count,
                                  const char *node_arg, uint32_t *node_id_out)
{
    return parse_u32(node_arg, node_id_out) ? find_node_by_id(nodes, node_count, *node_id_out) : NULL;
}

void app_hub_cmd_op_status(const hub_node *nodes, size_t node_count)
{
    char out[128];
    (void)snprintf(out, sizeof(out), "STAT_CFG,poll_ms=%lu,mode=%u,pc_drop=%lu",
                   (unsigned long)app_hub_store_get_poll_ms(),
                   (unsigned)app_hub_store_get_mode(),
                   (unsigned long)app_hub_pc_drop_count());
    app_hub_pc_send(out);

    for (size_t i = 0U; i < node_count; ++i)
    {
        if (app_hub_report_stat(nodes[i].node, nodes[i].link.tx_stall_count, out, sizeof(out)))
        {
            app_hub_pc_send(out);
        }
    }
}

void app_hub_cmd_op_enc_zero(hub_node *nodes, size_t node_count)
{
    hub_node *n2 = find_node_by_id(nodes, node_count, 2U);
    app_hub_pc_send(app_hub_node_queue_cmd(n2, "ZERO_ENC")
                    ? "OK QUEUED n=2 cmd=ZERO_ENC"
                    : "ERR BUSY_OR_DISABLED");
}

void app_hub_cmd_op_mode(const char *mode_arg)
{
    static const hub_mode_entry mode_table[3] = {
        { "RAW",     hub_mode_raw,     "OK MODE RAW"     },
        { "SUMMARY", hub_mode_summary, "OK MODE SUMMARY" },
        { "BOTH",    hub_mode_both,    "OK MODE BOTH"    }
    };

    for (size_t i = 0U; i < 3U; ++i)
    {
        if (strcmp(mode_arg, mode_table[i].name) == 0)
        {
            app_hub_store_set_mode(mode_table[i].mode);
            app_hub_pc_send(mode_table[i].reply);
            return;
        }
    }
    app_hub_pc_send("ERR BAD_MODE");
}

void app_hub_cmd_op_rate(const char *rate_arg)
{
    char resp[48];
    uint32_t period_ms = 0U;
    if (parse_u32(rate_arg, &period_ms) && app_hub_store_set_poll_ms(period_ms))
    {
        (void)snprintf(resp, sizeof(resp), "OK RATE=%lu", (unsigned long)period_ms);
        app_hub_pc_send(resp);
        return;
    }
    app_hub_pc_send("ERR BAD_RATE range=30..5000");
}

void app_hub_cmd_op_node(hub_node *nodes, size_t node_count,
                         const char *node_arg, const char *en_arg)
{
    char resp[48];
    uint32_t node_id = 0U;
    hub_node *target = resolve_node_arg(nodes, node_count, node_arg, &node_id);
    if (target != NULL && (strcmp(en_arg, "ON") == 0 || strcmp(en_arg, "OFF") == 0))
    {
        bool en = (strcmp(en_arg, "ON") == 0);
        app_hub_node_set_enabled(target, en);
        (void)snprintf(resp, sizeof(resp), "OK NODE=%lu en=%u",
                       (unsigned long)node_id, en ? 1U : 0U);
        app_hub_pc_send(resp);
        return;
    }
    app_hub_pc_send("ERR BAD_NODE_ARG");
}

void app_hub_cmd_op_send(hub_node *nodes, size_t node_count,
                         const char *node_arg, const char *action)
{
    char resp[96];
    uint32_t node_id = 0U;
    hub_node *target = resolve_node_arg(nodes, node_count, node_arg, &node_id);
    if (target == NULL)
    {
        app_hub_pc_send("ERR UNKNOWN_NODE");
        return;
    }
    if (app_hub_node_queue_cmd(target, action))
    {
        (void)snprintf(resp, sizeof(resp), "OK QUEUED n=%lu cmd=%s",
                       (unsigned long)node_id, target->cmd_action);
        app_hub_pc_send(resp);
        return;
    }
    app_hub_pc_send("ERR CMD_REJECTED");
}
