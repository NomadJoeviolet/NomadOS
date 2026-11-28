# NomadOS

`NomadFrame` 固件体系的实时操作系统抽象、分阶段启动编排与受管外设框架层。

本仓库基于 C++23 构建，向上层 `App` 提供内核无关的静态 RTOS 对象、信号槽机制与线程安全的异步外设组件，并内置经过嵌入式裁剪配置的第三方基础设施库（`FreeRTOS`、`ETL`、`units`、`Eigen`）。

## 目录结构

```text
NomadOS/
├── core/
│   ├── startup/                # 固件 main 入口、分阶段启动编排与 C++ 全局构造控制
│   ├── signal/                 # 轻量级信号连接与同步派发（os::Signal）
│   └── diagnostics/            # 统一故障停机入口（os::panic）
├── rtos/
│   ├── interface/              # 纯协议层 RTOS 资源 Concept（零原生内核头文件依赖）
│   ├── objects/                # 公共 RTOS 对象（StaticThread / DynamicThread / Mutex / Semaphore / MessageQueue / EventGroup / Timer / CriticalSection）
│   ├── services/               # 当前线程服务、高精度时钟与静态线程注册宏（Clock / delay / delay_until / CREATE_THREAD_STATIC）
│   ├── kernel/                 # 内部调度器生命周期接口
│   └── platform/               # 内核后端实现与链接后 ELF 校验（freertos，预留 rtthread）
├── peripheral/
│   ├── common/                 # 外设内部同步原语（ResourceOwner / SyncChannel / LockGuard）
│   └── connectivity/           # 受管通信外设（os::Uart / os::Usrt / os::Fdcan / os::Can / os::Spi / os::I2c）
├── device/                     # 通用设备抽象预留目录
├── third/                      # 内置第三方库（freertos / etl / units / eigen）
├── config.hpp                  # 编译期可覆盖宏默认定义（栈预算、外设运行时掩码等）
├── NomadOS.hpp                 # 应用层统一聚合头文件入口
└── CMakeLists.txt              # 模块构建与版本宏导出入口
```

## 核心机制

### 1. 确定性分阶段启动与线程统一放行
`core/startup/main.cpp` 提供全固件唯一的 `main()`，调用 `os::start(&bsp::initCore, &bsp::initPeripherals)` 严格按序推进初始化表（`.nomados_init.*`）：

1. `InitPreCore` → `bsp::initCore()` → 初始化内核并启动最高优先级 `bootstrap` 线程
2. `InitPostCore` → `InitPreDevice` → `bsp::initPeripherals()`（Cube 外设初始化） → `InitDevice` → `InitPostDevice` → `InitPreEnv`
3. **执行唯一一次 C++ 全局动态构造**
4. `InitEnv`（`CREATE_THREAD_STATIC` 在此阶段创建静态任务并由启动注册表暂挂） → `InitPostEnv` → `InitLate`（完成业务与外设连接）
5. **统一放行所有已创建的工作线程**，`bootstrap` 线程自动退出，彻底消除“某个高优先级线程在 `InitLate` 完成前抢跑”的竞态。

### 2. 不透明存储隔离的 RTOS 抽象
- **头文件强隔离**：所有公共 `os::rtos::*` 头通过对齐匹配的静态字节存储封装底层控制块，`App` 层完全不接触 `FreeRTOS.h` 或 `task.h`；每次固件链接后自动运行 `verify.cmake` 检查 `SVC` / `PendSV` / `SysTick` 等内核入口归属。
- **物理单位时间支持**：所有超时与延时接口直接支持 `units::time::milliseconds` 以及显式线程/中断上下文后缀（如 `sendFromThread` / `sendFromISR`）。

