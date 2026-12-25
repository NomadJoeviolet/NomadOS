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

`core/startup/main.cpp` 提供全固件唯一的 `main()`，通过链接段 `.nomados_init.*` 按 `(阶段号, 优先级)` 升序推进启动。每个 `Init*` 宏均支持 `InitXxx(name)`（默认优先级 `50`）、`InitXxx(prio)` 与 `InitXxx(name, prio)` 三种写法（优先级取值 `0..99`，数值越小越先执行；也可用 `NOMADOS_INIT_AT(fn, stage, [prio])` 插入自定义两位数阶段）：

| 阶段 / 注册宏 | 流程归属 | 阶段号 | 运行上下文 | 职责说明与开发约束 |
|---|---|:---:|---|---|
| 上电复位引导 | 系统自动 | — | 主栈 `MSP` | `Reset_Handler` 清零 `.bss`、搬运多域 `.data`（跳过早期构造），经 `main()` 进入 `os::start()` |
| `InitPreCore` | 开发者钩子 | `10` | 主栈 `MSP` | 读复位源、查 `NOINIT` 标志或安全引脚兜底；调度器未启动，仅 `CriticalSection` 可用 |
| `InitCore` | 系统 + 钩子 | `15` | `MSP` -> `PSP` | 执行 `bsp::initCore()`（MPU/HAL/时钟树）、`Kernel::initialize()`（DWT）与本阶段钩子（适合 Bootloader 满主频验签跳 App），最后 `Kernel::start()` 拉起 `15` 级 `startup` 线程 |
| `InitPostCore` | 开发者钩子 | `20` | `startup` 线程 | 时钟树与 RTOS 调度器已就绪，外设初始化前的内核级早期准备 |
| `InitPreDevice` | 开发者钩子 | `30` | `startup` 线程 | CubeMX 外设初始化前的板载可控电源使能或特殊引脚预处理 |
| `InitDevice` | 系统 + 钩子 | `35` | `startup` 线程 | 先执行 `bsp::initPeripherals()`（全部 `MX_*_Init` 与 `USER CODE 2`），再运行本阶段钩子初始化非 Cube 管理的板载硬件 |
| `InitPostDevice` | 开发者钩子 | `40` | `startup` 线程 | 底层硬件连通性探测或板级版本识别（此时 C++ 全局对象尚未构造） |
| `InitPreEnv` | 开发者钩子 | `50` | `startup` 线程 | C++ 全局对象构造前的原始配置区或静态内存池准备 |
| `InitEnv` | 系统 + 钩子 | `55` | `startup` 线程 | 先执行唯一一次 C++ 全局构造（`__libc_init_array`），再运行本阶段钩子与 `CREATE_THREAD_STATIC` 创建静态线程并暂挂 |
| `InitPostEnv` | 开发者钩子 | `60` | `startup` 线程 | 受管端口 `Port::init()`（`Spi`/`I2c` 可读写、`Uart` 可发送，异步接收仍关闭）、跨模块公共 IPC `.init()` 与早期日志通道就绪 |
| `InitService` | 常用 · 服务 | `70` | `startup` 线程 | 系统服务与板外器件：如 `10` 外部存储、`20` KV 参数与 OTA 状态读取、`50` 日志/OTA 服务、传感器配置与集中配 CAN 滤波（私有 IPC 就地 `.init()`） |
| `InitApp` | 常用 · 业务 | `80` | `startup` 线程 | 业务模块装配：就地 `.init()` 私有队列/锁/`Timer`，读取 KV 参数，完成全部 `onReceive.connect` / `onError.connect` 订阅 |
| `InitLate` | 常用 · 激活 | `90` | `startup` 线程 | 统一激活：开启 `Uart` / `Fdcan` / `Can` 异步收发与 `Timer::start()`，末尾（如优先级 `90`）启动硬件看门狗 `IWDG` |
| 起跑线统一放行 | 系统自动 | — | 业务并发线程 | `Kernel::releaseStartupThreads()` 一次性唤醒全部暂挂线程，引导线程自毁退出，业务任务正式并发运行 |

