/**
 * @file    encoder.c
 * @brief   TIM8 正交编码器计数驱动实现。
 */

#include "encoder.h"
#include "tim.h"

static uint16_t previous_count;     // 上次采样的 16 位硬件计数器快照。
static uint32_t accumulated_count;  // 无符号 32 位累计值，避免有符号溢出未定义行为。

HAL_StatusTypeDef encoder_start(void)
{
    __HAL_TIM_SET_COUNTER(&htim8, 0U);
    previous_count = 0U;
    accumulated_count = 0U;  // 把位置计数全部清零，然后启动 TIM8 的编码器模式。
    return HAL_TIM_Encoder_Start(&htim8, TIM_CHANNEL_ALL);  // 打开 TIM8 的通道 1 和通道 2。
}

int32_t encoder_read_count(void)
{
    uint16_t current_count = (uint16_t)__HAL_TIM_GET_COUNTER(&htim8);//读当前硬件计数器 `CNT`
    uint16_t wrapped_delta = (uint16_t)(current_count - previous_count);//TIM8 是 16 位
    int32_t count_delta = (int32_t)wrapped_delta;

    // 16 位无符号差值 >= 0x8000 ,32768时，表示发生反向计数回卷。
    //这个判断有一个前提：两次读取之间，编码器移动不能超过 32767 格，否则方向会被判反
    if (wrapped_delta >= 0x8000U)
    {
        count_delta -= 0x10000L;
    }

    previous_count = current_count;
    accumulated_count += (uint32_t)count_delta;
   // 反向时 `count_delta` 为负，转成无符号再相加
    if (accumulated_count <= INT32_MAX)
    {
        return (int32_t)accumulated_count;
    }
    return -1 - (int32_t)(UINT32_MAX - accumulated_count);  // 安全还原二补码负区间。
    //`accumulated_count <= INT32_MAX`，说明还在正数范围，直接转换即可。
    //若已经大于 `INT32_MAX`，说明总位置其实是负数，这时候不能直接强制转换（C 语言里这是实现定义的行为），
    //所以用 `-1 - (int32_t)(UINT32_MAX - accumulated_count)` 把二补码负区间安全还原出来：
    //`0xFFFFFFFF` 得到 -1，`0x80000000` 得到最小负数。
}
