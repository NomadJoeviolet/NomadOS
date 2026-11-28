# NomadOS 第三方库

## 来源与构建

| 库 | 官方版本 | 固定提交 |
| --- | --- | --- |
| [units](https://github.com/nholthaus/units/releases/tag/v3.6.1) | v3.6.1 | `aa4c44865912094d0a0633a7e27c4ea4cce2c2b6` |
| [ETL](https://github.com/ETLCPP/etl/releases/tag/20.49.0) | 20.49.0 | `7d604f2e4f7fa79ff49bf675c089656943f9171b` |
| [FreeRTOS-Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel/releases/tag/V11.3.3) | V11.3.3 | `89592801dd8b73329a7583719b7e3567b50910e5` |

units、ETL 两个目录保留库头文件、许可证和精简后的 `CMakeLists.txt`；ETL 另保留 `version.txt`。
已删除上游示例、测试、文档、CI、Git 配置、打包和开发工具。编译使用的头文件及许可证保持上游内容。
FreeRTOS 在 `rtos/freertos/` 中单独保留完整未修改的上游归档，详见 [来源记录](rtos/freertos.version.md) 与 [RTOS 维护说明](../../docs/nomados-rtos.md)。原工程的 Eigen 已从 Git 恢复并迁入 `eigen/`，版本、头文件及 `COPYING.*` 许可证保持不变；它与 ETL 是两个独立的库。

`NomadOS/CMakeLists.txt` 只递归收集 `core/device/peripheral` 中的 `.c/.cpp`，RTOS 后端和 CPU 文件显式选择。
本目录的 CMake 调用各库目录内的 `CMakeLists.txt`，提供 `units::units`、`etl::etl` 和 `eigen` 接口目标。
这些接口库构建入口只登记头文件路径、语言要求和编译选项，不再提供测试、文档或安装打包目标。FreeRTOS 由固件专用入口调用上游 CMake，避免主机测试编译 ARM port。正常配置和构建不联网。

```text
NomadOS/CMakeLists.txt
    ├─ core / device / peripheral → OS 源码
    ├─ rtos/port/freertos/CMakeLists.txt → freertos_config + 上游 freertos_kernel
    └─ third/CMakeLists.txt
         ├─ units/CMakeLists.txt → units::units
         ├─ etl/CMakeLists.txt   → etl::etl
         └─ eigen/CMakeLists.txt → eigen
```

所有本项目 C++ 目标使用 C++23，要求编译器支持且关闭 GNU 语言扩展；C 代码保持 C11。
固件继续关闭异常和 RTTI。单位库头文件沿用上游导出的目录，并标记为系统头，避免库内部的编译器扩展触发本项目的 `-Wpedantic -Werror`；工程自身的警告设置保持不变。

## units 使用与迁移

统一设置 `UNIT_LIB_DEFAULT_TYPE=float` 和 `UNIT_LIB_DISABLE_IOSTREAM`，由官方接口目标传递。
普通使用仍可包含完整头文件：

```cpp
#include <units.h>
using namespace units::literals;

units::angle::degrees<float> angle = 90_deg;
units::angle::radians<float> radians(angle);
float value = radians.value();
```

成员变量和函数接口明确填写 `<float>`，不要依赖 `degrees angle(1.0)` 的自动类型推导：该写法可能选择 `double`。
当前角度字面量及角度、时间、长度、力矩存储仍为 `float`。

| 旧类型 | 新类型 |
| --- | --- |
| `angle::degree_t` | `angle::degrees<float>` |
| `angle::radian_t` | `angle::radians<float>` |
| `length::millimeter_t` | `length::millimeters<float>` |
| `time::millisecond_t` | `time::milliseconds<float>` |
| `torque::newton_meter_t` | `torque::newton_meters<float>` |
| `angular_velocity::radians_per_second_t` | `angular_velocity::radians_per_second<float>` |
| `angular_velocity::revolutions_per_minute_t` | `angular_velocity::revolutions_per_minute<float>` |

表中类型均在 `units` 命名空间内。`.value()`、`.to<float>()` 和现有单位字面量保留；旧 `convert<radian>()` 改为构造 `radians<float>`。
未添加生产用旧版兼容层。完整迁移说明见[官方指南](https://github.com/nholthaus/units/blob/v3.6.1/docs/meta/migrate-v2-to-v3.md)。

保留的头文件不代表所有可选接口都能在无异常固件中使用。当前浮点单位转换可编译，部分整数精确转换和序列化 API 存在 `throw` 路径；本工程不启用这些依赖异常的接口。
旧版本手工注释的 Stefan–Boltzmann 常量不再需要补丁，新版原始定义可用。

新版会自动接入可见的 Eigen 头文件。现有 Eigen 版本保持不变，不额外编写适配层。
需要矩阵、向量和旋转计算的目标关联 `eigen`，由库目标提供系统头文件目录，不再维护旧路径。SheriffOS 参考模型仍使用参考工程自己的 Eigen。
单位转换的浮点求值顺序可能发生变化，例如 `12_deg` 转弧度与旧版相差一个最低有效位；不承诺所有换算逐位一致。

## ETL 使用与边界

统一设置 `ETL_CHECK_PUSH_POP`、`ETL_NO_PROFILE_HEADER`。配置由 CMake 提供，不另设 `etl_profile.h`。
保留 STL 互操作，不启用 ETL 异常或新增错误回调。

```cpp
#include <etl/vector.h>

etl::vector<int, 4> values;
if (!values.full()) values.push_back(1);
```

沿用官方默认断言策略。`ETL_CHECK_PUSH_POP` 不表示所有构建下都能返回可恢复错误，使用者仍须检查容量和有效范围。
容器不自动提供线程同步，也不替换 `os::MessageQueue`、`os::Mutex` 或现有通信缓存。

当前 FreeRTOS 固件目标单独定义 `ETL_TARGET_OS_FREERTOS`，让 `etl::mutex` 选择官方静态 FreeRTOS 实现；主机目标不继承它。
此互斥量在构造时创建原生对象，需要遵守现有的 OS 构造时序和任务上下文要求，不能在 ISR 中获取阻塞锁。
仅导入库不会创建 ETL 互斥量或分配任何额外队列。

## 测试与更新

项目测试通过库目标取得头文件路径和配置。旧 SheriffOS 参考模型保持独立可执行文件，使用它自己的旧库；不能把两版 units 混入同一个目标。

独立验证第三方接入：

```sh
cmake -S tests/third_party -B build/third-party-tests -G Ninja
cmake --build build/third-party-tests
ctest --test-dir build/third-party-tests --output-on-failure
```

更新 units/ETL 时选择明确的官方版本和提交，替换库头文件及许可证，更新版本号，并核对本地精简 CMake 的接口要求。
随后运行单位转换、电机编码、机械臂参考对比和固件构建。不要重新带入上游测试、示例和开发工具，不在配置时追踪上游分支。

此次导入所用的原始归档 SHA-256（精简后目录不等于完整归档）：

| 归档 | SHA-256 |
| --- | --- |
| units 固定提交 ZIP | `8ade9a59916156482932e107a88e44aeb5baf43a6dd61e03ccd1c2e599e9afbd` |
| ETL 固定提交 ZIP | `dfb6cb15857fb99decd7d56a0a6e204d03fc883944240d9dbc7fb731d41b98c1` |

