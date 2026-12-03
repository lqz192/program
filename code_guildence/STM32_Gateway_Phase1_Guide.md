# 多节点状态监测网关：第一阶段实施代码编写指南

本指南用于指导完成多节点状态监测网关项目的**第一阶段改造**，在现有 `STM32F767_Hub` 与三块 F103 从节点的基础上，解决物理链路稳定性、串口单字节中断开销、发送阻塞及报文无校验问题，具体包括：

1. **硬件层**：排查并固化 `STM32F103C8T6` 的 `LPS22HB`（I2C1）连接，消除间歇性 `NA`。
2. **CubeMX 配置**：基于 **STM32CubeMX 6.18.1**，为四块板开启串口 **DMA + IDLE**（并同步外部高速晶振 HSE + PLL 与 `TIM8` 编码器滤波配置，避免重新生成代码覆盖现有设置）。
3. **通信驱动重构**：将四块板共用的 `link_uart` 模块升级为 **DMA + IDLE 接收 + 双软件环形队列（RX/TX RingBuffer）**，彻底消除主循环阻塞。
4. **协议校验升级**：在板间文本帧末尾增加 **`*XXXX`（CRC-16/CCITT-FALSE）** 校验字段，防止长线干扰导致的数据污染。

| 工程目录 | `.ioc` 文件名 | MCU 型号与封装 | 固件包版本 | 节点角色 |
| :--- | :--- | :--- | :--- | :--- |
| `STM32F767_Hub` | `STM32F767_Hub.ioc` | `STM32F767IGTx` (`LQFP176`) | `STM32Cube FW_F7 V1.17.4` | 主控调度网关 |
| `STM32F103ZET61` | `STM32F103ZET61.ioc` | `STM32F103ZETx` (`LQFP144`) | `STM32Cube FW_F1 V1.8.7` | 节点 1（MPU6050 + ADC1） |
| `STM32F103ZET62` | `STM32F103VET62.ioc` | `STM32F103ZETx` (`LQFP144`) | `STM32Cube FW_F1 V1.8.7` | 节点 2（TIM8 编码器 + VL53L0X） |
| `STM32F103C8T6` | `STM32F103C8T6.ioc` | `STM32F103C8Tx` (`LQFP48`) | `STM32Cube FW_F1 V1.8.7` | 节点 3（LPS22HB + MS5837-02BA） |

---

## 1. 排查并固化 `STM32F103C8T6` 的 LPS22HB 硬件连接

### 1.1 现有问题与风险
实机日志显示节点 3 的 `MS5837` 全程稳定，而 `LPS22HB` 仅在触碰瞬间恢复 0.6~1.4 秒，其余时间持续返回 `NA`。这表明传感器软件时序与 BDU 读取逻辑正常，故障位于 **I2C1（`PB6` SCL / `PB7` SDA）物理接触或供电稳定性**。若不先固化硬件，后续软件校验无法挽回底层掉线。

### 1.2 实操检查与固化步骤
1. **接本地调试串口定位错误码**：
   * 用 USB-TTL 连接 `STM32F103C8T6` 的 `USART1`（`PA9` TX → USB-TTL `RXD`，`GND` 共地，115200 bps，8N1）。
   * 观察日志区分原因：`LPS22HB INIT_ERR`（地址/上电/ID 未响应）、`LPS22HB READ_ERR`（传输途中 I2C1 丢 ACK）、`LPS22HB TIMEOUT`（芯片掉电复位导致一直未就绪）。
2. **按硬件规范固化接线**：
   * 核对 `PB6`（`I2C1_SCL`）与 `PB7`（`I2C1_SDA`）对 `3.3 V` 均存在 **4.7 kΩ 上拉电阻**（若模块未内置上拉则必须外接）。
   * 核对 `LPS22HB` 模块的 `SDO/SA0` 稳固接 **`GND`**（对应代码地址 `0x5C`），`CS` 稳固接 **`3.3 V`**（启用 I2C 接口）。
   * 缩短 `PB6`/`PB7` 与电源线长度至 **20 cm 以内**，将松动杜邦线更换为带锁扣端子或排针焊接，并在模块 `VCC-GND` 脚附近并联 **100 nF** 去耦电容。
3. **验证标准**：轻晃线束与模块，连续运行 10 分钟 `USART1` 不出现 `INIT_ERR`/`READ_ERR`/`TIMEOUT`，上位机 `DATA,3,...` 第一槽持续输出有效 `LPS22HB p_pa=... t_centi=...`。

---

## 2. STM32CubeMX 6.18.1 完整配置教程

> [!IMPORTANT]
> **硬件依赖与待确认参数**：
> * 以下时钟配置以 **F103 外接 8 MHz 晶振**、**F767 外接 25 MHz 晶振** 为依据（与各工程 `stm32*_hal_conf.h` 中的 `HSE_VALUE` 一致）。操作前请实测确认各板卡焊有对应频点的外部晶振。
> * 因之前已直接在代码中开启了 HSE+PLL 和 `TIM8` 通道 2 滤波，本次修改 `.ioc` 必须同步这些选项，否则点击 `GENERATE CODE` 会将 `SystemClock_Config()` 覆盖回 HSI。

### 2.1 三块 F103 从节点配置（`STM32F103C8T6`、`STM32F103ZET61`、`STM32F103ZET62`）

按顺序对三块 F103 工程分别打开其 `.ioc`（注意节点 2 目录为 `STM32F103ZET62`，工程文件名为 `STM32F103VET62.ioc`），逐项核对并配置：

1. **打开工程与核对芯片**：
   * 启动 **STM32CubeMX 6.18.1** -> `File` -> `Load Project...` 打开对应 `.ioc`。
   * 核对顶部芯片型号：`STM32F103C8T6` 为 `STM32F103C8Tx`（LQFP48），`STM32F103ZET61` / `STM32F103VET62` 为 `STM32F103ZETx`（LQFP144）。
2. **配置外部高速时钟（HSE）与系统核心（SYS）**：
   * 菜单路径：`Pinout & Configuration` -> `System Core` -> `SYS`：
     * `Debug`：保持 **`Serial Wire`**（占用 `PA13`/`PA14`，保留 SWD 下载口）。
     * `Timebase Source`：保持 **`SysTick`**。
   * 菜单路径：`Pinout & Configuration` -> `System Core` -> `RCC`：
     * `High Speed Clock (HSE)`：设为 **`Crystal/Ceramic Resonator`**（启用外部晶振引脚 `PD0`/`PD1` 或 `PH0`/`PH1`）。
