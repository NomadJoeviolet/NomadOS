#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <units/time.h>

#include "BSP/interface/peripheral/usrt/backend_concept.hpp"
#include "BSP/interface/peripheral/usrt/usrt_traits.hpp"
#include "NomadOS/config.hpp"
#include "NomadOS/peripheral/common/resource_owner.hpp"
#include "NomadOS/peripheral/common/sync_channel.hpp"
#include "NomadOS/peripheral/connectivity/usrt/types.hpp"

namespace os {

// 点对点同步时钟串口（USRT 主机）门面：共享 PhysicalResourceKey{Usart, Id} 防同异步角色冲突。
template<std::size_t LogicalId>
class Usrt {
    using Backend = typename bsp::UsrtPortTraits<LogicalId>::Backend;
    static_assert(bsp::usrt::UsrtBlockingBackend<Backend>, "Usrt requires a USRT blocking backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;
    static_assert((NOMADOS_USRT_RUNTIME_MASK & ~0x1FFEu) == 0u,
                  "NOMADOS_USRT_RUNTIME_MASK selects logical USRT ports 1..12");
    static constexpr bool runtimeEnabled = LogicalId >= 1 && LogicalId <= 12 &&
        ((NOMADOS_USRT_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = usrt::Status;
    using Configuration = usrt::Config;
    using TransferMode = usrt::TransferMode;
    static constexpr std::size_t max_transfer_size = Backend::max_transfer_size;

    Usrt() = delete;

    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Usrt runtime is disabled for this logical port");
        if (!Owner::canClaim(bsp::Peripheral::Usrt, LogicalId)) return Status::error;
        if (Owner::owns(bsp::Peripheral::Usrt, LogicalId)) return Status::ok;
        if (!channel_.init(bsp::usrt::UsrtInterruptBackend<Backend>)) return Status::error;
        if constexpr (bsp::usrt::UsrtInterruptBackend<Backend>) {
            const auto st = Backend::bindCompleteHandler(&onComplete);
            if (st != Status::ok) return st;
            if (Backend::bindErrorHandler(&onHardwareError) != Status::ok) return Status::error;
        }
        Owner::claim(bsp::Peripheral::Usrt, LogicalId);
        return Status::ok;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept {
        return Backend::readConfig(config);
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status transmit(std::span<const std::uint8_t> tx,
                                         units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "Usrt runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(tx.size());
        const bool ok = Owner::owns(bsp::Peripheral::Usrt, LogicalId) && validBuffer(tx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(
                ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) { return Backend::transmitBlocking(tx.data(), n, ms); });
        } else {
            checkAsync<Mode>();
            return channel_.runAsync(
                ok, timeout, &Backend::busy, &Backend::abort, [&] {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::transmitIT(tx.data(), n);
                    else return Backend::transmitDMA(tx.data(), n);
                });
        }
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status receive(std::span<std::uint8_t> rx,
                                        units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "Usrt runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(rx.size());
        const bool ok = Owner::owns(bsp::Peripheral::Usrt, LogicalId) && validBuffer(rx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(
                ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) { return Backend::receiveBlocking(rx.data(), n, ms); });
        } else {
            checkAsync<Mode>();
            return channel_.runAsync(
                ok, timeout, &Backend::busy, &Backend::abort, [&] {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::receiveIT(rx.data(), n);
                    else return Backend::receiveDMA(rx.data(), n);
                });
        }
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status exchange(std::span<const std::uint8_t> tx, std::span<std::uint8_t> rx,
                                         units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "Usrt runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(tx.size());
        const bool ok = Owner::owns(bsp::Peripheral::Usrt, LogicalId) && validExchange(tx, rx);
        if constexpr (Mode == TransferMode::blocking) {
            return channel_.runBlocking(
                ok, timeout, &Backend::busy,
                [&](std::uint32_t ms) { return Backend::exchangeBlocking(tx.data(), rx.data(), n, ms); });
        } else {
            checkAsync<Mode>();
            return channel_.runAsync(
                ok, timeout, &Backend::busy, &Backend::abort, [&] {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::exchangeIT(tx.data(), rx.data(), n);
                    else return Backend::exchangeDMA(tx.data(), rx.data(), n);
                });
        }
    }

    [[nodiscard]] static bool busy() noexcept { return Backend::busy(); }
    [[nodiscard]] static usrt::ErrorFlags getError() noexcept { return channel_.getError(&Backend::getError); }

private:
    inline static peripheral::common::SyncChannel<usrt::ErrorFlags> channel_{};

    template<TransferMode Mode>
    static consteval void checkAsync() noexcept {
        if constexpr (Mode == TransferMode::dma) {
            static_assert(bsp::usrt::UsrtDmaBackend<Backend>,
                          "USRT DMA mode requires HAL DMA and USE_HAL_USART_REGISTER_CALLBACKS=1");
        } else {
            static_assert(bsp::usrt::UsrtInterruptBackend<Backend>,
                          "USRT interrupt mode requires USE_HAL_USART_REGISTER_CALLBACKS=1");
        }
    }

    static bool validBuffer(std::span<const std::uint8_t> b) noexcept {
        return b.data() != nullptr && !b.empty() && b.size() <= max_transfer_size;
    }

    static bool validExchange(std::span<const std::uint8_t> tx, std::span<const std::uint8_t> rx) noexcept {
        return validBuffer(tx) && validBuffer(rx) && tx.size() == rx.size();
    }

    static void onComplete() noexcept { channel_.onComplete(); }
    static void onHardwareError(usrt::ErrorFlags flags) noexcept { channel_.onHardwareError(flags); }
};

} // namespace os