`Signal::connect` 与外设参数/滤波器重配（`writeConfig` / `Fdcan::setFilter`）均应在 `InitLate` 之前完成，异步收发 `Port::start()` 与软件定时器 `Timer::start()` 统一收口到 `InitLate`，防止硬件接收中断抢占 `Signal` 扩容或 `14` 级定时器守护线程在后续 `os::delay` / DMA 等待期间提前触发回调（单文件简单工程若无多模块共享总线，也可在 `InitLate` 内连写 `Port::init()` 与 `start()`）。

## 线程优先级

`os::rtos::thread::Priority` 提供八个基础档位和六个功能别名。下表从高到低排列，数值为当前 FreeRTOS 后端的映射值，枚举自身的整数值不代表内核优先级。

| 基础档位 | FreeRTOS 优先级 | 功能别名 | 典型职责 |
|---|---:|---|---|
| `realtime` | 9 | `REALTIME` | 时限最紧、执行时间受控的关键任务 |
| `aboveHigh` | 8 | `COMM` | 通信接收、拼帧和快速分发 |
| `high` | 7 | `CONTROL` | 周期控制、执行器控制 |
| `belowHigh` | 6 | — | 控制与规划之间的通用任务 |
| `aboveNormal` | 5 | `PLANNING` | 状态机、行为规划、任务规划 |
| `normal` | 4 | — | 普通业务任务，`Config` 默认档位 |
| `belowNormal` | 3 | `LOG` | 日志整理、诊断记录 |
| `low` | 2 | `BACKGROUND` | 后台维护、低紧迫性统计 |

功能别名可直接传入线程配置，例如 `.priority = os::rtos::thread::Priority::PLANNING`，与 `aboveNormal` 等价。功能优先级顺序为 `REALTIME > COMM > CONTROL > PLANNING > LOG > BACKGROUND`；内核定时器守护线程运行在高于业务线程的优先级 `14`，`REALTIME` 是调度档位名称，本身不保证任务满足截止时间。

`UartTask` 以及队列版本的 `FdcanTask`、`CanTask` 默认统一使用 `COMM`（可通过 `NOMADOS_{UART,FDCAN,CAN}_THREAD_PRIORITY` 覆盖）。这些线程同步执行的 Signal 订阅回调也在各自工作线程的优先级下运行，应尽快完成；耗时的控制计算、规划或日志操作应投递给对应业务线程。CAN / FDCAN 的中断直通路径不受线程优先级标签影响。

## 核心接口示例

### 1. 静态线程、消息队列与周期调度

所有公共 RTOS 对象采用对齐字节存储封装控制块，超时参数直接支持 `units::time::milliseconds`：

```cpp
#include "NomadOS/NomadOS.hpp"

namespace {
constinit os::rtos::MessageQueue<std::uint32_t, 8> sampleQueue{};

InitApp(initResources) {
    if (!sampleQueue.init()) os::panic("sampleQueue init failed");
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

`os::Uart<Id>` 支持空闲单帧（`single_frame`）、定长半满双缓冲流（`flow_frame`）与带超时判帧器的协议帧（`typed_frame`）。硬件 RX 错误（`ORE` / `FE` / `NE` / `PE` 等）默认由驱动在接收锁内自动恢复（`ReceiveConfig::auto_recover = true`）；读写锁相互独立，可在 `onReceive` / `onError` 回调内直接调用 `transmit` 发送，但回调内统一禁止同步重入本端口的 `init()` / `start()` / `stop()`：

```cpp
using Port = os::Uart<1>;
RAM_D2_BSS std::array<std::uint8_t, 64> rxDmaBuf{};
std::array<std::uint8_t, 64> frameBuf{};

const os::uart::ReceiveConfig rxCfg{
    .mode = os::uart::Mode::single_frame,
    .rx_buffer = rxDmaBuf,
    .frame_buffer = frameBuf,
    // .auto_recover 默认为 true，硬件错误停机后由 UartTask 自动重置并重新挂载接收
};

InitApp(bindUart) {
    Port::onReceive.connect([](std::span<const std::uint8_t> frame) {
        (void)Port::transmit<os::TransferMode::dma>(frame, units::time::milliseconds{10});
    });
    Port::onError.connect([](os::uart::Error err) {
        // 仅做告警计数或状态上报，无需也不可在此同步调用 stop()/start()
        (void)err;
    });
}