3. **配置时钟树（`Clock Configuration` 标签页）**：
   * `Input frequency`：设为 **`8`** MHz。
   * `PLL Source Mux`：选 **`HSE`**；`/PREDIV1`：选 **`/1`**；`PLLMul`：选 **`x9`**。
   * `System Clock Mux`：选 **`PLLCLK`**（`SYSCLK = 72 MHz`、`HCLK = 72 MHz`）。
   * `APB1 Prescaler`：选 **`/2`**（`PCLK1 = 36 MHz`，USART2 与 I2C1/I2C2 时钟）。
   * `APB2 Prescaler`：选 **`/1`**（`PCLK2 = 72 MHz`，USART1 与 TIM8/ADC1 时钟）。
   * **仅 `STM32F103ZET61` 额外设置**：`ADC Prescaler` 选 **`/6`**（保证 `ADCCLK = 12 MHz ≤ 14 MHz`）。
4. **核对原有传感器外设与引脚**：
   * `STM32F103C8T6`：`I2C1`（`PB6/PB7`，`100 kHz`）、`I2C2`（`PB10/PB11`，`100 kHz`）、`USART1`（`PA9/PA10`，115200 bps）。
   * `STM32F103ZET61`：`I2C1`（`PB6/PB7`，`100 kHz`）、`ADC1`（`IN1` -> `PA1`，`55.5 Cycles`，软件触发）、`USART1`（`PA9/PA10`，115200 bps）。
   * `STM32F103ZET62`：`I2C2`（`PB10/PB11`，`100 kHz`）、`TIM8`（`Encoder Mode TI1 and TI2`，`PC6/PC7`，`Period = 65535`，**`IC1Filter = 8` 且将 `IC2Filter` 同步改为 `8`**）、`USART1`（`PA9/PA10`，115200 bps）。
5. **配置板间通信串口 `USART2` 与 DMA**：
   * 菜单路径：`Connectivity` -> `USART2`。
   * `Mode`：**`Asynchronous`**；确认引脚为 `PA2`（`USART2_TX`）和 `PA3`（`USART2_RX`）。
   * `Parameter Settings`：`Baud Rate = 115200` Bits/s，`Word Length = 8 Bits`，`Parity = None`，`Stop Bits = 1`，`Data Direction = Receive and Transmit`，`Over Sampling = 16 Samples`。
   * 切换到 `DMA Settings` 标签页，点击 **`Add`** 添加两路 DMA：
     * **接收通道（`USART2_RX`）**：
       * `DMA Request`：**`USART2_RX`**（`DMA1 Channel 6`）
       * `Direction`：**`Peripheral To Memory`**
       * `Priority`：**`High`**
       * `Mode`：**`Circular`**（循环模式，与 `HAL_UARTEx_ReceiveToIdle_DMA` 配合持续接收）
       * `Increment Address`：Peripheral **不勾选**，Memory **勾选**
       * `Data Width`：Peripheral **`Byte`**，Memory **`Byte`**
     * **发送通道（`USART2_TX`）**：
       * `DMA Request`：**`USART2_TX`**（`DMA1 Channel 7`）
       * `Direction`：**`Memory To Peripheral`**
       * `Priority`：**`Medium`**
       * `Mode`：**`Normal`**（单次发送模式，配合 `TxCpltCallback` 续传发送环）
       * `Increment Address`：Peripheral **不勾选**，Memory **勾选**
       * `Data Width`：Peripheral **`Byte`**，Memory **`Byte`**
6. **配置中断（`NVIC Settings`）**：
   * 在 `USART2` -> `NVIC Settings`（或 `System Core` -> `NVIC`）确保勾选以下三项，优先级均设为 **`Preemption Priority = 5`、`Sub Priority = 0`**：
     * `USART2 global interrupt`（必须开启，用于触发 IDLE 空闲中断与发送完成 TC 中断）
     * `DMA1 channel6 global interrupt`
     * `DMA1 channel7 global interrupt`
7. **中间件与代码生成设置**：
   * `Middleware and Software Packs`：不启用额外中间件（裸机运行）。
   * `Project Manager` -> `Project`：确认 `Toolchain / IDE = CMake`，`Compiler/Linker = GCC`（F103ZET62 的 Project Name 保持 `STM32F103VET62`，生成后注意核对不要覆盖根目录自建的 `CMakeLists.txt`）。
   * `Project Manager` -> `Code Generator`：勾选 `Generate peripheral initialization as a pair of '.c/.h' files per peripheral` 与 **`Keep User Code when re-generating`**。
   * 点击 `File` -> `Save Project`，然后点击右上角 **`GENERATE CODE`**。

---

### 2.2 主控 `STM32F767_Hub` 配置

1. **打开工程与核对芯片**：
   * 打开 `STM32F767_Hub/STM32F767_Hub.ioc`，核对芯片为 `STM32F767IGTx`（LQFP176）。
2. **配置系统核心与外部时钟（HSE + PLL 216 MHz）**：
   * `System Core` -> `SYS`：`Debug = Serial Wire`（`PA13`/`PA14`），`Timebase Source = SysTick`。
   * `System Core` -> `RCC`：`High Speed Clock (HSE)` 选择 **`Crystal/Ceramic Resonator`**。
   * `Clock Configuration` 标签页：
     * `Input frequency`：设为 **`25`** MHz。
     * `PLL Source Mux`：选 **`HSE`**；`/M = 25`、`*N = 432`、`/P = /2`、`/Q = 9`。
     * `System Clock Mux`：选 **`PLLCLK`**（`SYSCLK = 216 MHz`、`HCLK = 216 MHz`）。
     * `APB1 Prescaler`：选 **`/4`**（`PCLK1 = 54 MHz`）；`APB2 Prescaler`：选 **`/2`**（`PCLK2 = 108 MHz`）。
     * `USART1/6` 时钟源选 `PCLK2`，`USART2/3` 时钟源选 `PCLK1`。
     * 在 `System Core` -> `PWR` 确认 `Voltage Regulator Scale` 为 `Scale 1`（生成代码时 CubeMX 自动开启 Over-Drive 与 `FLASH_LATENCY_7`）。
