# NomadOS

`NomadFrame` 固件体系的实时操作系统抽象、分阶段启动编排与受管外设框架层

[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue)](https://en.cppreference.com/w/cpp/23)
[![RTOS](https://img.shields.io/badge/Kernel-FreeRTOS-brightgreen)](rtos/platform/freertos)

NomadOS 用 C++23 编写，向上层应用提供内核头文件隔离的静态 RTOS 资源对象、确定性分阶段启动流程、信号槽（`os::Signal`）与异步通信外设驱动（`os::Uart`、`os::Usrt`、`os::Fdcan`、`os::Can`、`os::Spi`、`os::I2c`），并内置裁剪配置好的嵌入式基础库（`FreeRTOS`、`ETL`、`units`、`Eigen`）。

## 目录结构

```text
NomadOS/
├── core/
│   ├── startup/                # 固件 main 入口、分阶段启动表与延后 C++ 全局构造
│   ├── signal/                 # 信号连接与同步派发（os::Signal）
│   └── diagnostics/            # 故障停机入口（os::panic）
├── rtos/
│   ├── interface/              # RTOS 资源 Concept 契约（零原生内核头依赖）
│   ├── objects/                # 公共资源对象（StaticThread / DynamicThread / Mutex / Semaphore / MessageQueue / EventGroup / Timer / CriticalSection）
│   ├── services/               # 时钟、延时与静态任务宏（Clock / delay / delay_until / CREATE_THREAD_STATIC）
│   ├── kernel/                 # 内部调度器生命周期控制
│   └── platform/               # 内核适配与链接后符号校验（freertos，预留 rtthread）
├── peripheral/
│   ├── common/                 # 外设排他归属与同步通道（ResourceOwner / SyncChannel / LockGuard）
│   └── connectivity/           # 受管通信外设（uart / usrt / fdcan / can / spi / i2c）
├── device/                     # 通用外围设备抽象目录
├── third/                      # 内置第三方库（freertos / etl / units / eigen）
├── config.hpp                  # 编译期可覆盖宏默认定义
├── NomadOS.hpp                 # 应用层统一聚合头文件
└── CMakeLists.txt              # 模块构建入口
```

## 分阶段启动时序

`core/startup/main.cpp` 提供全固件唯一的 `main()`，通过链接段 `.nomados_init.*` 按固定顺序推进启动：

1. `InitPreCore` -> `bsp::initCore()` -> 初始化内核并启动最高优先级（`55`）`startup` 线程；
2. `InitPostCore` -> `InitPreDevice` -> `bsp::initPeripherals()`（CubeMX `MX_*_Init`）-> `InitDevice` -> `InitPostDevice` -> `InitPreEnv`；
3. 执行唯一一次 C++ 全局构造（`__libc_init_array`）；
4. `InitEnv`（`CREATE_THREAD_STATIC` 在此创建任务并立即暂挂登记）-> `InitPostEnv` -> `InitLate`（完成队列、信号订阅与外设启动）；
5. 统一唤醒放行所有已登记的工作线程，`startup` 线程自销毁退出，避免高优先级任务在其他模块尚未完成 `InitLate` 时提前抢占运行。

## 核心接口示例

### 1. 静态线程、消息队列与周期调度

所有公共 RTOS 对象采用对齐字节存储封装控制块，超时参数直接支持 `units::time::milliseconds`：

```cpp
#include "NomadOS/NomadOS.hpp"

namespace {
os::rtos::MessageQueue<std::uint32_t, 8> sampleQueue{};

InitLate(initResources) {
    (void)sampleQueue.init();
}

CREATE_THREAD_STATIC(samplerTask, 1024, nullptr, os::rtos::thread::Priority::normal) {
    (void)argument;
    const auto period = os::rtos::Clock::ticksFromMsCeil(5U);
    auto nextWake = os::rtos::Clock::nowTicks();
    for (;;) {
        (void)sampleQueue.sendFromThread(os::rtos::Clock::nowMs(), 0U);
        nextWake += period;
        (void)os::delay_until(nextWake);
    }
}
} // namespace
```

### 2. UART 帧接收、发送与硬件错误自愈

`os::Uart<Id>` 支持空闲单帧（`single_frame`）、定长半满双缓冲流（`flow_frame`）与带超时判帧器的协议帧（`typed_frame`）。读写锁相互独立，可在 `onReceive` 内直接调用 `transmit` 回包，也可在 `onError` 内直接同步调用 `stop()` + `start()` 重启接收：

```cpp
using Port = os::Uart<1>;
BSP_RAM_D2_BSS std::array<std::uint8_t, 64> rxDmaBuf{};
std::array<std::uint8_t, 64> frameBuf{};

const os::uart::ReceiveConfig rxCfg{
    .mode = os::uart::Mode::single_frame,
    .rx_buffer = rxDmaBuf,
    .frame_buffer = frameBuf,
};

InitLate(initUart) {
    Port::onReceive.connect([](std::span<const std::uint8_t> frame) {
        (void)Port::transmit<os::TransferMode::dma>(frame, units::time::milliseconds{10});
    });
    Port::onError.connect([](os::uart::Error err) {
        if (err.kind == os::uart::ErrorKind::hardware) {
            (void)Port::stop();
            (void)Port::start<os::TransferMode::dma>(rxCfg);
        }
    });
    if (Port::init() == Port::Status::ok) {
        (void)Port::start<os::TransferMode::dma>(rxCfg);
    }
}
```

### 3. FDCAN / CAN 报文收发

默认采用中断直通低延迟模式（仅保留软件 TX 补投队列），也可通过 CMake 选项 `NOMADOS_FDCAN_QUEUE_VERSION=ON` 切换为共享 `FdcanTask` 线程队列模式，业务侧代码保持一致：

```cpp
using CanBus = os::Fdcan<1>;

InitLate(initCan) {
    CanBus::onReceive.connect([](const os::fdcan::RxFrame& frame) {
        if (frame.header.id == 0x201U) {
            // 处理反馈数据 frame.data
        }
    });
    if (CanBus::init() == CanBus::Status::ok) {
        (void)CanBus::start();
    }
}

void sendTorque(const std::array<std::uint8_t, 8>& payload) {
    const CanBus::TxHeader header{.id = 0x200U, .length = 8U};
    (void)CanBus::transmit(header, payload.data());
}
```

### 4. SPI 带片选原子事务

`os::Spi<Id>` 通过内部互斥量与完成信号量串行化总线访问，传入 `noexcept` 片选回调 `CsPolicy` 可保证片选拉低、数据交换与片选释放处于同一原子锁区间内：

```cpp
using ImuSpi = os::Spi<2>;

void readRegister(std::uint8_t reg, std::uint8_t& value) {
    const std::array<std::uint8_t, 2> tx{static_cast<std::uint8_t>(reg | 0x80U), 0x00U};
    std::array<std::uint8_t, 2> rx{};
    auto cs = [](bool active) noexcept {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, active ? GPIO_PIN_RESET : GPIO_PIN_SET);
    };
    if (ImuSpi::exchange(tx, rx, units::time::milliseconds{5}, cs) == ImuSpi::Status::ok) {
        value = rx[1];
    }
}
```

## 编译期配置宏

板级生成外设句柄后，`NomadOS` 默认自动开放对应受管端口，且仅在实际调用 `init()` 时实例化端口资源与注册后台任务。如需收敛端口或调整线程栈预算，可在 `App/CMakeLists.txt` 中通过 `target_compile_definitions` 覆盖：

| 宏名称 | 默认值 | 作用说明 |
| :--- | :--- | :--- |
| `NOMADOS_UART_RUNTIME_MASK` | `BSP_UART_AVAILABLE_MASK` | 允许受管的 `os::Uart<n>` 位掩码（`1u << n`，`n = 1..12`） |
| `NOMADOS_SPI_RUNTIME_MASK` | `BSP_SPI_AVAILABLE_MASK` | 允许受管的 `os::Spi<n>` 位掩码（`1u << n`，`n = 1..6`） |
| `NOMADOS_I2C_RUNTIME_MASK` | `BSP_I2C_AVAILABLE_MASK` | 允许受管的 `os::I2c<n>` 位掩码（`1u << n`，`n = 1..6`） |
| `NOMADOS_USRT_RUNTIME_MASK` | `BSP_USRT_AVAILABLE_MASK` | 允许受管的 `os::Usrt<n>` 位掩码（`1u << n`，`n = 1..12`） |
| `NOMADOS_CAN_RUNTIME_MASK` | `BSP_CAN_AVAILABLE_MASK` | 允许受管的经典 `os::Can<n>` 位掩码（`1u << n`，`n = 1..3`） |
| `NOMADOS_FDCAN_RUNTIME_MASK` | `BSP_FDCAN_AVAILABLE_MASK` | 允许受管的 `os::Fdcan<n>` 位掩码（`1u << n`，`n = 1..3`） |
| `NOMADOS_STARTUP_STACK_BYTES` | `2048` | 分阶段启动线程（`startup`）静态栈字节数 |
| `NOMADOS_UART_THREAD_STACK_BASE_BYTES` | `1024` | 共享 `UartTask` 静态栈字节数（H723 全模式实测峰值 476 B） |
| `NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES` | `1024` | 队列版共享 `FdcanTask` 静态栈字节数 |
| `NOMADOS_CAN_THREAD_STACK_BASE_BYTES` | `1024` | 队列版共享 `CanTask` 静态栈字节数 |
| `NOMADOS_STARTUP_MAX_THREADS` | `16` | 启动期间最多暂挂的工作线程数量 |

端口掩码定向覆盖示例：
- 仅开放单口：`NOMADOS_UART_RUNTIME_MASK=(1u<<10)`
- 排除某个裸调专用口：`"NOMADOS_UART_RUNTIME_MASK=(BSP_UART_AVAILABLE_MASK & ~(1u<<9))"`
- 关闭整类受管服务：`NOMADOS_UART_RUNTIME_MASK=0u`

## 作为子模块引入

本仓库在 [NomadFrame](https://github.com/NomadJoeviolet/NomadFrame) 工程根目录固定挂载于 `NomadOS/`：

```bash
git submodule add -b main https://github.com/NomadJoeviolet/NomadOS.git NomadOS
```
