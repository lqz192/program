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
set(CMAKE_PROJECT_NAME STM32F103C8T6)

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
    User/Drivers/lps22hb.c
    User/Drivers/ms5837.c
    User/Drivers/ms5837_bus.c
    User/Drivers/ms5837_calc.c
    User/Drivers/ms5837_init.c
    User/App/app_lps22hb.c
    User/App/app_ms5837.c
    User/App/app_ms5837_recover.c
    User/App/app_node_cache.c
    User/App/app_node_cmd.c
    User/App/app_node_link.c
    User/Comm/link_crc.c
    User/Comm/link_proto.c
    User/Comm/link_rx_ring.c
    User/Comm/link_uart.c
    User/Comm/link_uart_rx.c
    User/Comm/link_uart_tx.c
    User/Comm/link_uart_tx_abort.c
    User/Comm/link_uart_tx_dma.c
    User/Comm/link_uart_tx_recover.c
    User/Bsp/debug_uart.c
    User/Bsp/i2c_bus.c
    User/Bsp/i2c_bus.h
    User/Bsp/i2c_bus_bitbang.c
    User/Bsp/i2c_bus_internal.h
    User/Bsp/node_uart_it.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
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