3. **配置四路串口参数与 DMA**：
   * 在 `Connectivity` 中核对四路串口均设为 `Asynchronous`、`115200 Bits/s`、`8 Bits`、`None`、`1 Stop Bit`、`Receive and Transmit`、`Over Sampling = 16 Samples`、`One Bit Sampling = Disable`：
     * `USART1`（接 PC/CH340）：`PA9`（TX）、`PA10`（RX）
     * `USART2`（接节点 1）：`PD5`（TX）、`PD6`（RX）
     * `USART3`（接节点 3）：`PD8`（TX）、`PD9`（RX）
     * `USART6`（接节点 2）：`PC6`（TX）、`PC7`（RX）
   * 分别进入上述四个串口的 `DMA Settings` 添加 DMA 请求（所有 `RX` 为 `Circular` / `High` / `Byte` / Memory 自增；所有 `TX` 为 `Normal` / `Medium` / `Byte` / Memory 自增）：

| 串口 | 硬件引脚 | DMA 请求 | DMA 控制器与 Stream（防冲突分配） | 通道 | 模式 | 优先级 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `USART1` | `PA9/PA10` | `USART1_TX` | `DMA2_Stream7` | Channel 4 | `Normal` | `Medium` |
| `USART2` | `PD5/PD6` | `USART2_RX` | `DMA1_Stream5` | Channel 4 | `Circular` | `High` |
| `USART2` | `PD5/PD6` | `USART2_TX` | `DMA1_Stream6` | Channel 4 | `Normal` | `Medium` |
| `USART3` | `PD8/PD9` | `USART3_RX` | `DMA1_Stream1` | Channel 4 | `Circular` | `High` |
| `USART3` | `PD8/PD9` | `USART3_TX` | `DMA1_Stream3` | Channel 4 | `Normal` | `Medium` |
| `USART6` | `PC6/PC7` | `USART6_RX` | `DMA2_Stream1` | Channel 5 | `Circular` | `High` |
| `USART6` | `PC6/PC7` | `USART6_TX` | **`DMA2_Stream6`**（避开 Stream 7） | Channel 5 | `Normal` | `Medium` |

   *(注：`USART1` 仅用于向上位机输出日志与转发，如不收上位机指令可只加 `USART1_TX` DMA；若后续需要接收上位机指令再补加 `USART1_RX` -> `DMA2_Stream2` Channel 4。)*

4. **配置中断（`NVIC`）**：
   * 在 `System Core` -> `NVIC` 中勾选 `USART1/2/3/6 global interrupt` 以及上述 7 个对应 `DMA1/DMA2 Stream` 中断，Preemption Priority 统一设为 **`5`**，Sub Priority **`0`**。
5. **保存、生成与核对生成结果**：
   * 菜单 `Project Manager` -> `Code Generator` 确认勾选分外设 `.c/.h` 与 `Keep User Code when re-generating`。
   * 保存 `.ioc` 并点击 **`GENERATE CODE`**。
   * **必须核对以下 4 处**：
     1. `Core/Src/main.c` 中 `MX_DMA_Init()` 必须在 `MX_USART*_UART_Init()` **之前**调用。
     2. `Core/Src/usart.c` 中已生成 `DMA_HandleTypeDef hdma_usart*_rx/tx` 与 `__HAL_LINKDMA(...)`。
     3. `Core/Src/stm32*_it.c` 中已生成全部启用的 `DMA*_IRQHandler()` 与 `USART*_IRQHandler()`。
     4. `Core/Src/main.c` 中的 `USER CODE 2`、`USER CODE 3` 用户代码完好，且 `STM32F767_Hub` 保持未调用 `SCB_EnableDCache()`（避免 DMA 与 Cache 一致性问题）。

---

## 3. 代码改造：DAM + IDLE + 环形队列与协议 CRC-16 校验

### 3.1 现有问题与解决效果
* **问题 1（中断频率与发送阻塞）**：单字节中断每帧触发一两百次中断；`HAL_UART_Transmit(..., 30U)` 阻塞主循环长达数毫秒至数十毫秒。改为 **Circular DMA + IDLE** 接收与 **Normal DMA + TX RingBuffer** 发送后，接收每帧仅触发 1 次 IDLE 中断，发送完全异步非阻塞。
* **问题 2（无帧校验）**：长线干扰造成字节错乱时缺乏检错机制。升级后所有板间帧均带 **`*XXXX`（CRC-16/CCITT-FALSE）** 校验尾；`link_parse()` 先验校再原地截断 `*XXXX`，既拦截坏帧又保持业务层解析与 PC 转发输出格式无缝兼容。

### 3.2 改动文件总览（按操作顺序）

| 序号 | 操作 | 文件路径（相对仓库根目录） | 修改内容 |
| :--- | :--- | :--- | :--- |
| 1 | 替换 | 4 个工程的 `User/Comm/link_uart.h` | 更新 `link_uart` 为 DMA+双环形队列结构体，调整 `link_uart_send` 与 `link_parse` 签名 |
| 2 | 替换 | 4 个工程的 `User/Comm/link_uart.c` | 实现 `HAL_UARTEx_ReceiveToIdle_DMA`、RX/TX RingBuffer、`crc16_ccitt` 及帧校验 |
| 3 | 修改 | `STM32F767_Hub/User/App/app_hub.c` | `USART1` 改用非阻塞 `pc_link` DMA 发送；节点发包改传 `&node->link`；更新中断回调 |
| 4 | 修改 | 3 个 F103 的 `User/App/app_node_link.c` | 回传改用 `link_uart_send(&node_link, line)`；更新 DMA/IDLE 回调 |

---

### 3.3 完整代码清单（逐行注释）

#### 代码 1：4 个工程统一替换 `User/Comm/link_uart.h`

