#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <units/time.h>

#include "BSP/interface/peripheral/spi/backend_concept.hpp"
#include "BSP/interface/peripheral/spi/spi_traits.hpp"
#include "NomadOS/config.hpp"
#include "NomadOS/peripheral/common/resource_owner.hpp"
#include "NomadOS/peripheral/common/sync_channel.hpp"
#include "NomadOS/peripheral/connectivity/spi/types.hpp"

namespace os {

// 每次传输持有控制器锁与可选片选，直至完成或中止。
template<std::size_t LogicalId>
class Spi {
    using Backend = typename bsp::SpiPortTraits<LogicalId>::Backend;
    static_assert(bsp::spi::SpiBlockingBackend<Backend>, "Spi requires an SPI blocking backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;
    static_assert((NOMADOS_SPI_RUNTIME_MASK & ~0x7Fu) == 0u,
                  "NOMADOS_SPI_RUNTIME_MASK selects logical SPI ports 0..6");
    static constexpr bool runtimeEnabled = LogicalId <= 6 &&
        ((NOMADOS_SPI_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = spi::Status;
    using Configuration = spi::Config;
    using TransferMode = spi::TransferMode;
    static constexpr std::size_t max_transfer_size = Backend::max_transfer_size;
    Spi() = delete;

    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        if (ready_) return Status::ok;
        if (Owner::claimed || !channel_.init(bsp::spi::SpiInterruptBackend<Backend>)) return Status::error;
        if constexpr (bsp::spi::SpiInterruptBackend<Backend>) {
            if (const auto st = Backend::bindCompleteHandler(&onComplete); st != Status::ok) return st;
            if (Backend::bindErrorHandler(&onHardwareError) != Status::ok) return Status::error;
        }
        Owner::claimed = ready_ = true;
        return Status::ok;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        peripheral::common::TryLockGuard lock{channel_.mutex};
        if (!lock.ownsLock()) return Status::busy;
        return Backend::readConfig(config);
    }

    [[nodiscard]] static Status writeConfig(const Configuration& config) noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        peripheral::common::TryLockGuard lock{channel_.mutex};
        if (!lock.ownsLock() || Backend::busy()) return Status::busy;
        return Backend::writeConfig(config);
    }

    template<TransferMode Mode = TransferMode::blocking, spi::TxBuffer Tx, std::integral Rep,
             spi::CsPolicy Cs = spi::NullCsPolicy>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status transmit(Tx&& tx_buf, units::time::milliseconds<Rep> timeout, Cs&& cs = {}) noexcept {
        using F = spi::FrameOf<Tx>;
        const std::span<const F> tx{tx_buf};
        const auto n = static_cast<std::uint16_t>(tx.size());
        return dispatch<Mode>(validBuffer<F>(tx), timeout, cs, [&]<class B = Backend>(std::uint32_t ms) noexcept {
            if constexpr (Mode == TransferMode::blocking) return B::template transmitBlocking<F>(tx.data(), n, ms);
            else if constexpr (Mode == TransferMode::interrupt) return B::template transmitIT<F>(tx.data(), n);
            else return B::template transmitDMA<F>(tx.data(), n);
        });
    }

    template<TransferMode Mode = TransferMode::blocking, spi::RxBuffer Rx, std::integral Rep,
             spi::CsPolicy Cs = spi::NullCsPolicy>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status receive(Rx&& rx_buf, units::time::milliseconds<Rep> timeout, Cs&& cs = {}) noexcept {
        using F = spi::FrameOf<Rx>;
        const std::span<F> rx{rx_buf};
        const auto n = static_cast<std::uint16_t>(rx.size());
        return dispatch<Mode>(validBuffer<F>(rx), timeout, cs, [&]<class B = Backend>(std::uint32_t ms) noexcept {
            if constexpr (Mode == TransferMode::blocking) return B::template receiveBlocking<F>(rx.data(), n, ms);
            else if constexpr (Mode == TransferMode::interrupt) return B::template receiveIT<F>(rx.data(), n);
            else return B::template receiveDMA<F>(rx.data(), n);
        });
    }

    template<TransferMode Mode = TransferMode::blocking, spi::TxBuffer Tx, spi::RxBuffer Rx,
             std::integral Rep, spi::CsPolicy Cs = spi::NullCsPolicy>
        requires ((Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma) &&
                  std::same_as<spi::FrameOf<Tx>, spi::FrameOf<Rx>>)
    [[nodiscard]] static Status exchange(Tx&& tx_buf, Rx&& rx_buf, units::time::milliseconds<Rep> timeout,
                                         Cs&& cs = {}) noexcept {
        using F = spi::FrameOf<Tx>;
        const std::span<const F> tx{tx_buf};
        const std::span<F> rx{rx_buf};
        const auto n = static_cast<std::uint16_t>(tx.size());
        return dispatch<Mode>(validBuffer<F>(tx) && tx.size() == rx.size(), timeout, cs,
            [&]<class B = Backend>(std::uint32_t ms) noexcept {
                if constexpr (Mode == TransferMode::blocking)
                    return B::template exchangeBlocking<F>(tx.data(), rx.data(), n, ms);
                else if constexpr (Mode == TransferMode::interrupt)
                    return B::template exchangeIT<F>(tx.data(), rx.data(), n);
                else
                    return B::template exchangeDMA<F>(tx.data(), rx.data(), n);
            });
    }

    [[nodiscard]] static bool busy() noexcept { return Backend::busy(); }
    [[nodiscard]] static spi::ErrorFlags getError() noexcept { return channel_.getError(&Backend::getError); }

private:
    inline static peripheral::common::SyncChannel<spi::ErrorFlags> channel_{};
    inline static bool ready_{false};

    template<spi::Frame F>
    static bool validBuffer(std::span<const F> b) noexcept { return !b.empty() && b.size() <= max_transfer_size; }

    template<spi::CsPolicy Cs>
    static auto csScope(Cs& cs) noexcept {
        return [&cs]<class Step>(Step&& step) noexcept -> Status {
            if constexpr (std::same_as<std::remove_cvref_t<Cs>, spi::NullCsPolicy>) return step();
            struct Guard { Cs& policy; ~Guard() noexcept { policy(false); } };
            cs(true);
            Guard guard{cs};
            return step();
        };
    }

    template<TransferMode Mode, std::integral Rep, spi::CsPolicy Cs, class Op>
    [[nodiscard]] static Status dispatch(bool valid, units::time::milliseconds<Rep> timeout,
                                         Cs& cs, Op&& op) noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        const bool ok = ready_ && valid;
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(ok, timeout, [&](std::uint32_t ms) noexcept { return op(ms); }, csScope(cs));
        } else {
            if constexpr (Mode == TransferMode::dma)
                static_assert(bsp::spi::SpiDmaBackend<Backend>,
                              "SPI DMA mode requires HAL DMA and USE_HAL_SPI_REGISTER_CALLBACKS=1");
            else
                static_assert(bsp::spi::SpiInterruptBackend<Backend>,
                              "SPI interrupt mode requires USE_HAL_SPI_REGISTER_CALLBACKS=1");
            return channel_.runAsync(ok, timeout, &Backend::abort, [&]() noexcept { return op(0u); }, csScope(cs));
        }
    }

    static void onComplete() noexcept { channel_.onComplete(); }
    static void onHardwareError(spi::ErrorFlags flags) noexcept { channel_.onHardwareError(flags); }
};

} // namespace os