### 3. 默认自动接管、按需零开销实例化的外设框架
板级（如 CubeMX）生成对应外设句柄后，`NomadOS` 默认自动开放全部已生成端口（`NOMADOS_*_RUNTIME_MASK` 默认继承 `BSP_*_AVAILABLE_MASK`），无需在 `App/CMakeLists.txt` 手动配置；同时采用**调用 `init()` 时按需实例化与后台注册**机制，**即使板级生成了多个端口，业务层未调用 `init()` 的端口仍保持零静态 RAM 占用、零后台轮询、不触碰底层 HAL 回调**（可直接裸调 BSP 或 HAL）：
- `os::Uart<Id>`：读写锁分离，`SyncChannel` 串行化阻塞/IT/DMA 发送；后台共享 `UartTask` 配合 `FrameProcessor` 原生支持空闲单帧（`single_frame`）、流式块（`flow_frame`）与自定义协议帧解析（`typed_frame`），并在锁外派发 `onError` 支持回调内直接同步调用 `stop()` + `start()` 自愈。
- `os::Fdcan<Id>` / `os::Can<Id>`：支持通过 `NOMADOS_FDCAN_QUEUE_VERSION` / `NOMADOS_CAN_QUEUE_VERSION` 在编译期切换低延迟中断直通版或共享线程队列版。
- `os::Spi<Id>` / `os::I2c<Id>` / `os::Usrt<Id>`：内置互斥与完成信号量同步，`os::Spi` 支持传入 RAII `CsPolicy` 实现片选与总线的原子事务。

## 常用编译期配置宏（仅需定向收敛/覆盖时在 `App/CMakeLists.txt` 中设置）

| 宏名称 | 默认值 | 作用说明 |
| :--- | :--- | :--- |
| `NOMADOS_UART_RUNTIME_MASK` | `BSP_UART_AVAILABLE_MASK` | 允许受管的 `os::Uart<n>` 位掩码（`1u << n`，`n = 1..12`） |
| `NOMADOS_SPI_RUNTIME_MASK` | `BSP_SPI_AVAILABLE_MASK` | 允许受管的 `os::Spi<n>` 位掩码（`1u << n`，`n = 1..6`） |
| `NOMADOS_I2C_RUNTIME_MASK` | `BSP_I2C_AVAILABLE_MASK` | 允许受管的 `os::I2c<n>` 位掩码（`1u << n`，`n = 1..6`） |
| `NOMADOS_USRT_RUNTIME_MASK` | `BSP_USRT_AVAILABLE_MASK` | 允许受管的 `os::Usrt<n>` 位掩码（`1u << n`，`n = 1..12`） |
| `NOMADOS_CAN_RUNTIME_MASK` | `BSP_CAN_AVAILABLE_MASK` | 允许受管的经典 `os::Can<n>` 位掩码（`1u << n`，`n = 1..3`） |
| `NOMADOS_FDCAN_RUNTIME_MASK` | `BSP_FDCAN_AVAILABLE_MASK` | 允许受管的 `os::Fdcan<n>` 位掩码（`1u << n`，`n = 1..3`） |
| `NOMADOS_STARTUP_STACK_BYTES` | `2048` | 分阶段启动编排线程（`startup`）静态栈字节数 |
| `NOMADOS_UART_THREAD_STACK_BASE_BYTES` | `1024` | 共享 `UartTask` 静态栈字节数（H723 全模式实测峰值 476 B） |
| `NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES` | `1024` | 队列版共享 `FdcanTask` 静态栈字节数 |
| `NOMADOS_CAN_THREAD_STACK_BASE_BYTES` | `1024` | 队列版共享 `CanTask` 静态栈字节数 |
| `NOMADOS_STARTUP_MAX_THREADS` | `16` | 启动期间最多暂挂的工作线程数量 |

定向覆盖示例（在 `App/CMakeLists.txt` 中按需使用）：
- **仅保留指定端口受管**：`NOMADOS_UART_RUNTIME_MASK=(1u<<10)`
- **排除某端口（编译期禁止误调 `os::Uart<9>`）**：`"NOMADOS_UART_RUNTIME_MASK=(BSP_UART_AVAILABLE_MASK & ~(1u<<9))"`
- **彻底关闭某类受管外设**：`NOMADOS_UART_RUNTIME_MASK=0u`

## 最小业务层示例（`App/`）

```cpp
#include <NomadOS/NomadOS.hpp>

InitLate(appInit) {
    // 全局构造与外设硬件初始化均已完成，可在此初始化外设或消息队列
}

CREATE_THREAD_STATIC(controlWorker, 2048, nullptr, os::rtos::thread::Priority::aboveNormal) {
    const auto period = os::rtos::Clock::ticksFromMsCeil(2U);
    auto nextWake = os::rtos::Clock::nowTicks();
    for (;;) {
        // 500 Hz 确定性周期控制逻辑
        nextWake += period;
        (void)os::delay_until(nextWake);
    }
}
```

## 在 NomadFrame 中作为子模块挂载

本仓库在顶层工程中固定挂载于根目录 `NomadOS/` 下：

```powershell
git submodule add -b main https://github.com/NomadJoeviolet/NomadOS.git NomadOS
```