```c
// 文件名：link_uart.h，声明基于 DMA+IDLE+双环形队列与 CRC-16 的通信接口。
/**
 * @file    link_uart.h
 * @brief   基于 UART DMA + IDLE + 双环形队列与 CRC-16 校验的板间通信接口。
 */

// 若尚未定义头文件保护宏 LINK_UART_H，则编译下方内容。
#ifndef LINK_UART_H
// 定义头文件保护宏 LINK_UART_H，防止重复包含导致重定义错误。
#define LINK_UART_H

// 引入芯片 HAL 头文件与基础外设句柄定义。
#include "main.h"
// 引入标准布尔类型 bool、true 和 false。
#include <stdbool.h>
// 引入固定宽度整数类型 uint8_t、uint16_t 和 uint32_t。
#include <stdint.h>

// 定义单条协议正文最大缓冲长度（字节），含结尾 NUL、不含校验尾与换行符。
#define LINK_LINE_CAPACITY  224U
// 定义硬件循环接收 DMA 缓冲区长度（字节），需覆盖单次突发的峰值数据。
#define LINK_RX_DMA_SIZE    256U
// 定义软件接收环形队列容量（字节），必须为 2 的整数次幂以支持位掩码取模。
#define LINK_RX_RING_SIZE   512U
// 定义软件发送环形队列容量（字节），必须为 2 的整数次幂以支持位掩码取模。
#define LINK_TX_RING_SIZE   512U

// 描述单路 UART 的 DMA 与软件双环形队列收发上下文。
typedef struct
{
    UART_HandleTypeDef *uart;                   // 指向 CubeMX 生成的 HAL UART 外设句柄。
    uint8_t rx_dma_buf[LINK_RX_DMA_SIZE];       // 循环模式 DMA 直接写入的硬件接收缓存区。
    uint16_t rx_dma_pos;                        // 记录上次 RxEvent 已搬运到的 DMA 缓冲下标。
    uint8_t rx_ring[LINK_RX_RING_SIZE];         // 软件接收字节环形队列，解耦中断搬运与主循环拆包。
    volatile uint16_t rx_head;                  // 接收环形队列写指针，仅在中断回调中单调递增。
    volatile uint16_t rx_tail;                  // 接收环形队列读指针，仅在主循环取帧时单调递增。
    char line[LINK_LINE_CAPACITY];              // 主循环逐字节组装当前协议行的工作缓冲区。
    uint16_t used;                              // 当前行工作缓冲区中已经累积的字符数量。
    bool discard;                               // 丢弃当前异常超长行或错误行直至下一个换行符的标志。
    volatile uint32_t last_rx_ms;               // 最近一次串口收到有效数据块时的系统毫秒时间戳。
    volatile bool rx_restart_needed;            // 首次启动或异常中止后接收 DMA 挂接失败时的待恢复标志。
    uint32_t last_restart_ms;                   // 上一次尝试重新挂载接收 DMA 的毫秒时刻，用于低频节流。
    uint8_t tx_ring[LINK_TX_RING_SIZE];         // 软件发送字节环形队列，实现完全非阻塞异步发送。
    volatile uint16_t tx_head;                  // 发送环形队列写指针，由主循环写入整帧时推进。
    volatile uint16_t tx_tail;                  // 发送环形队列读指针，由 DMA 发送完成回调推进。
    volatile uint16_t tx_dma_len;               // 当前正在执行中的单次 DMA 发送块长度；0 表示通道空闲。
} link_uart;                                    // 串口链路上下文结构体类型别名。

// 保存单条 ASCII 协议帧解析后的结构化字段。
typedef struct
{
    char type[5];                               // 命令类型字符串，最多 4 字符（PING/PONG/GET/DATA）加 NUL。
    uint16_t node;                              // 协议帧中的目标或源节点编号。
    uint16_t seq;                               // 请求与应答配对使用的 16 位无符号序号。
    const char *payload;                        // 指向原行缓冲内正文起点的指针；控制帧无正文时为 NULL。
} link_frame;                                   // 文本协议帧解析结果结构体类型别名。

// 声明初始化并启动循环空闲中断 DMA 接收的函数；返回 true 表示启动成功。
bool link_uart_start(link_uart *link, UART_HandleTypeDef *uart);
// 声明仅初始化发送端上下文的函数（供 F767 的纯发送串口使用）。
void link_uart_init_tx_only(link_uart *link, UART_HandleTypeDef *uart);
// 声明 UART DMA/IDLE 接收事件处理函数，供 HAL_UARTEx_RxEventCallback 调用。
void link_uart_on_rx_event(link_uart *link, uint16_t size);
// 声明 UART DMA 发送完成处理函数，供 HAL_UART_TxCpltCallback 调用。
void link_uart_on_tx_cplt(link_uart *link);
// 声明 UART 错误处理函数，供 HAL_UART_ErrorCallback 调用。
void link_uart_on_error(link_uart *link);
// 声明从接收环形队列取走一条完整行并驱动收发状态恢复的函数。
bool link_uart_take(link_uart *link, char line[LINK_LINE_CAPACITY], uint32_t *received_ms);
// 声明仅推动发送环形队列 DMA 传输的函数（供纯发送口在主循环调用）。
void link_uart_poll_tx(link_uart *link);
// 声明附加 *XXXX CRC-16 校验尾与换行符并异步写入发送队列的函数。
bool link_uart_send(link_uart *link, const char *line);
// 声明仅附加换行符（不加 CRC 尾）并通过发送队列异步发出的函数（供 PC 串口使用）。
bool link_uart_send_plain(link_uart *link, const char *line);
// 声明验证 *XXXX CRC-16 校验尾并原地截取解析帧头与正文指针的函数。
bool link_parse(char *line, link_frame *frame);

// 结束头文件保护区。
#endif  /* LINK_UART_H */
```

---

#### 代码 2：4 个工程统一替换 `User/Comm/link_uart.c`

