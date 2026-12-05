/**
 * @file    debug_uart.c
 * @brief   板级调试串口（USART1）日志发送与节流控制实现。
 */

#include "debug_uart.h"
#include "usart.h"
#include <string.h>

#define DEBUG_UART_TX_TIMEOUT_MS    10U   // 调试串口超时时间 (ms)，兼顾 115200 bps 下完整日志输出。
#define DEBUG_UART_MAX_LINE_LEN     256U

static bool sample_log_enabled = (DEBUG_UART_SAMPLE_LOG_DEFAULT != 0U);

void send_line(const char *line)
{
    if (line == NULL)
    {
        return;
    }

    size_t length = strlen(line);
    if (length == 0U || length > DEBUG_UART_MAX_LINE_LEN)
    {
        return;
    }

    if (huart1.gState == HAL_UART_STATE_READY)
    {
        uint8_t tx_buf[DEBUG_UART_MAX_LINE_LEN + 2U];
        memcpy(tx_buf, line, length);
        tx_buf[length] = (uint8_t)'\r';
        tx_buf[length + 1U] = (uint8_t)'\n';
        (void)HAL_UART_Transmit(&huart1, tx_buf, (uint16_t)(length + 2U),
                                DEBUG_UART_TX_TIMEOUT_MS);
    }
}

void debug_uart_set_sample_log(bool enabled)
{
    sample_log_enabled = enabled;
}

bool debug_uart_get_sample_log(void)
{
    return sample_log_enabled;
}

void debug_uart_log_sample(const char *line)
{
    if (sample_log_enabled)
    {
        send_line(line);
    }
}

void debug_uart_log_throttled(uint32_t *last_log_ms, bool *has_logged,
                              uint32_t interval_ms, const char *line)
{
    if (last_log_ms == NULL || has_logged == NULL || line == NULL)
    {
        return;
    }

    uint32_t now_ms = HAL_GetTick();
    if (!(*has_logged) || (now_ms - *last_log_ms >= interval_ms))
    {
        *has_logged = true;
        *last_log_ms = now_ms;
        send_line(line);
    }
}
