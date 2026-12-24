#pragma once

#include "lsg/core/allocator.hpp"

#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace lsg::core {

template <typename T>
using CoreVector = std::vector<T, HeapAllocator<T>>;

template <typename T, std::size_t Size>
using FixedArray = std::array<T, Size>;

// A bounded, allocation-free stack. try_push/try_pop make capacity behavior
// explicit so runtime call sites can handle exhaustion without exceptions.
template <typename T, std::size_t Capacity>
class FixedStack final {
    static_assert(Capacity > 0);

public:
    [[nodiscard]] constexpr std::size_t size() const noexcept { return size_; }
    [[nodiscard]] static constexpr std::size_t capacity() noexcept { return Capacity; }
    [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] constexpr bool full() const noexcept { return size_ == Capacity; }

    template <typename U>
    [[nodiscard]] bool try_push(U&& value) {
        if (full()) {
            return false;
        }
        values_[size_++] = static_cast<T>(std::forward<U>(value));
        return true;
    }

    [[nodiscard]] bool try_pop(T& output) {
        if (empty()) {
            return false;
        }
        output = std::move(values_[--size_]);
        return true;
    }

    [[nodiscard]] T* top() noexcept { return empty() ? nullptr : &values_[size_ - 1]; }
    [[nodiscard]] const T* top() const noexcept {
        return empty() ? nullptr : &values_[size_ - 1];
    }

private:
    std::array<T, Capacity> values_{};
    std::size_t size_ = 0;
};

} // namespace lsg::core