```c
// 文件名：link_uart.c，实现基于 DMA+IDLE+双环形队列与 CRC-16 校验的板间通信。
/**
 * @file    link_uart.c
 * @brief   基于 UART DMA + IDLE + 双环形队列与 CRC-16 校验的板间通信实现。
 */

// 引入本模块接口与结构定义。
#include "link_uart.h"
// 引入标准格式化函数 snprintf。
#include <stdio.h>
// 引入内存与字符串函数 memcpy、strlen、strchr、strrchr。
#include <string.h>

// 定义接收 DMA 挂接失败后主循环低频重挂的时间间隔（毫秒）。
#define LINK_RX_RETRY_MS    100U
// 定义软件接收环形队列的位掩码，用于将递增索引映射到数组下标。
#define LINK_RX_RING_MASK   (LINK_RX_RING_SIZE - 1U)
// 定义软件发送环形队列的位掩码，用于将递增索引映射到数组下标。
#define LINK_TX_RING_MASK   (LINK_TX_RING_SIZE - 1U)

// 计算输入字节序列的 CRC-16/CCITT-FALSE 校验码（初值 0xFFFF，多项式 0x1021）。
static uint16_t crc16_ccitt(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFU;  // 初始化 16 位 CRC 寄存器为全 1。
    for (size_t i = 0U; i < length; ++i)  // 逐字节处理整段协议正文。
    {
        crc ^= (uint16_t)((uint16_t)data[i] << 8U);  // 将当前字节移入 CRC 高 8 位并异或。
        for (uint8_t bit = 0U; bit < 8U; ++bit)  // 对当前字节的 8 个比特逐位执行模 2 除法。
        {
            if ((crc & 0x8000U) != 0U)  // 判断 CRC 最高有效位是否为 1。
            {
                crc = (uint16_t)((crc << 1U) ^ 0x1021U);  // 最高位为 1 时左移并异或多项式 0x1021。
            }
            else  // 最高位为 0 的情况。
            {
                crc = (uint16_t)(crc << 1U);  // 仅左移 1 位，无需异或。
            }
        }
    }
    return crc;  // 返回最终计算得到的 16 位校验码。
}

// 将单个十六进制 ASCII 字符解析为 0~15 的数值。
static bool hex_nibble(char ch, uint8_t *out)
{
    if (ch >= '0' && ch <= '9')  // 判断是否为十进制数字字符。
    {
        *out = (uint8_t)(ch - '0');  // 转换为 0~9 数值。
        return true;  // 转换成功。
    }
    if (ch >= 'A' && ch <= 'F')  // 判断是否为大写十六进制字母。
    {
        *out = (uint8_t)(ch - 'A' + 10);  // 转换为 10~15 数值。
        return true;  // 转换成功。
    }
    if (ch >= 'a' && ch <= 'f')  // 判断是否为小写十六进制字母（增强容错）。
    {
        *out = (uint8_t)(ch - 'a' + 10);  // 转换为 10~15 数值。
        return true;  // 转换成功。
    }
    return false;  // 非合法十六进制字符，返回失败。
}

// 从字符串游标起点解析一个十进制 uint16_t 整数并推进游标。
static bool read_u16(const char **cursor, uint16_t *out)
{
    const char *field = *cursor;  // 读取待解析字段的起始指针。
    uint32_t value = 0U;  // 使用 32 位无符号变量累加，避免中途乘法溢出。

    if (*field < '0' || *field > '9')  // 要求首字符必须为阿拉伯数字。
    {
        return false;  // 拒绝空字段、负号或其它非数字前缀。
    }

    do  // 逐位解析十进制数字直到遇到非数字分隔符。
    {
        value = value * 10U + (uint32_t)(*field++ - '0');  // 将当前数字并入累加结果并前移指针。
        if (value > UINT16_MAX)  // 检查是否超出 16 位无符号上限 65535。
        {
            return false;  // 数值超界返回失败。
        }
    } while (*field >= '0' && *field <= '9');  // 继续消费连续的数字字符。

    *cursor = field;  // 将游标更新为数字末尾后的第一个非数字字符。
    *out = (uint16_t)value;  // 输出确认未溢出的 16 位结果。
    return true;  // 解析成功。
}

// 重新挂载 UART 循环空闲中断 DMA 接收，并维护待恢复状态。
static bool restart_rx_dma(link_uart *link)
{
    link->rx_dma_pos = 0U;  // 清零软件跟踪游标，与刚重启的 DMA 写入起始下标对齐。
    if (HAL_UARTEx_ReceiveToIdle_DMA(link->uart, link->rx_dma_buf, LINK_RX_DMA_SIZE) != HAL_OK)  // 启动循环 DMA + IDLE 事件接收。
    {
        link->rx_restart_needed = true;  // 挂载失败时请求主循环后续低频恢复。
        link->last_restart_ms = HAL_GetTick();  // 记录本次尝试的毫秒时间用于节流。
        return false;  // 返回挂接失败。
    }
    link->rx_restart_needed = false;  // 挂载成功，清除待恢复标志。
    return true;  // 返回挂接成功。
}

// 将 DMA 搬运出的字节序列安全写入软件接收环形队列（队列满时丢弃新字节以保护旧帧完整）。
static void rx_ring_push(link_uart *link, const uint8_t *data, uint16_t length)
{
    for (uint16_t i = 0U; i < length; ++i)  // 遍历本次传入的每个字节。
    {
        uint16_t used = (uint16_t)(link->rx_head - link->rx_tail);  // 利用无符号减法计算当前接收环已占用字节数。
        if (used >= LINK_RX_RING_SIZE)  // 判断接收环是否已满。
        {
            break;  // 环满则停止写入，保留先到达的数据。
        }
        link->rx_ring[link->rx_head & LINK_RX_RING_MASK] = data[i];  // 写入环形数组对应槽位。
        ++link->rx_head;  // 推进写索引（仅由本回调维护）。
    }
}

// 检查发送队列并在 DMA 空闲时启动下一段连续内存的 Normal DMA 发送。
static void kick_tx_dma(link_uart *link)
{
    uint32_t primask = __get_PRIMASK();  // 保存调用前的全局中断开关状态（支持主循环与中断共用）。
    __disable_irq();  // 关中断保护 tx_dma_len 与 tx_tail 检查启动的原子性。

    if (link->tx_dma_len == 0U && link->tx_head != link->tx_tail)  // 确认上次 DMA 已完成且队列中尚有待发字节。
    {
        uint16_t tail_idx = (uint16_t)(link->tx_tail & LINK_TX_RING_MASK);  // 计算发送起点在物理数组中的下标。
        uint16_t pending = (uint16_t)(link->tx_head - link->tx_tail);  // 计算发送环中总待发字节数。
        uint16_t contig = (uint16_t)(LINK_TX_RING_SIZE - tail_idx);  // 计算从起点到物理数组尾部的连续长度。
        uint16_t chunk = (pending < contig) ? pending : contig;  // 取较小值作为本次单段 DMA 发送字节数。

        link->tx_dma_len = chunk;  // 先记录在途长度以锁定发送通道。
        if (HAL_UART_Transmit_DMA(link->uart, &link->tx_ring[tail_idx], chunk) != HAL_OK)  // 启动非阻塞 DMA 发送。
        {
            link->tx_dma_len = 0U;  // 若硬件暂时忙于底层操作则解锁，等待下次入队或轮询重试。
        }
    }

    if (primask == 0U)  // 仅当进入临界区前处于开中断状态时才恢复开中断。
    {
        __enable_irq();  // 退出临界区。
    }
}

// 将一段完整组装好的协议字节流原子写入发送环形队列并触发 DMA 发送。
static bool enqueue_tx_bytes(link_uart *link, const char *bytes, size_t length)
{
    uint32_t primask = __get_PRIMASK();  // 保存中断屏蔽状态，确保多字节入队与并发安全。
    __disable_irq();  // 进入临界区计算剩余空间并整体入队。

    uint16_t free_space = (uint16_t)(LINK_TX_RING_SIZE - (uint16_t)(link->tx_head - link->tx_tail));  // 计算发送环剩余可用空间。
    bool queued = (length <= free_space);  // 只有整帧空间足够时才允许入队，杜绝半帧截断。
    if (queued)  // 空间充足分支。
    {
        for (size_t i = 0U; i < length; ++i)  // 逐字节拷贝整条物理帧到发送环。
        {
            link->tx_ring[link->tx_head & LINK_TX_RING_MASK] = (uint8_t)bytes[i];  // 写入对应槽位。
            ++link->tx_head;  // 推进写索引。
        }
    }

    if (primask == 0U)  // 恢复原有中断使能状态。
    {
        __enable_irq();  // 退出临界区。
    }

    if (queued)  // 若成功入队。
    {
        kick_tx_dma(link);  // 尝试立即触发 DMA 传输。
    }
    return queued;  // 返回整帧是否成功入队。
}

// 初始化收发上下文并启动循环空闲中断 DMA 接收。
bool link_uart_start(link_uart *link, UART_HandleTypeDef *uart)
{
    *link = (link_uart){ .uart = uart };  // 将上下文全部清零并绑定 HAL UART 句柄。
    __HAL_UART_CLEAR_OREFLAG(uart);  // 启动接收前清除硬件可能残留的溢出错误标志。
    return restart_rx_dma(link);  // 启动 DMA + IDLE 接收并返回是否成功。
}

// 仅初始化发送队列上下文（不挂载接收 DMA，供单纯向外发数据的调试口使用）。
void link_uart_init_tx_only(link_uart *link, UART_HandleTypeDef *uart)
{
    *link = (link_uart){ .uart = uart };  // 清零状态字段并绑定串口句柄。
}

// 在 HAL_UARTEx_RxEventCallback 中调用，将 DMA 缓冲新增片段搬运入接收环形队列。
void link_uart_on_rx_event(link_uart *link, uint16_t size)
{
    if (size > LINK_RX_DMA_SIZE || size == link->rx_dma_pos)  // 排除非法越界偏移以及重复通知相同位置的情况。
    {
        return;  // 无需搬运，直接返回。
    }

    if (size > link->rx_dma_pos)  // DMA 写入未跨过物理数组末尾的连续增长情况。
    {
        // 计算本次新增字节数。
        uint16_t delta = (uint16_t)(size - link->rx_dma_pos);
        rx_ring_push(link, &link->rx_dma_buf[link->rx_dma_pos], delta);  // 将新增连续片段压入软件接收环。
    }
    else  // DMA 写入跨过数组尾部并回卷到数组开头的情况。
    {
        // 计算缓冲尾部的剩余字节数。
        uint16_t tail_part = (uint16_t)(LINK_RX_DMA_SIZE - link->rx_dma_pos);
        rx_ring_push(link, &link->rx_dma_buf[link->rx_dma_pos], tail_part);  // 先搬运数组尾部的剩余前半段。
        if (size > 0U)  // 若回卷后数组头部也有新字节写入。
        {
            rx_ring_push(link, &link->rx_dma_buf[0], size);  // 再搬运数组头部的后半段。
        }
    }

    link->rx_dma_pos = size;  // 同步软件已消费的 DMA 游标位置。
    link->last_rx_ms = HAL_GetTick();  // 记录本次接收片段到达时的系统毫秒时间。
}

// 在 HAL_UART_TxCpltCallback 中调用，释放刚发完的发送环数据并链式触发后续发送。
void link_uart_on_tx_cplt(link_uart *link)
{
    link->tx_tail += link->tx_dma_len;  // 前移发送读指针，释放已完成 DMA 传输的字节块。
    link->tx_dma_len = 0U;  // 将通道标记为空闲。
    kick_tx_dma(link);  // 若发送环仍有未发完的后半段或新帧，立即继续发送。
}

// 在 HAL_UART_ErrorCallback 中调用，隔离损坏字节并在接收已中止时重启 DMA。
void link_uart_on_error(link_uart *link)
{
    __HAL_UART_CLEAR_OREFLAG(link->uart);  // 清除硬件溢出错误标志防止反复进入错误中断。
    const uint8_t bad_marker = 0xFFU;  // 构造一个非可打印 ASCII 字符作为损坏帧隔离标记。
    rx_ring_push(link, &bad_marker, 1U);  // 写入软件接收环，使主循环自动丢弃当前残缺行直到下一个换行符。

    if ((HAL_UART_GetState(link->uart) & HAL_UART_STATE_BUSY_RX) != HAL_UART_STATE_BUSY_RX)  // 仅当 HAL 已中止接收时重启。
    {
        (void)restart_rx_dma(link);  // 重新挂载 DMA + IDLE 接收；失败时置位 rx_restart_needed 由主循环兜底。
    }
}

// 主循环调用：仅推动纯发送通道的 DMA 队列，不触及接收逻辑。
void link_uart_poll_tx(link_uart *link)
{
    kick_tx_dma(link);  // 检查并启动尚未完成的发送队列传输。
}

// 主循环调用：先尝试低频恢复与推动发送环，再从接收环拆出一条完整行。
bool link_uart_take(link_uart *link, char line[LINK_LINE_CAPACITY], uint32_t *received_ms)
{
    if (link->rx_restart_needed && HAL_GetTick() - link->last_restart_ms >= LINK_RX_RETRY_MS)  // 检查是否到达接收 DMA 低频恢复周期。
    {
        (void)restart_rx_dma(link);  // 尝试重新挂载 DMA + IDLE 接收。
    }
    kick_tx_dma(link);  // 若发送队列因之前硬件忙而积压，借主循环机会再次触发发送。

    while (link->rx_tail != link->rx_head)  // 逐字节消费软件接收环内已到达的数据。
    {
        uint8_t byte = link->rx_ring[link->rx_tail & LINK_RX_RING_MASK];  // 取出队首字节。
        ++link->rx_tail;  // 推进接收读指针（仅由主循环维护）。

        if (byte == '\n')  // 遇到换行符，判定当前行结束。
        {
            bool valid_line = (!link->discard && link->used != 0U);  // 仅在未丢弃且非空行时向调用方交付。
            if (valid_line)  // 命中有完整内容的正常行。
            {
                link->line[link->used] = '\0';  // 添加字符串结尾 NUL。
                memcpy(line, link->line, (size_t)link->used + 1U);  // 将整行拷贝到调用方提供的缓冲区。
                if (received_ms != NULL)  // 若调用方要求返回到达时刻。
                {
                    *received_ms = link->last_rx_ms;  // 写入最近接收事件时间戳。
                }
            }
            link->used = 0U;  // 清零行工作缓冲计数，准备组装下一帧。
            link->discard = false;  // 清除坏行丢弃标志，重新同步下一行边界。
            if (valid_line)  // 每次调用只返回一帧，剩余字节留待主循环下次调用。
            {
                return true;  // 返回已成功提取一行。
            }
        }
        else if (byte != '\r' && !link->discard)  // 忽略回车符，且当前帧尚未处于丢弃状态。
        {
            if (byte < 32U || byte > 126U || link->used >= LINK_LINE_CAPACITY - 1U)  // 检查可打印 ASCII（含剔除 0xFF 坏标记）与缓冲上限。
            {
                link->discard = true;  // 置位丢弃标志，一直抛弃到下一个换行符。
            }
            else  // 字符合法且行工作缓冲尚有空间。
            {
                link->line[link->used++] = (char)byte;  // 存入行缓冲并递增长度。
            }
        }
    }

    return false;  // 软件接收环已消费完毕且未形成完整行。
}

// 为协议正文追加 *XXXX CRC-16 校验尾与换行符，并通过 DMA 异步发送。
bool link_uart_send(link_uart *link, const char *line)
{
    char wire[LINK_LINE_CAPACITY + 7U];  // 预留正文 + '*' + 4位HEX + '\n' + '\0' 共 7 字节。
    size_t body_len = strlen(line);  // 获取不含校验尾的正文长度。
    if (body_len == 0U || body_len >= LINK_LINE_CAPACITY)  // 拒绝空串或超出帧容量的正文。
    {
        return false;  // 参数越界返回失败。
    }

    uint16_t crc = crc16_ccitt((const uint8_t *)line, body_len);  // 对正文计算 16 位 CRC 校验码。
    int length = snprintf(wire, sizeof(wire), "%s*%04X\n", line, (unsigned)crc);  // 拼装带大写 4 位十六进制 CRC 与换行的物理帧。
    if (length <= 0 || (size_t)length >= sizeof(wire))  // 校验格式化成功且未截断。
    {
        return false;  // 格式化失败返回 false。
    }

    return enqueue_tx_bytes(link, wire, (size_t)length);  // 整帧写入发送环形队列并触发 DMA。
}

// 不追加 CRC 校验尾，直接附加换行符并通过 DMA 异步发送（用于向 PC 串口调试助手转发）。
bool link_uart_send_plain(link_uart *link, const char *line)
{
    char wire[LINK_LINE_CAPACITY + 2U];  // 预留正文 + '\n' + '\0' 的缓冲区。
    int length = snprintf(wire, sizeof(wire), "%s\n", line);  // 附加换行符生成纯文本输出帧。
    if (length <= 0 || (size_t)length >= sizeof(wire))  // 检查格式化是否成功与截断。
    {
        return false;  // 失败返回 false。
    }

    return enqueue_tx_bytes(link, wire, (size_t)length);  // 异步入队并触发 DMA 发送。
}

// 校验接收帧末尾的 *XXXX CRC-16，校验通过后剥离校验尾并解析帧头字段。
bool link_parse(char *line, link_frame *frame)
{
    char *star = strrchr(line, '*');  // 从末尾反查 '*' 作为校验尾起点的分隔符。
    if (star == NULL || star == line || strlen(star + 1) != 4U)  // 必须存在 '*' 且其后紧跟恰好 4 个字符。
    {
        return false;  // 缺少校验尾或长度错误，直接拒绝。
    }

    uint16_t rx_crc = 0U;  // 存放帧内携带的期望 CRC-16 数值。
    for (uint8_t i = 0U; i < 4U; ++i)  // 解析 '*' 后的 4 位十六进制校验字符。
    {
        uint8_t nibble = 0U;  // 暂存当前字符代表的 4 比特数值。
        if (!hex_nibble(star[1U + i], &nibble))  // 检查并转换十六进制字符。
        {
            return false;  // 含非法十六进制字符，直接拒绝。
        }
        rx_crc = (uint16_t)((rx_crc << 4U) | nibble);  // 左移拼接为完整 16 位无符号 CRC 值。
    }

    uint16_t calc_crc = crc16_ccitt((const uint8_t *)line, (size_t)(star - line));  // 对 '*' 前的正文实际计算 CRC-16。
    if (rx_crc != calc_crc)  // 核对报文自带 CRC 与本地计算结果。
    {
        return false;  // CRC 校验不匹配，判定数据在传输中受损。
    }
    *star = '\0';  // 校验通过后在 '*' 处截断，使上层得到的正文与无校验版完全兼容。

    const char *comma = strchr(line, ',');  // 查找类型字段后的第 1 个逗号分隔符。
    if (comma == NULL || comma == line || (size_t)(comma - line) >= sizeof(frame->type))  // 验证命令类型非空且长度不超过 4 字节。
    {
        return false;  // 命令类型格式非法。
    }

    size_t type_length = (size_t)(comma - line);  // 计算命令类型字段字节长度。
    memcpy(frame->type, line, type_length);  // 拷贝命令类型名称。
    frame->type[type_length] = '\0';  // 补充结尾 NUL 以便 strcmp 匹配。

    const char *field = comma + 1;  // 移动游标至节点号字段起点。
    if (!read_u16(&field, &frame->node) || *field != ',')  // 解析节点号并核对随后的逗号。
    {
        return false;  // 节点号缺失、非法或缺少分隔逗号。
    }
    ++field;  // 跳过节点号末尾的逗号。

    if (!read_u16(&field, &frame->seq))  // 解析 16 位无符号请求/应答序号。
    {
        return false;  // 序号非法或溢出。
    }

    if (*field == '\0')  // 判断序号之后是否直接到达字符串结尾。
    {
        frame->payload = NULL;  // 置空正文指针（对应 PING / PONG / GET 帧）。
        return true;  // 帧头解析完成。
    }
    if (*field != ',' || field[1] == '\0')  // 若还有尾部内容，必须是逗号紧接非空正文。
    {
        return false;  // 尾部格式非法。
    }

    frame->payload = field + 1;  // 正文指针直接指向逗号后的负荷数据。
    return true;  // 帧头与正文全部解析成功。
}
```

