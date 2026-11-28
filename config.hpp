#pragma once

// 运行时大小的 StaticThread 对象各自预留的栈容量（字节）。
// 由构建目标统一覆盖；固定模板大小的 StaticThread<N> 不受此上限限制。
#ifndef NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES
#define NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES 1024
#endif

// 启动线程在构造函数和 InitLate 全部完成前，最多暂挂这些工作线程。
#ifndef NOMADOS_STARTUP_MAX_THREADS
#define NOMADOS_STARTUP_MAX_THREADS 16
#endif

// 字节数；按当前 O0/O2 构造及初始化调用链缩减，实际峰值仍须上板检查。
#ifndef NOMADOS_STARTUP_STACK_BYTES
#define NOMADOS_STARTUP_STACK_BYTES 4096
#endif

// 板级已生成外设的默认可用掩码回退值；未接入自动探测或宿主测试时缺省为 0u。
#ifndef BSP_FDCAN_AVAILABLE_MASK
#define BSP_FDCAN_AVAILABLE_MASK 0u
#endif
#ifndef BSP_CAN_AVAILABLE_MASK
#define BSP_CAN_AVAILABLE_MASK 0u
#endif
#ifndef BSP_UART_AVAILABLE_MASK
#define BSP_UART_AVAILABLE_MASK 0u
#endif
#ifndef BSP_USRT_AVAILABLE_MASK
#define BSP_USRT_AVAILABLE_MASK 0u
#endif
#ifndef BSP_SPI_AVAILABLE_MASK
#define BSP_SPI_AVAILABLE_MASK 0u
#endif
#ifndef BSP_I2C_AVAILABLE_MASK
#define BSP_I2C_AVAILABLE_MASK 0u
#endif

// 1：RX/TX 队列与共享线程；0：仅 TX 队列，接收和发送补投在中断内执行。
// 通过 CMake target_compile_definitions 统一选择，所有翻译单元须一致。
#ifndef NOMADOS_FDCAN_QUEUE_VERSION
#define NOMADOS_FDCAN_QUEUE_VERSION 0
#endif
#if NOMADOS_FDCAN_QUEUE_VERSION != 0 && NOMADOS_FDCAN_QUEUE_VERSION != 1
#error "NOMADOS_FDCAN_QUEUE_VERSION must be 0 or 1"
#endif

// FDCAN 逻辑端口位掩码：bit n 表示 FDCANn（n = 1..3）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_FDCAN_RUNTIME_MASK
#define NOMADOS_FDCAN_RUNTIME_MASK BSP_FDCAN_AVAILABLE_MASK
#endif

// 共享通信任务的栈基数（字节），工程可统一覆盖。
#ifndef NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES
#define NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES 1536
#endif

// 1：经典 CAN 使用 RX/TX 队列与共享线程；0：仅 TX 队列，接收与发送补投在中断内执行。
// 通过 CMake target_compile_definitions 统一选择，所有翻译单元须一致。
#ifndef NOMADOS_CAN_QUEUE_VERSION
#define NOMADOS_CAN_QUEUE_VERSION 0
#endif
#if NOMADOS_CAN_QUEUE_VERSION != 0 && NOMADOS_CAN_QUEUE_VERSION != 1
#error "NOMADOS_CAN_QUEUE_VERSION must be 0 or 1"
#endif

// 经典 CAN 逻辑端口位掩码：bit n 表示 CANn（n = 1..3）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_CAN_RUNTIME_MASK
#define NOMADOS_CAN_RUNTIME_MASK BSP_CAN_AVAILABLE_MASK
#endif

// 共享经典 CAN 通信任务的栈基数（字节），工程可统一覆盖。
#ifndef NOMADOS_CAN_THREAD_STACK_BASE_BYTES
#define NOMADOS_CAN_THREAD_STACK_BASE_BYTES 1536
#endif

// UART 逻辑端口位掩码：bit n 表示 UARTn（n = 1..12）；默认托管板级已生成的全部实例。
// 仅当调用 os::Uart<n>::init() 时才实例化端口对象并注册到共享接收线程。
#ifndef NOMADOS_UART_RUNTIME_MASK
#define NOMADOS_UART_RUNTIME_MASK BSP_UART_AVAILABLE_MASK
#endif

// 单个共享 UART 线程；解析器和订阅者决定最深调用链，容量须上板确认。
#ifndef NOMADOS_UART_THREAD_STACK_BASE_BYTES
#define NOMADOS_UART_THREAD_STACK_BASE_BYTES 2048
#endif

// I2C 主机逻辑端口位掩码：bit n 表示 I2Cn（n = 1..6）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_I2C_RUNTIME_MASK
#define NOMADOS_I2C_RUNTIME_MASK BSP_I2C_AVAILABLE_MASK
#endif

// SPI 主机逻辑端口位掩码：bit n 表示 SPIn（n = 1..6）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_SPI_RUNTIME_MASK
#define NOMADOS_SPI_RUNTIME_MASK BSP_SPI_AVAILABLE_MASK
#endif

// USRT 同步主机逻辑端口位掩码：bit n 表示 USRTn（n = 1..12）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_USRT_RUNTIME_MASK
#define NOMADOS_USRT_RUNTIME_MASK BSP_USRT_AVAILABLE_MASK
#endif