InitLate(startUart) {
    if (Port::init() == Port::Status::ok) {
        (void)Port::start<os::TransferMode::dma>(rxCfg);
    }
}
```

### 3. FDCAN / CAN 报文收发

默认采用中断直通低延迟模式（仅保留软件 TX 补投队列），也可通过 CMake 选项 `NOMADOS_FDCAN_QUEUE_VERSION=ON` 切换为共享 `FdcanTask` 线程队列模式，业务侧代码保持一致：

```cpp
using CanBus = os::Fdcan<1>;

InitApp(bindCan) {
    CanBus::onReceive.connect([](const os::fdcan::RxFrame& frame) {
        if (frame.header.id == 0x201U) {
            // 处理反馈数据 frame.data
        }
    });
}

InitLate(startCan) {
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
| `NOMADOS_UART_RUNTIME_MASK` | `BSP_UART_AVAILABLE_MASK` | 允许受管的 `os::Uart<n>` 位掩码（`1u << n`，`n = 0..12`） |
| `NOMADOS_SPI_RUNTIME_MASK` | `BSP_SPI_AVAILABLE_MASK` | 允许受管的 `os::Spi<n>` 位掩码（`1u << n`，`n = 0..6`） |
| `NOMADOS_I2C_RUNTIME_MASK` | `BSP_I2C_AVAILABLE_MASK` | 允许受管的 `os::I2c<n>` 位掩码（`1u << n`，`n = 0..6`） |
| `NOMADOS_USRT_RUNTIME_MASK` | `BSP_USRT_AVAILABLE_MASK` | 允许受管的 `os::Usrt<n>` 位掩码（`1u << n`，`n = 0..12`） |
| `NOMADOS_CAN_RUNTIME_MASK` | `BSP_CAN_AVAILABLE_MASK` | 允许受管的经典 `os::Can<n>` 位掩码（`1u << n`，`n = 0..3`） |
| `NOMADOS_FDCAN_RUNTIME_MASK` | `BSP_FDCAN_AVAILABLE_MASK` | 允许受管的 `os::Fdcan<n>` 位掩码（`1u << n`，`n = 0..3`） |
| `NOMADOS_STARTUP_STACK_BYTES` | `2048` | 分阶段启动线程（`startup`）静态栈字节数 |
| `NOMADOS_UART_THREAD_STACK_BASE_BYTES` | `1024` | 共享 `UartTask` 静态栈字节数（H723 全模式实测峰值 476 B） |
| `NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES` | `1024` | 队列版共享 `FdcanTask` 静态栈字节数 |
| `NOMADOS_CAN_THREAD_STACK_BASE_BYTES` | `1024` | 队列版共享 `CanTask` 静态栈字节数 |
| `NOMADOS_{UART,FDCAN,CAN}_THREAD_PRIORITY` | `Priority::COMM` | 对应共享通信工作线程优先级 |
| `NOMADOS_STARTUP_MAX_THREADS` | `32` | 启动期间最多暂挂的工作线程数量（含后台通信与系统服务线程） |

此外可通过 CMake 选项 `-DNOMADOS_RTOS_DYNAMIC_THREADS=ON`（默认 `OFF`，即 `0 B` 内核动态堆）启用 `DynamicThread` 与 FreeRTOS `heap_4`，并通过 `-DNOMADOS_RTOS_HEAP_BYTES=<字节数>`（默认 `24576`）指定内核堆容量。

端口掩码定向覆盖示例：
- 仅开放单口：`NOMADOS_UART_RUNTIME_MASK=(1u<<10)`
- 排除某个裸调专用口：`"NOMADOS_UART_RUNTIME_MASK=(BSP_UART_AVAILABLE_MASK & ~(1u<<9))"`
- 关闭整类受管服务：`NOMADOS_UART_RUNTIME_MASK=0u`

## 作为子模块引入

本仓库在 [NomadFrame](https://github.com/NomadJoeviolet/NomadFrame) 工程根目录固定挂载于 `NomadOS/`：

```bash
git submodule add -b main https://github.com/NomadJoeviolet/NomadOS.git NomadOS
```