---

#### 代码 3：修改 `STM32F767_Hub/User/App/app_hub.c`

按函数名定位修改以下 5 处：

1. **在 `nodes` 定义之后新增 `pc_link`**（`USART1` 上位机非阻塞 DMA 发送上下文）：

```c
// 定义连接上位机（PC 串口调试助手）的仅发送 DMA 上下文。
static link_uart pc_link;
```

2. **修改 `log_event()` 与 `service_node()` 中的两处发送调用**：
   * 在 `log_event()` 内，将 `(void)link_uart_send(&huart1, line);` 替换为：
```c
// 通过非阻塞 DMA 发送队列向 PC 串口输出诊断事件（不附加 CRC 尾）。
(void)link_uart_send_plain(&pc_link, line);
```
   * 在 `service_node()` 内，将转发 PC 的 `(void)link_uart_send(&huart1, line);` 替换为：
```c
// 将已通过 CRC 校验并剥离校验尾的合法应答，异步 DMA 转发给上位机。
(void)link_uart_send_plain(&pc_link, line);
```
   * 在 `service_node()` 内，将向节点发请求的 `link_uart_send(node->link.uart, line)` 替换为：
```c
// 自动追加 *XXXX CRC-16 校验尾并放入对应节点链路的异步 DMA 发送队列。
link_uart_send(&node->link, line)
```

