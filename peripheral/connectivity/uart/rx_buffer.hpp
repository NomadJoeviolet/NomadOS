#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace os::uart {

// 只读字节视图；两段存储由调用方持有，视图不延长其生命周期。
class ByteView {
public:
    constexpr ByteView(std::span<const std::uint8_t> first = {},
                       std::span<const std::uint8_t> second = {}) noexcept
        : first_(first), second_(second) {}

    [[nodiscard]] constexpr std::size_t size() const noexcept {
        return first_.size() + second_.size();
    }

    [[nodiscard]] constexpr bool empty() const noexcept { return size() == 0; }

    // 调用方保证 index < size()。
    [[nodiscard]] constexpr std::uint8_t operator[](std::size_t index) const noexcept {
        return index < first_.size() ? first_[index] : second_[index - first_.size()];
    }

private:
    std::span<const std::uint8_t> first_{};
    std::span<const std::uint8_t> second_{};
};

namespace detail {

// 接收环形缓冲区只借用外部存储，不分配内存；调用方负责串行访问。
class RxBuffer {
public:
    void reset(std::span<std::uint8_t> storage = {}) noexcept {
        storage_ = storage;
        clear();
    }

    // 丢弃有效数据，不擦除外部存储。
    void clear() noexcept {
        head_ = 0;
        size_ = 0;
    }

    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] std::size_t free() const noexcept { return storage_.size() - size_; }

    [[nodiscard]] ByteView view() const noexcept {
        if (size_ == 0) return {};
        const auto first = std::min(size_, storage_.size() - head_);
        return {storage_.subspan(head_, first), storage_.first(size_ - first)};
    }

    // 输入不能与环形存储重叠；空间不足时只追加可容纳的前缀。
    [[nodiscard]] std::size_t append(std::span<const std::uint8_t> input) noexcept {
        const auto count = std::min(input.size(), free());
        if (count == 0) return 0;
        auto tail = head_ + size_;
        if (tail >= storage_.size()) tail -= storage_.size();
        const auto first = std::min(count, storage_.size() - tail);
        std::memcpy(storage_.data() + tail, input.data(), first);
        if (count > first) {
            std::memcpy(storage_.data(), input.data() + first, count - first);
        }
        size_ += count;
        return count;
    }

    // 调用方保证 count <= size()；消费全部数据也保留读头的环形推进。
    void consume(std::size_t count) noexcept {
        if (count == 0) return;
        head_ += count;
        if (head_ >= storage_.size()) head_ -= storage_.size();
        size_ -= count;
    }

    // 调用方保证 output.size() <= size()，且输出不能与环形存储重叠。
    // 复制有效前缀，不消费数据；跨尾时分成两次复制。
    void copyFront(std::span<std::uint8_t> output) const noexcept {
        if (output.empty()) return;
        const auto first = std::min(output.size(), storage_.size() - head_);
        std::memcpy(output.data(), storage_.data() + head_, first);
        if (output.size() > first) {
            std::memcpy(output.data() + first, storage_.data(), output.size() - first);
        }
    }

private:
    std::span<std::uint8_t> storage_{};
    std::size_t head_{};
    std::size_t size_{};
};

} // namespace detail
} // namespace os::uart
