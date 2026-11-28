#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <units/time.h>

#include "BSP/interface/peripheral/i2c/backend_concept.hpp"
#include "BSP/interface/peripheral/i2c/i2c_traits.hpp"
#include "NomadOS/config.hpp"
#include "NomadOS/peripheral/common/resource_owner.hpp"
#include "NomadOS/peripheral/common/sync_channel.hpp"
#include "NomadOS/peripheral/connectivity/i2c/types.hpp"
#include "NomadOS/rtos/objects/critical_section/critical_section.hpp"

namespace os {

// 主机模式同步 I2C 门面，按物理控制器串行化传输并统一管理超时预算。
template<std::size_t LogicalId>
class I2c {
    using Backend = typename bsp::I2cPortTraits<LogicalId>::Backend;
    static_assert(bsp::i2c::I2cBlockingBackend<Backend>, "I2c requires an I2C blocking backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;
    static_assert((NOMADOS_I2C_RUNTIME_MASK & ~0x7Eu) == 0u,
                  "NOMADOS_I2C_RUNTIME_MASK selects logical I2C ports 1..6");
    static constexpr bool runtimeEnabled = LogicalId >= 1 && LogicalId <= 6 &&
        ((NOMADOS_I2C_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = i2c::Status;
    using Configuration = i2c::Config;
    using Address = i2c::Address;
    using AddressPolicy = i2c::AddressPolicy;
    using RegisterAddressSize = i2c::RegisterAddressSize;
    using TransferMode = i2c::TransferMode;
    static constexpr std::size_t max_transfer_size = Backend::max_transfer_size;
    I2c() = delete;

    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "I2c runtime is disabled for this logical port");
        if (!Owner::canClaim(bsp::Peripheral::I2c, LogicalId)) return Status::error;
        if (Owner::owns(bsp::Peripheral::I2c, LogicalId)) return Status::ok;
        if (!channel_.init(bsp::i2c::I2cInterruptBackend<Backend>)) return Status::error;
        if constexpr (bsp::i2c::I2cInterruptBackend<Backend>) {
            auto st = Backend::bindCompleteHandler(&onComplete);
            if (st != Status::ok) return st;
            st = Backend::bindErrorHandler(&onHardwareError);
            if (st != Status::ok) return st;
            if (Backend::bindAbortHandler(&onAbort) != Status::ok) return Status::error;
        }
        Owner::claim(bsp::Peripheral::I2c, LogicalId);
        return Status::ok;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept { return Backend::readConfig(config); }

    template<std::integral Rep>
    [[nodiscard]] static Status probe(Address address, units::time::milliseconds<Rep> timeout,
                                      std::uint32_t trials = 1) noexcept {
        static_assert(runtimeEnabled, "I2c runtime is disabled for this logical port");
        return channel_.runBlocking(
            Owner::owns(bsp::Peripheral::I2c, LogicalId) && trials != 0u,
            timeout, &Backend::busy,
            [&](std::uint32_t ms) noexcept { return Backend::probeBlocking(address, trials, ms); });
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status write(Address address, std::span<const std::uint8_t> tx,
                                      units::time::milliseconds<Rep> timeout,
                                      AddressPolicy policy = AddressPolicy::standard_only) noexcept {
        static_assert(runtimeEnabled, "I2c runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(tx.size());
        const bool ok = Owner::owns(bsp::Peripheral::I2c, LogicalId) && validBuffer(tx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) noexcept { return Backend::writeBlocking(address, tx.data(), n, ms, policy); });
        } else {
            checkAsync<Mode>();
            return runAsync(ok, timeout, address, {}, false,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::writeIT(address, tx.data(), n, policy);
                    else return Backend::writeDMA(address, tx.data(), n, policy);
                });
        }
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status read(Address address, std::span<std::uint8_t> rx,
                                     units::time::milliseconds<Rep> timeout,
                                     AddressPolicy policy = AddressPolicy::standard_only) noexcept {
        static_assert(runtimeEnabled, "I2c runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(rx.size());
        const bool ok = Owner::owns(bsp::Peripheral::I2c, LogicalId) && validBuffer(rx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) noexcept { return Backend::readBlocking(address, rx.data(), n, ms, policy); });
        } else {
            checkAsync<Mode>();
            return runAsync(ok, timeout, address, {}, false,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::readIT(address, rx.data(), n, policy);
                    else return Backend::readDMA(address, rx.data(), n, policy);
                });
        }
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status writeRegister(Address address, std::uint16_t reg, RegisterAddressSize reg_size,
                                              std::span<const std::uint8_t> tx,
                                              units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "I2c runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(tx.size());
        const bool ok = Owner::owns(bsp::Peripheral::I2c, LogicalId) && validBuffer(tx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) noexcept { return Backend::writeRegisterBlocking(address, reg, reg_size, tx.data(), n, ms); });
        } else {
            checkAsync<Mode>();
            return runAsync(ok, timeout, address, {}, false,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt)
                        return Backend::writeRegisterIT(address, reg, reg_size, tx.data(), n);
                    else return Backend::writeRegisterDMA(address, reg, reg_size, tx.data(), n);
                });
        }
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status readRegister(Address address, std::uint16_t reg, RegisterAddressSize reg_size,
                                             std::span<std::uint8_t> rx,
                                             units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "I2c runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(rx.size());
        const bool ok = Owner::owns(bsp::Peripheral::I2c, LogicalId) && validBuffer(rx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) noexcept { return Backend::readRegisterBlocking(address, reg, reg_size, rx.data(), n, ms); });
        } else {
            checkAsync<Mode>();
            return runAsync(ok, timeout, address, {}, false,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt)
                        return Backend::readRegisterIT(address, reg, reg_size, rx.data(), n);
                    else return Backend::readRegisterDMA(address, reg, reg_size, rx.data(), n);
                });
        }
    }

    template<TransferMode Mode = TransferMode::interrupt, std::integral Rep>
        requires (Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status writeRead(Address address, std::span<const std::uint8_t> tx,
                                          std::span<std::uint8_t> rx,
                                          units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "I2c runtime is disabled for this logical port");
        checkAsync<Mode>();
        const auto n = static_cast<std::uint16_t>(tx.size());
        return runAsync(
            Owner::owns(bsp::Peripheral::I2c, LogicalId) &&
                validBuffer(tx) && validBuffer(rx),
            timeout, address, rx, Mode == TransferMode::dma,
            [&]() noexcept {
                if constexpr (Mode == TransferMode::interrupt) return Backend::writeSequentialFirstIT(address, tx.data(), n);
                else return Backend::writeSequentialFirstDMA(address, tx.data(), n);
            });
    }

    [[nodiscard]] static bool busy() noexcept { return Backend::busy(); }
    [[nodiscard]] static i2c::ErrorFlags getError() noexcept { return channel_.getError(&Backend::getError); }