3. **在 `app_hub_init()` 开头初始化 `pc_link`**：

```c
// 初始化上位机 USART1 的非阻塞 DMA 发送队列上下文。
link_uart_init_tx_only(&pc_link, &huart1);
```

4. **在 `app_hub_run()` 开头推动 `pc_link` 发送队列**（防止极少数因硬件暂忙未发出的帧滞留）：

```c
// 推动上位机纯发送 DMA 队列，确保因总线短暂忙而排队的数据及时发出。
link_uart_poll_tx(&pc_link);
```

5. **替换 `app_hub.c` 末尾的 HAL 串口回调函数**（新增 `HAL_UART_TxCpltCallback` 与 `HAL_UARTEx_RxEventCallback`）：

```c
// HAL DMA/IDLE 接收事件统一回调，按外设句柄分派到对应节点上下文。
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *uart, uint16_t size)
{
    hub_node *node = find_node_by_uart(uart);  // 查找触发事件的节点链路。
    if (node != NULL)  // 确认属于已注册的节点串口之一。
    {
        link_uart_on_rx_event(&node->link, size);  // 将 DMA 新增字节搬运入接收环。
    }
}

// HAL DMA 发送完成统一回调，覆盖 USART1 上位机口与三路从节点串口。
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart)
{
    if (uart == &huart1)  // 判断是否为上位机调试串口发送完成。
    {
        link_uart_on_tx_cplt(&pc_link);  // 推进 PC 口发送环并续发下一段。
        return;  // 处理完成直接返回。
    }
    hub_node *node = find_node_by_uart(uart);  // 查找触发发送完成的节点链路。
    if (node != NULL)  // 确认属于已注册的节点串口之一。
    {
        link_uart_on_tx_cplt(&node->link);  // 推进对应节点发送环并续发下一段。
    }
}

// HAL 串口硬件错误统一回调。
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    hub_node *node = find_node_by_uart(uart);  // 查找发生硬件错误的节点链路。
    if (node != NULL)  // 确认属于已注册的节点串口之一。
    {
        link_uart_on_error(&node->link);  // 写入坏帧隔离标记并在必要时重启接收 DMA。
    }
}
```

