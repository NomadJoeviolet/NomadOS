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
    static_assert((NOMADOS_SPI_RUNTIME_MASK & ~0x7Eu) == 0u,
                  "NOMADOS_SPI_RUNTIME_MASK selects logical SPI ports 1..6");
    static constexpr bool runtimeEnabled = LogicalId >= 1 && LogicalId <= 6 &&
        ((NOMADOS_SPI_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = spi::Status;
    using Configuration = spi::Config;
    using TransferMode = spi::TransferMode;
    static constexpr std::size_t max_transfer_size = Backend::max_transfer_size;
    Spi() = delete;

    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        if (!Owner::canClaim(bsp::Peripheral::Spi, LogicalId)) return Status::error;
        if (Owner::owns(bsp::Peripheral::Spi, LogicalId)) return Status::ok;
        if (!channel_.init(bsp::spi::SpiInterruptBackend<Backend>)) return Status::error;
        if constexpr (bsp::spi::SpiInterruptBackend<Backend>) {
            const auto st = Backend::bindCompleteHandler(&onComplete);
            if (st != Status::ok) return st;
            if (Backend::bindErrorHandler(&onHardwareError) != Status::ok) return Status::error;
        }
        Owner::claim(bsp::Peripheral::Spi, LogicalId);
        return Status::ok;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept { return Backend::readConfig(config); }

    template<TransferMode Mode = TransferMode::blocking, spi::TxBuffer Tx, std::integral Rep,
             spi::CsPolicy Cs = spi::NullCsPolicy>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status transmit(Tx&& tx_buf, units::time::milliseconds<Rep> timeout,
                                         Cs&& cs = {}) noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        using F = spi::FrameOf<Tx>;
        const std::span<const F> tx{tx_buf};
        const auto n = static_cast<std::uint16_t>(tx.size());
        const bool ok = Owner::owns(bsp::Peripheral::Spi, LogicalId) && validBuffer<F>(tx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(
                ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) noexcept { return Backend::template transmitBlocking<F>(tx.data(), n, ms); },
                csScope(cs));
        } else {
            checkAsync<Mode>();
            return channel_.runAsync(
                ok, timeout, &Backend::busy, &Backend::abort,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::template transmitIT<F>(tx.data(), n);
                    else return Backend::template transmitDMA<F>(tx.data(), n);
                }, csScope(cs));
        }
    }

    template<TransferMode Mode = TransferMode::blocking, spi::RxBuffer Rx, std::integral Rep,
             spi::CsPolicy Cs = spi::NullCsPolicy>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status receive(Rx&& rx_buf, units::time::milliseconds<Rep> timeout,
                                        Cs&& cs = {}) noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        using F = spi::FrameOf<Rx>;
        const std::span<F> rx{rx_buf};
        const auto n = static_cast<std::uint16_t>(rx.size());
        const bool ok = Owner::owns(bsp::Peripheral::Spi, LogicalId) && validBuffer<F>(rx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(
                ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) noexcept { return Backend::template receiveBlocking<F>(rx.data(), n, ms); },
                csScope(cs));
        } else {
            checkAsync<Mode>();
            return channel_.runAsync(
                ok, timeout, &Backend::busy, &Backend::abort,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::template receiveIT<F>(rx.data(), n);
                    else return Backend::template receiveDMA<F>(rx.data(), n);
                }, csScope(cs));
        }
    }

    template<TransferMode Mode = TransferMode::blocking, spi::TxBuffer Tx, spi::RxBuffer Rx,
             std::integral Rep, spi::CsPolicy Cs = spi::NullCsPolicy>
        requires ((Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma) &&
                  std::same_as<spi::FrameOf<Tx>, spi::FrameOf<Rx>>)
    [[nodiscard]] static Status exchange(Tx&& tx_buf, Rx&& rx_buf, units::time::milliseconds<Rep> timeout,
                                         Cs&& cs = {}) noexcept {
        static_assert(runtimeEnabled, "Spi runtime is disabled for this logical port");
        using F = spi::FrameOf<Tx>;
        const std::span<const F> tx{tx_buf};
        const std::span<F> rx{rx_buf};
        const auto n = static_cast<std::uint16_t>(tx.size());
        const bool ok = Owner::owns(bsp::Peripheral::Spi, LogicalId) && validExchange<F>(tx, rx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(
                ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) noexcept { return Backend::template exchangeBlocking<F>(tx.data(), rx.data(), n, ms); },
                csScope(cs));
        } else {
            checkAsync<Mode>();
            return channel_.runAsync(
                ok, timeout, &Backend::busy, &Backend::abort,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::template exchangeIT<F>(tx.data(), rx.data(), n);
                    else return Backend::template exchangeDMA<F>(tx.data(), rx.data(), n);
                }, csScope(cs));
        }
    }

    [[nodiscard]] static bool busy() noexcept { return Backend::busy(); }
    [[nodiscard]] static spi::ErrorFlags getError() noexcept { return channel_.getError(&Backend::getError); }

private:
    inline static peripheral::common::SyncChannel<spi::ErrorFlags> channel_{};

    template<TransferMode Mode>
    static consteval void checkAsync() noexcept {
        if constexpr (Mode == TransferMode::dma) {
            static_assert(bsp::spi::SpiDmaBackend<Backend>,
                          "SPI DMA mode requires HAL DMA and USE_HAL_SPI_REGISTER_CALLBACKS=1");
        } else {
            static_assert(bsp::spi::SpiInterruptBackend<Backend>,
                          "SPI interrupt mode requires USE_HAL_SPI_REGISTER_CALLBACKS=1");
        }
    }

    template<spi::Frame F>
    static bool validBuffer(std::span<const F> b) noexcept {
        return b.data() != nullptr && !b.empty() && b.size() <= max_transfer_size;
    }

    template<spi::Frame F>
    static bool validExchange(std::span<const F> tx, std::span<F> rx) noexcept {
        return validBuffer<F>(tx) && validBuffer<F>(rx) && tx.size() == rx.size();
    }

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

    static void onComplete() noexcept { channel_.onComplete(); }
    static void onHardwareError(spi::ErrorFlags flags) noexcept { channel_.onHardwareError(flags); }
};

} // namespace os
