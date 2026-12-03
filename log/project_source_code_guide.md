# 多板 STM32 状态监测系统：完整源码深度精讲

本讲解严格对照工作区当前源码编写，覆盖从 **HAL 底层外设初始化与中断向量** 到 **板间协议通信、主控调度状态机、从节点缓存与 6 种传感器驱动** 的全部核心代码。

---

## 一、系统硬件映射与基础外设配置

整个系统由 1 块主控板（`STM32F767_Hub`）和 3 块采集从节点（`STM32F103ZET61`、`STM32F103ZET62`、`STM32F103C8T6`）组成。主控与从节点之间通过独立的 `115200 bps`、`8N1`、`无硬件流控` 的串口点对点连接。

### 1.1 四块板硬件资源与职责对照表

| 工程名称 | 系统主频 / 时基 | 板间通信串口（引脚） | 本地串口 / 调试口 | 外设与传感器配置 |
| :--- | :--- | :--- | :--- | :--- |
| `STM32F767_Hub` | HSE 25 MHz 经 PLL 倍频（`M=25, N=432, P=2` -> 216 MHz），开启 Over-Drive，7 Flash Wait States | `USART2` (`PD5/PD6` -> 节点 1)<br>`USART6` (`PC6/PC7` -> 节点 2)<br>`USART3` (`PD8/PD9` -> 节点 3) | `USART1` (`PA9/PA10` -> PC 上位机，无接收中断，仅阻塞发) | 4 路串口均为 `115200 8N1`；`USART2/3/6` 开启 NVIC 中断（抢占优先级 `5`，子优先级 `0`） |
| `STM32F103ZET61` | HSE 8 MHz 经 PLL `x9` -> `72 MHz`；`APB1=36 MHz`；`APB2=72 MHz`；`ADCCLK = PCLK2/6 = 12 MHz` | `USART2` (`PA2/PA3`，NVIC 优先级 `5,0`) | `USART1` (`PA9/PA10`) | `I2C1` (`PB6/PB7`, `100 kHz`) 接 **MPU6050** (`0x68`)<br>`ADC1` (`IN1 -> PA1`, 采样时间 `55.5 Cycles`, 软件触发单次) |
| `STM32F103ZET62` | HSE 8 MHz 经 PLL `x9` -> `72 MHz` | `USART2` (`PA2/PA3`，NVIC 优先级 `5,0`) | `USART1` (`PA9/PA10`) | `TIM8` (`PC6/PC7`, `Encoder Mode TI12`, `Period=65535`, `IC1/IC2Filter=8`)<br>`I2C2` (`PB10/PB11`, `100 kHz`) 接 **VL53L0X** (`0x29`) |
| `STM32F103C8T6` | HSE 8 MHz 经 PLL `x9` -> `72 MHz` | `USART2` (`PA2/PA3`，NVIC 优先级 `5,0`) | `USART1` (`PA9/PA10`) | `I2C1` (`PB6/PB7`, `100 kHz`) 接 **LPS22HB** (`0x5C`)<br>`I2C2` (`PB10/PB11`, `100 kHz`) 接 **MS5837-02BA** (`0x76`) |

