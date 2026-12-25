#pragma once

// 启动线程在构造函数和全部启动阶段完成前，最多暂挂这些工作线程（含后台通信与服务线程）。
#ifndef NOMADOS_STARTUP_MAX_THREADS
#define NOMADOS_STARTUP_MAX_THREADS 32
#endif

// 启动编排线程（bootstrap）栈字节数；MSP 承担时钟初始化，此处覆盖外设初始化与全局构造并保留 O0 余量。
#ifndef NOMADOS_STARTUP_STACK_BYTES
#define NOMADOS_STARTUP_STACK_BYTES 2048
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

// FDCAN 逻辑端口位掩码：bit n 表示 FDCANn（n = 0..3）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_FDCAN_RUNTIME_MASK
#define NOMADOS_FDCAN_RUNTIME_MASK BSP_FDCAN_AVAILABLE_MASK
#endif

// 共享通信任务的栈基数（字节）与默认优先级，工程可统一覆盖。
#ifndef NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES
#define NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES 1024
#endif
#ifndef NOMADOS_FDCAN_THREAD_PRIORITY
#define NOMADOS_FDCAN_THREAD_PRIORITY ::os::rtos::thread::Priority::COMM
#endif

// 1：经典 CAN 使用 RX/TX 队列与共享线程；0：仅 TX 队列，接收与发送补投在中断内执行。
// 通过 CMake target_compile_definitions 统一选择，所有翻译单元须一致。
#ifndef NOMADOS_CAN_QUEUE_VERSION
#define NOMADOS_CAN_QUEUE_VERSION 0
#endif
#if NOMADOS_CAN_QUEUE_VERSION != 0 && NOMADOS_CAN_QUEUE_VERSION != 1
#error "NOMADOS_CAN_QUEUE_VERSION must be 0 or 1"
#endif

// 经典 CAN 逻辑端口位掩码：bit n 表示 CANn（n = 0..3）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_CAN_RUNTIME_MASK
#define NOMADOS_CAN_RUNTIME_MASK BSP_CAN_AVAILABLE_MASK
#endif

// 共享经典 CAN 通信任务的栈基数（字节）与默认优先级，工程可统一覆盖。
#ifndef NOMADOS_CAN_THREAD_STACK_BASE_BYTES
#define NOMADOS_CAN_THREAD_STACK_BASE_BYTES 1024
#endif
#ifndef NOMADOS_CAN_THREAD_PRIORITY
#define NOMADOS_CAN_THREAD_PRIORITY ::os::rtos::thread::Priority::COMM
#endif

// UART 逻辑端口位掩码：bit n 表示 UARTn（n = 0..12）；默认托管板级已生成的全部实例。
// 仅当调用 os::Uart<n>::init() 时才实例化端口对象并注册到共享接收线程。
#ifndef NOMADOS_UART_RUNTIME_MASK
#define NOMADOS_UART_RUNTIME_MASK BSP_UART_AVAILABLE_MASK
#endif

// 单个共享 UART 线程栈基数（字节；H723 实测峰值 476 B，保留 2 倍以上余量）与默认优先级，可在工程中覆盖。
#ifndef NOMADOS_UART_THREAD_STACK_BASE_BYTES
#define NOMADOS_UART_THREAD_STACK_BASE_BYTES 1024
#endif
#ifndef NOMADOS_UART_THREAD_PRIORITY
#define NOMADOS_UART_THREAD_PRIORITY ::os::rtos::thread::Priority::COMM
#endif

// I2C 主机逻辑端口位掩码：bit n 表示 I2Cn（n = 0..6）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_I2C_RUNTIME_MASK
#define NOMADOS_I2C_RUNTIME_MASK BSP_I2C_AVAILABLE_MASK
#endif

// SPI 主机逻辑端口位掩码：bit n 表示 SPIn（n = 0..6）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_SPI_RUNTIME_MASK
#define NOMADOS_SPI_RUNTIME_MASK BSP_SPI_AVAILABLE_MASK
#endif

// USRT 同步主机逻辑端口位掩码：bit n 表示 USRTn（n = 0..12）；默认托管板级已生成的全部实例。
#ifndef NOMADOS_USRT_RUNTIME_MASK
#define NOMADOS_USRT_RUNTIME_MASK BSP_USRT_AVAILABLE_MASK
#endif
