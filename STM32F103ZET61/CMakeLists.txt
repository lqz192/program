cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME STM32F103ZET61)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        User/Drivers/mpu6050.c
        User/Drivers/mpu6050.h
        User/App/app_imu.c
        User/App/app_imu.h
        User/Drivers/adc_input.c  # 编译 ADC 驱动层的实现。
        User/Drivers/adc_input.h  # 将驱动头文件关联到 CLion 项目目标。
        User/App/app_adc.c        # 编译 ADC 应用层的实现。
        User/App/app_adc.h        # 将应用头文件关联到 CLion 项目目标。
        User/App/app_node_cache.c        # 编译双槽采样缓存与调试输出。
        User/App/app_node_cmd.c          # 编译从节点命令执行与回调分发。
        User/App/app_node_cmd.h
        User/App/app_node_link.c         # 编译本板节点协议。
        User/Comm/link_crc.c             # 编译 CRC-16/CCITT 校验层。
        User/Comm/link_proto.c           # 编译帧协议字段解析。
        User/Comm/link_rx_ring.c         # 编译接收环形队列与行装配。
        User/Comm/link_uart.c            # 编译本板串口收发入口。
        User/Comm/link_uart_rx.c         # 编译本板串口接收 DMA 控制。
        User/Comm/link_uart_tx.c         # 编译本板串口发送队列入队。
        User/Comm/link_uart_tx_abort.c   # 编译本板 TX DMA 硬件通道停止。
        User/Comm/link_uart_tx_dma.c     # 编译本板分段 TX DMA 发送。
        User/Comm/link_uart_tx_recover.c # 编译本板发送超时与故障恢复。
        User/Bsp/debug_uart.c            # 编译调试串口封装。
        User/Bsp/debug_uart.h
        User/Bsp/i2c_bus.c               # 编译 I2C 总线锁死恢复模块。
        User/Bsp/i2c_bus.h
        User/Bsp/i2c_bus_bitbang.c       # 编译 I2C 总线 GPIO 位操作解锁。
        User/Bsp/i2c_bus_internal.h
        User/Bsp/node_uart_it.c          # 编译节点板间串口中断路由。
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
        User/Drivers
        User/App
        User/Comm
        User/Bsp
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