> [!NOTE]
> 所有工程的 `SysTick_Handler()`（位于 [stm32f7xx_it.c](file:///e:/desk/program/STM32F767_Hub/Core/Src/stm32f7xx_it.c#L185-L194) 和 [stm32f1xx_it.c](file:///e:/desk/program/STM32F103C8T6/Core/Src/stm32f1xx_it.c#L184-L193)）每 `1 ms` 调用一次 `HAL_IncTick()`，全项目所有周期调度与超时判断使用的 `HAL_GetTick()` 都源自这个 `1 ms` 系统滴答。

---

## 二、全链路运行骨架：字节如何从硬件引脚进入业务代码

很多初学者看 STM32 HAL 代码卡壳，是因为找不到 **`USART2_IRQHandler` 怎么跑到了 `app_hub.c` 或 `app_node_link.c` 里**。下面把中断回调链条完全串起来：

```mermaid
sequenceDiagram
    participant HW as "UART 硬件外设"
    participant IT as "stm32xx_it.c"
    participant HAL as "HAL_UART_IRQHandler"
    participant CB as "app_hub.c / app_node_link.c"
    participant LINK as "link_uart.c"
    participant LOOP as "main.c while(1) 主循环"

    Note over CB,LINK: 上电初始化时调用 link_uart_start() 挂起 1 字节接收中断
    HW->>IT: 收到 1 个字节，触发 USARTx_IRQn
    IT->>HAL: 调用 HAL_UART_IRQHandler(&huartx)
    HAL->>HAL: 将字节存入 &link->rx_byte
    alt 接收正常
        HAL->>CB: 回调 HAL_UART_RxCpltCallback(uart)
        CB->>LINK: 调用 link_uart_on_rx(&link)
        LINK->>LINK: 拼接行缓冲；遇 '\n' 置 ready = true
        LINK->>HW: 再次调用 HAL_UART_Receive_IT 续接下 1 字节
    else 发生 ORE/FE/NE 等串口错误
        HAL->>CB: 回调 HAL_UART_ErrorCallback(uart)
        CB->>LINK: 调用 link_uart_on_error(&link)
        LINK->>LINK: 清 ORE，置 discard = true 丢弃坏帧，必要时重挂 RX
    end
    LOOP->>LINK: 主循环调用 link_uart_take()
    LINK-->>LOOP: 若 ready==true，拷贝出整行并清 ready=false
```

- 在主控端，[stm32f7xx_it.c](file:///e:/desk/program/STM32F767_Hub/Core/Src/stm32f7xx_it.c#L206-L243) 中的 `USART2_IRQHandler`、`USART3_IRQHandler`、`USART6_IRQHandler` 会调 `HAL_UART_IRQHandler`，HAL 库收满 1 字节或检测到错误后回调 [app_hub.c](file:///e:/desk/program/STM32F767_Hub/User/App/app_hub.c#L170-L186) 中的 `HAL_UART_RxCpltCallback` / `HAL_UART_ErrorCallback`。
- 在从节点端，[stm32f1xx_it.c](file:///e:/desk/program/STM32F103C8T6/Core/Src/stm32f1xx_it.c#L205-L214) 中的 `USART2_IRQHandler` 触发后，最终回调 [app_node_link.c](file:///e:/desk/program/STM32F103C8T6/User/App/app_node_link.c#L115-L129) 中对应函数（只响应 `uart == &huart2`）。

---

## 三、通信基础设施：`link_uart.h` 与 `link_uart.c` 逐行精讲

四块板共用完全同一份 [link_uart.h](file:///e:/desk/program/STM32F767_Hub/User/Comm/link_uart.h) 和 [link_uart.c](file:///e:/desk/program/STM32F767_Hub/User/Comm/link_uart.c)（经文件哈希比对 4 份代码完全一致）。

### 3.1 协议格式与数据结构
协议采用纯 ASCII 行文本，便于直接接串口助手抓包排查：
- **帧格式**：`TYPE,node,seq` 或 `TYPE,node,seq,payload`，末尾以 `\n` 结束（发送端追加 `\n`，接收端忽略 `\r`）。
- **字段约束**（见 [link_uart.h](file:///e:/desk/program/STM32F767_Hub/User/Comm/link_uart.h#L13-L41)）：
  - `LINK_LINE_CAPACITY = 224U`：单行最长 223 个有效字符 + 1 个 `\0`。
  - `link_frame.type[5]`：命令类型最长 4 字符（如 `PING`、`PONG`、`GET`、`DATA`）。
  - `link_frame.node`、`link_frame.seq`：`uint16_t` 十进制无符号整数（0~65535）。
  - `link_frame.payload`：`const char *` 指针，**零拷贝**直接指向传入缓冲区的正文位置；无正文时为 `NULL`。

### 3.2 中断接收核心：`link_uart_on_rx()` 逐行剖析
这段代码位于 [link_uart.c](file:///e:/desk/program/STM32F767_Hub/User/Comm/link_uart.c#L67-L101)，体现了无锁单生产者（中断）-单消费者（主循环）的同步技巧：

```c
void link_uart_on_rx(link_uart *link)
{
    if (HAL_UART_GetError(link->uart) != HAL_UART_ERROR_NONE) // 检查当前 HAL 外设句柄是否记录了串口错误（如 ORE 溢出、帧错）
    {
        return; // 不清除错误也不重挂，直接返回让 HAL_UART_IRQHandler 继续触发 ErrorCallback 统一处理
    }

    uint8_t byte = link->rx_byte; // 取出刚刚通过 HAL_UART_Receive_IT 写入的 1 个字节
    if (byte == '\n') // 判断是否收到帧结束符（换行符）
    {
        if (!link->ready && !link->discard && link->used != 0U) // 仅当旧帧已被主循环取走、本行未标记丢弃且非空行时才提交
        {
            link->line[link->used] = '\0'; // 在行尾写入 C 字符串结束符 NUL
            link->received_ms = HAL_GetTick(); // 在帧完整到达的中断时刻打时间戳，供主控判断应答是否超时
            link->ready = true; // 置位 ready 标志，通知主循环可以安全拷贝这行数据
        }
        link->used = 0U; // 无论本行提交还是被丢弃，遇到 '\n' 后都归零长度，准备下一行
        link->discard = false; // 清除丢弃状态，从下一字节起恢复正常接收同步
    }
    else if (byte != '\r' && !link->discard) // 忽略回车符 '\r'；若本行已被标记为异常丢弃，也直接跳过中间字节
    {
        // 若上一帧主循环还没来得及取走（ready=true）、收到不可见控制字符（非 32~126）、或行缓冲已满
        if (link->ready || byte < 32U || byte > 126U || link->used >= LINK_LINE_CAPACITY - 1U)
        {
            link->discard = true; // 置位 discard，将该行剩余字符全部扔掉，直到下一个 '\n' 重新对齐帧边界
        }
        else
        {
            link->line[link->used++] = (char)byte; // 合法可打印 ASCII 字符顺序写入行缓冲区
        }
    }

    (void)restart_rx_it(link); // 无论本字节处理结果如何，立刻挂起下一次 1 字节中断接收
}
```

**为什么要这么写？**
- **`volatile` 修饰**：`line`、`ready`、`received_ms`、`rx_restart_needed` 在结构体定义中都加了 `volatile`，防止编译器优化导致主循环读不到中断修改后的值。
- **丢弃重同步机制 (`discard`)**：当串口刚上电收到半截残包、或者遇到干扰乱码（`byte < 32 || byte > 126`）时，直接扔掉直到 `\n` 为止，保证下一帧从干净的 `\n` 之后重新对齐。
- **自愈兜底 (`rx_restart_needed`)**：如果 `HAL_UART_Receive_IT` 因为总线忙或硬件锁状态偶尔返回非 `HAL_OK`，`restart_rx_it()` 会置位 `rx_restart_needed = true`；之后主循环每次调用 `link_uart_take()` 时，每隔 `100 ms`（`LINK_RX_RETRY_MS`）会自动重试挂接接收中断，避免串口永久“假死”。

### 3.3 帧头解析：`read_u16()` 与 `link_parse()`
位于 [link_uart.c](file:///e:/desk/program/STM32F767_Hub/User/Comm/link_uart.c#L36-L58) 和 [L150-L186](file:///e:/desk/program/STM32F767_Hub/User/Comm/link_uart.c#L150-L186)：
1. 先找第一个逗号 `strchr(line, ',')`：拒绝没有逗号、命令为空、或命令长度 `>= 5` 的帧。
2. 用 `read_u16(&field, &frame->node)` 解析节点号：必须至少有一位 `'0'~'9'` 数字（拒绝负号、空格、空字段），且用 `uint32_t value` 累加并实时检查 `value > UINT16_MAX` 防止 16 位溢出回卷。
3. 校验节点号后紧跟 `','`，跳过后再解析 `frame->seq`。
4. 检查序号后面：如果是 `'\0'`，说明是控制帧（`PING`/`PONG`/`GET`），`frame->payload = NULL`；如果是 `','` 且后面不是空串（`field[1] != '\0'`），则 `frame->payload = field + 1`；否则一律判非法。

---

## 四、主控调度核心：`STM32F767_Hub` 源码精讲

主控 [main.c](file:///e:/desk/program/STM32F767_Hub/Core/Src/main.c#L66-L112) 的流程极其精炼：
1. `MPU_Config()` -> `HAL_Init()` -> `SystemClock_Config()`（216 MHz）-> 初始化 `GPIO` 和 `USART1/2/3/6`；
2. `app_hub_init()`：启动 3 路接收中断并初始化交错时刻；
3. `while (1)` 内不断调用 `app_hub_run()`。

### 4.1 关键常量与节点上下文 (`app_hub.c`)
在 [app_hub.c](file:///e:/desk/program/STM32F767_Hub/User/App/app_hub.c#L12-L47)：
- `HUB_POLL_PERIOD_MS = 100U`：单个节点每 `100 ms` 轮询一次（即 `10 Hz`）。
- `HUB_RESPONSE_TIMEOUT_MS = 75U`：发出请求后最多等 `75 ms`（小于 `100 ms` 周期，确保超时后有余量进入下一轮）。
- `HUB_MAX_TIMEOUTS = 5U`：连续超时 5 次退回 `PING` 握手。
- **交错启动配置表**：
  - 节点 1（`&huart2`）：`init_lead_ms = 100` -> `last_request_ms = now_ms - 100`，上电第 1 轮立刻发 `PING,1,1`；
  - 节点 2（`&huart6`）：`init_lead_ms = 50` -> `last_request_ms = now_ms - 50`，约 `50 ms` 后发 `PING,2,1`；
  - 节点 3（`&huart3`）：`init_lead_ms = 25` -> `last_request_ms = now_ms - 25`，约 `75 ms` 后发 `PING,3,1`。
  - **作用**：三路串口本来都用阻塞发送 `HAL_UART_Transmit`，错开相位后，同一时间片最多只发一条请求，大大降低互相挤占总线与延迟的风险。

### 4.2 单节点调度逻辑 `service_node()` 逐段精讲
位于 [app_hub.c](file:///e:/desk/program/STM32F767_Hub/User/App/app_hub.c#L85-L144)，代码分 **4 个严格顺序的段落**：

```c
static void service_node(hub_node *node, uint32_t now_ms)
{
    char line[LINK_LINE_CAPACITY]; // 临时行缓冲区，用于接收或组装发送文本
    uint32_t received_ms = 0U; // 用于接收中断记录的帧到达毫秒时刻
    link_frame reply; // 存放解析后的帧头和正文指针

    // 【第 1 段：先收帧与同步恢复状态】
    bool has_line = link_uart_take(&node->link, line, &received_ms); // 取走完整帧并驱动底层接收中断低频重挂
    node->enabled = !node->link.rx_restart_needed; // 仅当接收中断正常挂载时才认为该链路可用

    // 【第 2 段：匹配在途请求的合法应答】
    if (has_line && node->waiting && // 确实收到完整帧，且当前正在等待应答
        received_ms - node->sent_ms < HUB_RESPONSE_TIMEOUT_MS && // 用到达时刻减发送时刻，确认未超过 75 ms 窗口
        link_parse(line, &reply) && // 文本帧格式合法
        reply.node == node->node && reply.seq == node->seq) // 节点号与当前请求序号严格一致（过滤迟到的旧包）
    {
        bool is_pong = !node->probed && strcmp(reply.type, "PONG") == 0 && reply.payload == NULL; // 未握手时只认无正文 PONG
        bool is_data = node->probed && strcmp(reply.type, "DATA") == 0 && // 已握手时只认 DATA
                       reply.payload != NULL && strchr(reply.payload, '|') != NULL; // 且正文必须带 '|' 分隔双槽数据
        if (is_pong || is_data)
        {
            node->waiting = false; // 结束本轮等待状态
            node->probed = true; // 无论之前是 PONG 还是 DATA，都确认链路处于已建链 GET 模式
            node->timeout_count = 0U; // 清零连续超时计数
            (void)link_uart_send(&huart1, line); // 通过 USART1 原样转发合法应答给 PC 上位机
        }
    }

    // 【第 3 段：超时判定与重握手退避】
    if (node->waiting && now_ms - node->sent_ms >= HUB_RESPONSE_TIMEOUT_MS) // 若仍在等待且当前时间已达 75 ms 阈值
    {
        node->waiting = false; // 放弃等待本序号，避免卡死后续轮询
        ++node->timeout_count; // 累计一次连续超时
        if (node->timeout_count >= HUB_MAX_TIMEOUTS) // 若连续超时达到 5 次
        {
            node->probed = false; // 退回未探测状态，下轮改发 PING 检测节点是否重启或掉线重连
            node->timeout_count = 0U; // 清零计数避免重复触发退避
        }
        log_event("TIMEOUT", node); // 向 USART1 上报诊断事件 "TIMEOUT n=<id> seq=<seq>"
    }

    // 【第 4 段：按周期发起下一轮请求】
    if (!node->enabled || node->waiting || now_ms - node->last_request_ms < HUB_POLL_PERIOD_MS) // 链路不可用、在途等待或未满 100ms 周期
    {
        return; // 本轮不发新请求
    }

    node->last_request_ms = now_ms; // 记录本次调度发射时刻（保证 100 ms 固定间隔）
    ++node->seq; // 递增请求序号（uint16_t 达到 65535 后自然回卷为 0）
    int length = snprintf(line, sizeof(line), "%s,%u,%u", // 根据 probed 状态决定发 GET 还是 PING
                          node->probed ? "GET" : "PING",
                          (unsigned)node->node, (unsigned)node->seq);
    if (length > 0 && (size_t)length < sizeof(line) &&
        link_uart_send(node->link.uart, line)) // 阻塞发送请求帧到对应从节点串口
    {
        node->sent_ms = HAL_GetTick(); // 必须在发送完成后再取真实时刻作为超时起点（剔除阻塞发送耗时）
        node->waiting = true; // 进入等待应答状态
    }
    else
    {
        log_event("TX_ERR", node); // 发送失败向 PC 上报 TX_ERR
    }
}
```

> [!IMPORTANT]
> 留意第 96 行与第 137 行的配合：`sent_ms` 是在 `link_uart_send()` **发送完成之后**才记录的，而应答匹配检查的是 **`received_ms`（中断收到 `\n` 的时刻）`- sent_ms < 75`**。这样可以防止因为主循环先去处理其他节点耽误了几毫秒而误判超时，同时也能过滤掉上一轮迟到很久的旧包。

---

## 五、从节点共用底座：`app_node_link.c` 与 `debug_uart.c`

三块 F103 的通信应答全部由同一份 [app_node_link.c](file:///e:/desk/program/STM32F103C8T6/User/App/app_node_link.c) 实现，而本地调试口打印统一由 [debug_uart.c](file:///e:/desk/program/STM32F103C8T6/User/Bsp/debug_uart.c) 提供 `send_line()`（阻塞发送至 `&huart1`，超时 `20 ms`）。

### 5.1 双槽缓存机制 (`records[2]`)
每块 F103 有两个槽位：`node_first` (0) 和 `node_second` (1)，每个槽位结构为：
- `char text[96]`：存放去掉末尾 `\r\n` 的传感器结果文本；**空字符串 `""` 代表当前无效**。
- `uint32_t sample_ms`：记录最近一次成功写入的系统毫秒时间。

核心接口函数：
1. **`app_node_sample_update(slot, line)`**（第 45~67 行）：
   - 传感器出错时调用 `app_node_sample_update(slot, NULL)`，直接把 `records[slot].text[0] = '\0'`，**立刻作废旧数据**。
   - 传感器正常时传入格式化的调试文本（如 `"ENC count=128\r\n"`），函数通过 `size_t length = strcspn(line, "\r\n")` 计算出不含 `\r\n` 的长度，若未超过 95 字节则拷贝并补 `\0`，同时更新 `sample_ms = HAL_GetTick()`。
2. **`sample_text(slot, now_ms)`**（第 34~43 行）：
   - 只要满足以下任一条件：`slot > node_second`、`text[0] == '\0'`、或 **`now_ms - sample_ms > 500U`（`NODE_SAMPLE_EXPIRE_MS`）**，就返回 `"NA"`；否则返回缓存字符串。
3. **`app_node_link_run()`**（第 75~113 行）：
   - 取帧并解析，校验 `request.node == local_node && request.payload == NULL`（忽略发给别人或畸形带参的请求）；
   - 收到 `"PING"` -> 回复 `"PONG,<id>,<seq>"`；
   - 收到 `"GET"` -> 获取当前统一时间 `now_ms = HAL_GetTick()`，调用两次 `sample_text()` 拼成 `"DATA,<id>,<seq>,<slot0>|<slot1>"` 并通过 `&huart2` 发送。

---

## 六、三大从节点传感器源码逐个拆解

### 6.1 节点 1（`STM32F103ZET61`）：`MPU6050` + `ADC1`

入口 [main.c](file:///e:/desk/program/STM32F103ZET61/Core/Src/main.c#L99-L114)：初始化 `app_imu_init()`、`app_adc_init()`、`app_node_link_init(1U)`，主循环依次运行 `app_node_link_run()`、`app_imu_run()`、`app_adc_run()`。

#### (1) `MPU6050`（I2C1，7 位地址 `0x68`）
- **驱动 [mpu6050.c](file:///e:/desk/program/STM32F103ZET61/User/Drivers/mpu6050.c)**：
  - `mpu6050_init()`：先读 `WHO_AM_I (0x75)`，必须等于 `0x68`（否则区分返回 `mpu6050_i2c_error` 或 `mpu6050_bad_id`）。接着连续写入两段寄存器：
    - `0x6B (PWR_MGMT_1) = 0x01`（退出睡眠，选 X 轴陀螺仪 PLL 作为时钟源）与 `0x6C = 0x00`（使能全部 6 轴）；
    - `0x19 (SMPLRT_DIV) = 0x09`（内部 1 kHz / (1 + 9) = `100 Hz`）、`0x1A = 0x03`（DLPF 滤波档位 3）、`0x1B = 0x00`（陀螺仪量程 `±250 °/s`）、`0x1C = 0x00`（加速度计量程 `±2 g`）。
  - `mpu6050_read_data()`：从 `0x3B (ACCEL_XOUT_H)` 一次连读 `14` 字节（依次为 `AX, AY, AZ, TEMP, GX, GY, GZ`，每项大端 2 字节），由 `decode_int16()` 转回有符号 `int16_t`。
- **应用 [app_imu.c](file:///e:/desk/program/STM32F103ZET61/User/App/app_imu.c)**：
  - 正常每 `100 ms` 读一次，拼出 `"IMU_RAW ms=%lu AX=%d AY=%d AZ=%d GX=%d GY=%d GZ=%d\r\n"` 更新到 `node_first` 并打印到 `USART1`；若读取失败则立即传 `NULL` 撤销槽 0、置 `sensor_ready = false`，此后每 `1000 ms` 尝试重连。

#### (2) `ADC1`（PA1，12 位单次转换）
- **驱动 [adc_input.c](file:///e:/desk/program/STM32F103ZET61/User/Drivers/adc_input.c)**：
  - `adc_input_calibrate()`：调用 `HAL_ADCEx_Calibration_Start(&hadc1)` 进行上电自校准。
  - `adc_input_read()`：`HAL_ADC_Start` -> `HAL_ADC_PollForConversion(&hadc1, 10U)` 等待最多 `10 ms` -> `HAL_ADC_GetValue` 读值 -> `HAL_ADC_Stop`（用三目表达式保证既能停掉 ADC 又能把转换阶段的失败码完整透传给上层）。
- **应用 [app_adc.c](file:///e:/desk/program/STM32F103ZET61/User/App/app_adc.c)**：
  - 正常每 `100 ms` 读一次，换算公式 `(raw * 3300U + 2047U) / 4095U`（`+ 2047U` 实现整数四舍五入），拼成 `"ADC raw=%lu mv=%lu\r\n"` 更新到 `node_second`。

---

### 6.2 节点 2（`STM32F103ZET62`）：`TIM8` 正交编码器 + `VL53L0X` 测距

入口 [main.c](file:///e:/desk/program/STM32F103ZET62/Core/Src/main.c#L99-L115)：初始化 `app_encoder_init(HAL_GetTick())`、`app_tof_init()`、`app_node_link_init(2U)`；主循环先执行 `app_node_link_run()`，再取一次 `now_ms = HAL_GetTick()` 依次传入 `app_encoder_run(now_ms)` 和 `app_tof_run(now_ms)`。

#### (1) `TIM8` 编码器（PC6/PC7，硬件正交 4 倍频）
- **外设配置 [tim.c](file:///e:/desk/program/STM32F103ZET62/Core/Src/tim.c#L43-L62)**：`Period = 65535`，`TIM_ENCODERMODE_TI12`（A/B 双相边沿均计数），`IC1Filter = 8`、`IC2Filter = 8`（开启硬件数字滤波抑制脉冲抖动）。
- **驱动 [encoder.c](file:///e:/desk/program/STM32F103ZET62/User/Drivers/encoder.c)**：
  - `encoder_start()`：将 `TIM8->CNT`、软件快照 `previous_count`、累计值 `accumulated_count` 全部清零，启动 `HAL_TIM_Encoder_Start(&htim8, TIM_CHANNEL_ALL)`。
  - `encoder_read_count()`（精妙防回卷与防溢出逻辑）：

```c
int32_t encoder_read_count(void)
{
    uint16_t current_count = (uint16_t)__HAL_TIM_GET_COUNTER(&htim8); // 读取当前 16 位硬件计数器值（0~65535）
    uint16_t wrapped_delta = (uint16_t)(current_count - previous_count); // 利用 16 位无符号自然回卷求增量
    int32_t count_delta = (int32_t)wrapped_delta; // 先视为正向增量（0~65535）

    if (wrapped_delta >= 0x8000U) // 若差值 >= 32768（半量程），说明实际是反向反转越过 0 点回卷
    {
        count_delta -= 0x10000L; // 减去 65536 还原为负增量（例如从 2 反转到 65534，wrapped_delta=65532 -> -4）
    }

    previous_count = current_count; // 更新本次硬件快照，供下一次差分使用
    accumulated_count += (uint32_t)count_delta; // 在无符号 32 位域累加，避免 C 语言有符号整数溢出的未定义行为

    if (accumulated_count <= INT32_MAX) // 若在有符号正数区间（0 ~ 2^31-1）
    {
        return (int32_t)accumulated_count; // 直接强转返回
    }
    return -1 - (int32_t)(UINT32_MAX - accumulated_count); // 利用无符号减法安全映射回 int32_t 负数区间
}
```

- **应用 [app_encoder.c](file:///e:/desk/program/STM32F103ZET62/User/App/app_encoder.c)**：
  - **快采慢发**：每 `10 ms` 调一次 `encoder_read_count()` 确保单次增量绝不超过半量程 `32768` 脉冲；每 `100 ms` 才格式化 `"ENC count=%ld\r\n"` 更新到 `node_first`。

#### (2) `VL53L0X` 激光测距（I2C2，7 位地址 `0x29`）
- **驱动 [tof.c](file:///e:/desk/program/STM32F103ZET62/User/Drivers/tof.c)**：
  - `tof_start()`：先读 `VL53L0X_REG_IDENTIFICATION_MODEL_ID` 验证为 `0xEE`，再调 `VL53L0X_DataInit()`。
  - **偏移校准保存/恢复（第 42~57 行）**：因为芯片不断电时重复调用 `DataInit()` 会擦除出厂 NVM 偏移补偿，代码首次成功时把 `saved_offset_um` 读出保存，后续故障重连时调用 `VL53L0X_SetOffsetCalibrationDataMicroMeter()` 写回。
  - 完成 `StaticInit`、SPAD 管理、参考校准后，配置为 `VL53L0X_DEVICEMODE_CONTINUOUS_TIMED_RANGING`（连续定时测距），测量周期 `100 ms` 并启动测量。
  - `tof_poll()`：查 `GetMeasurementDataReady` -> 未就绪返回 `tof_pending`；就绪后读测量结构并立即 `ClearInterruptMask` 清中断；若 `RangeStatus != 0` 返回 `tof_invalid`，否则输出 `RangeMilliMeter` 并返回 `tof_valid`。
- **应用 [app_tof.c](file:///e:/desk/program/STM32F103ZET62/User/App/app_tof.c)**：
  - 每 `10 ms` 轮询一次 `tof_poll()`；有效则更新 `node_second` 为 `"TOF mm=%u\r\n"`；`tof_invalid` 只撤销槽 1 不重启芯片；`tof_pending` 持续超过 `500 ms`（`TOF_RESULT_TMO_MS`）或遇到 `tof_io_error` 则撤销槽 1 并 `1000 ms` 后重连。

---

### 6.3 节点 3（`STM32F103C8T6`）：`LPS22HB` 气压 + `MS5837-02BA` 水压

入口 [main.c](file:///e:/desk/program/STM32F103C8T6/Core/Src/main.c#L98-L114)：在初始化后，主循环调用顺序为 **`app_node_link_run()` -> `app_lps22hb_run()` -> `app_node_link_run()` -> `app_ms5837_run()`**，在两个 I2C 传感器之间插入一次通信处理，进一步压缩请求响应延迟。

#### (1) `LPS22HB` 气压温度传感器（I2C1，7 位地址 `0x5C`）
- **驱动 [lps22hb.c](file:///e:/desk/program/STM32F103C8T6/User/Drivers/lps22hb.c)**：
  - `lps22hb_init()`：读 `WHO_AM_I (0x0F)` 校验 `0xB1`，写 `CTRL_REG2 (0x11) = 0x00`（禁用地址自增 `IF_ADD_INC=0` 与 FIFO），写 `CTRL_REG1 (0x10) = 0x32`（`25 Hz` 连续采样 + `BDU=1` 块数据更新保护）。
  - `lps22hb_read()`：先读 `STATUS_REG (0x27)`，必须 `(status & 0x03) == 0x03`（气压和温度新数据均就绪）才继续，否则返回 `lps22hb_not_ready`。
  - **BDU 顺序读约束（第 43~50 行）**：开启 `BDU=1` 后芯片会锁住输出寄存器防止高低字节撕裂，ST 手册要求读序最后一字节必须是 `PRESS_OUT_H (0x2A)` 才能解锁下一次更新，因此驱动用常量表 `{0x2B, 0x2C, 0x28, 0x29, 0x2A}` 逐字节读取。
  - **单位换算（第 75~88 行）**：对 24 位气压原始值 `p_raw`（若 `bit23` 为 1 则减 `0x1000000`）和 16 位温度原始值 `t_raw`（若 `bit15` 为 1 则减 `0x10000`）做补码符号扩展；`*pressure_pa = (p_raw * 100) / 4096`（`4096 LSB/hPa` 转 `Pa`），`*temperature_centi = t_raw`（`100 LSB/°C` 即直接为 `0.01 °C`）。
- **应用 [app_lps22hb.c](file:///e:/desk/program/STM32F103C8T6/User/App/app_lps22hb.c)**：
  - 每 `200 ms` 读取一次，更新 `node_first` 为 `"LPS22HB p_pa=%ld t_centi=%ld\r\n"`；若持续 `1000 ms` 返回 `not_ready` 则判 `LPS22HB TIMEOUT` 并触发重初始化。

#### (2) `MS5837-02BA` 水压温度传感器（I2C2，7 位地址 `0x76`）
- **驱动 [ms5837.c](file:///e:/desk/program/STM32F103C8T6/User/Drivers/ms5837.c)**：
  - `ms5837_init()`：发复位命令 `0x1E` 并等待 `10 ms` 后，读出 PROM 第 `0~6` 字校准系数，做 `prom_crc4()` 4 位 CRC 校验，同时校验 `calibration[1..6]` 按位或不为 0（防止 SDA 接地读回全零时误通过 `CRC=0`）。
  - **非阻塞三态转换状态机 `ms5837_poll()`**：每次 OSR1024 转换硬件需要约 `4 ms`（`MS5837_CONV_WAIT_MS`）。为避免阻塞通信，拆为 3 个状态：
    1. `ms5837_state_idle` -> 发压力转换命令 `0x44`（D1），记录 `conv_start_ms = HAL_GetTick()`，切入 `wait_d1` 并返回 `ms5837_pending`；
    2. `ms5837_state_wait_d1` -> 检查 `(int32_t)(now_ms - conv_start_ms) < 4`（有符号强转防外部时间略早导致的无符号下溢），未满则直接返回 `pending` 让出 CPU；满 4 ms 后发 `0x00` 读 24 位 `d1_raw`（读回 `0` 判错误），接着发温度转换命令 `0x54`（D2），重记 `conv_start_ms`，切入 `wait_d2`；
    3. `ms5837_state_wait_d2` -> 等满 4 ms 后读出 `d2_raw`，重置回 `idle`，并用 `int64_t` 执行一阶温压计算；若温度 `< 2000`（低于 `20.00 °C`）再叠加 `MS5837-02BA` 专用的二阶低温补偿公式，输出 Pa 和 `0.01 °C`。
- **应用 [app_ms5837.c](file:///e:/desk/program/STM32F103C8T6/User/App/app_ms5837.c)**：
  - 每 `200 ms` 启动一轮非阻塞采样（`sampling = true`），在 `wait_d1` / `wait_d2` 等待的几个毫秒内主循环持续飞转响应 `app_node_link_run()`，拿到 `ms5837_ok` 后更新 `node_second` 为 `"MS5837 p_pa=%ld t_centi=%ld\r\n"`。

---

## 七、从当前源码理解项目设计的“演进脉络”

读完当前源码后，再看 [STM32_Gateway_Phase1_Guide.md](file:///e:/desk/program/code_guildence/STM32_Gateway_Phase1_Guide.md)，就能完全理解为什么项目要规划下一步改造：
1. **为什么现在还要升级 DMA + 环形队列？**
   当前的 [link_uart.c](file:///e:/desk/program/STM32F767_Hub/User/Comm/link_uart.c) 接收靠**每字节触发一次中断**，在 `115200 bps` 下每收 100 字节就要进出中断 100 次；发送用 `HAL_UART_Transmit` **死等最多 30 ms**。一旦某路 I2C 读传感器卡住或串口线受干扰，就容易发生 `ORE` 溢出或拖慢其他节点调度。
2. **为什么现在 `link_parse()` 只做格式解析不校验内容？**
   当前只有可打印 ASCII 检查和 `\n` 边界同步，长线通信如果某一位比特翻转（比如把 `123` 变成 `923`），`link_parse()` 无法识别，所以第一阶段升级指南才会在帧尾追加 `*XXXX`（CRC-16/CCITT-FALSE）校验。