private:
    static constexpr std::uint32_t abort_grace_ms = 5u;

    inline static peripheral::common::SyncChannel<i2c::ErrorFlags> channel_{};
    inline static Address second_addr_{};
    inline static std::uint8_t* second_rx_{};
    inline static std::uint16_t second_size_{};
    inline static bool second_dma_{};

    static bool validBuffer(std::span<const std::uint8_t> b) noexcept {
        return b.data() != nullptr && !b.empty() && b.size() <= max_transfer_size;
    }

    template<TransferMode Mode>
    static consteval void checkAsync() noexcept {
        if constexpr (Mode == TransferMode::dma) {
            static_assert(bsp::i2c::I2cDmaBackend<Backend>,
                          "I2C DMA mode requires HAL DMA and USE_HAL_I2C_REGISTER_CALLBACKS=1");
        } else {
            static_assert(bsp::i2c::I2cInterruptBackend<Backend>,
                          "I2C interrupt mode requires USE_HAL_I2C_REGISTER_CALLBACKS=1");
        }
    }

    template<std::integral Rep, class StartFn>
    [[nodiscard]] static Status runAsync(bool ready_and_valid, units::time::milliseconds<Rep> timeout,
                                         Address address, std::span<std::uint8_t> next_rx,
                                         bool next_dma, StartFn&& start_fn) noexcept {
        return peripheral::common::withTimedLock(ready_and_valid, channel_.mutex, timeout,
            [&](std::uint32_t rem_ms) noexcept -> Status {
                if (Backend::busy()) return Status::busy;
                (void)channel_.done.acquireFromThread(rtos::Tick{0});
                channel_.clearError();
                second_addr_ = address;
                second_rx_ = next_rx.empty() ? nullptr : next_rx.data();
                second_size_ = static_cast<std::uint16_t>(next_rx.size());
                second_dma_ = next_dma;

                if (const auto st = start_fn(); st != Status::ok) {
                    second_rx_ = nullptr;
                    return st;
                }
                if (channel_.done.acquireFromThread(units::time::milliseconds<std::uint32_t>{rem_ms})) {
                    return channel_.readError() == i2c::ErrorFlags::none ? Status::ok : Status::error;
                }
                {
                    const rtos::CriticalSection guard;
                    second_rx_ = nullptr;
                }
                (void)channel_.done.acquireFromThread(rtos::Tick{0});
                if constexpr (bsp::i2c::I2cInterruptBackend<Backend>) {
                    if (Backend::abortIT(address) == Status::ok) {
                        (void)channel_.done.acquireFromThread(
                            units::time::milliseconds<std::uint32_t>{abort_grace_ms});
                    }
                }
                (void)channel_.done.acquireFromThread(rtos::Tick{0});
                return Status::timeout;
            });
    }

    static void onComplete() noexcept {
        std::uint8_t* rx{};
        {
            const rtos::CriticalSection guard;
            rx = std::exchange(second_rx_, nullptr);
        }
        if (rx == nullptr) {
            channel_.onComplete();
            return;
        }
        Status st = Status::error;
        if (second_dma_) {
            if constexpr (bsp::i2c::I2cDmaBackend<Backend>)
                st = Backend::readSequentialLastDMA(second_addr_, rx, second_size_);
        } else {
            if constexpr (bsp::i2c::I2cInterruptBackend<Backend>)
                st = Backend::readSequentialLastIT(second_addr_, rx, second_size_);
        }
        if (st == Status::ok) return;
        const auto hw_err = Backend::getError();
        channel_.onHardwareError(hw_err != i2c::ErrorFlags::none ? hw_err : i2c::ErrorFlags::other);
    }

    static void onHardwareError(i2c::ErrorFlags flags) noexcept {
        second_rx_ = nullptr;
        channel_.onHardwareError(flags);
    }

    static void onAbort() noexcept {
        second_rx_ = nullptr;
        channel_.onComplete();
    }
};

} // namespace os