---

#### 代码 4：修改三块 F103 的 `User/App/app_node_link.c`

在 `STM32F103C8T6`、`STM32F103ZET61`、`STM32F103ZET62` 各自的 `User/App/app_node_link.c` 中修改两处：

1. **在 `app_node_link_run()` 末尾替换发送调用**：

```c
// 自动计算并追加 *XXXX CRC-16 校验尾，通过 USART2 TX DMA 异步回复 Hub。
(void)link_uart_send(&node_link, line);
```

2. **替换文件末尾的中断回调实现**：

```c
// HAL DMA/IDLE 接收事件回调，处理 Hub 发往从节点的请求帧。
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *uart, uint16_t size)
{
    if (uart == &huart2)  // 仅处理本机连接 Hub 的板间串口 USART2。
    {
        link_uart_on_rx_event(&node_link, size);  // 将 DMA 新增字节搬运至软件接收环。
    }
}

// HAL DMA 发送完成回调，释放发送缓冲并续发剩余数据。
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart)
{
    if (uart == &huart2)  // 仅处理板间串口 USART2 的发送完成通知。
    {
        link_uart_on_tx_cplt(&node_link);  // 推进发送读指针并链式启动下段传输。
    }
}

// HAL 串口硬件错误回调，在出现帧错误或溢出时隔离坏帧并恢复接收。
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    if (uart == &huart2)  // 仅处理板间串口 USART2 的错误回调。
    {
        link_uart_on_error(&node_link);  // 写入坏帧隔离标记并在接收中止时重启 DMA。
    }
}
```

---

## 4. 编译、下载与第一阶段验收步骤

1. **逐个工程编译确认**：
   在四个工程根目录下依次运行（或在 CLion 中加载对应 CMake Preset）：
   ```powershell
   cmake --preset Debug
   cmake --build build/Debug
   ```
   确认 4 个工程均零错误、零警告生成各自的 `build/Debug/*.elf`。
2. **整机下载与同步验证**：
   由于协议增加了 `*XXXX` 校验尾，**必须先将 4 块板子全部更新烧录新固件后再联机测试**（旧固件发出的无校验帧会被新固件丢弃）。
3. **四项核心验收测试**：
   * **LPS22HB 稳定率验收**：上位机持续采集 10 分钟并轻晃节点 3 线束，`DATA,3,...` 第一槽不再出现 `NA`。
   * **DMA + IDLE 并发压测**：将 `app_hub.c` 中的 `HUB_POLL_PERIOD_MS` 临时调小至 `30U` 压测，观察 1 分钟内上位机无 `TIMEOUT` 或 `TX_ERR`。
   * **CRC-16 拦截验收**：用 USB-TTL 直接向 F767 的 `PD6`（或节点 `PA3`）注入 `PONG,1,1\n`（无 CRC）和 `PONG,1,1*0000\n`（错 CRC），确认被静默丢弃；再注入带正确 CRC 的帧，确认立即恢复正常握手。
   * **热恢复验收**：拔掉任一节点串口线再重新插回，观察 Hub 连续 5 次超时后退回 `PING` 探测并自动重新进入 `DATA` 模式。
