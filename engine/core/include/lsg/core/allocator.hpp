#pragma once

#include <cstddef>
#include <memory>
#include <new>
#include <type_traits>

namespace lsg::core {

// STL-compatible allocator backed by the process heap. Allocator instances
// carry no state and may be compared/rebound freely.
template <typename T>
class HeapAllocator final {
public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using is_always_equal = std::true_type;

    constexpr HeapAllocator() noexcept = default;

    template <typename U>
    constexpr HeapAllocator(const HeapAllocator<U>&) noexcept {}

    [[nodiscard]] T* allocate(std::size_t count) {
        if (count > max_size()) {
            throw std::bad_array_new_length{};
        }
        return static_cast<T*>(::operator new(count * sizeof(T)));
    }

    void deallocate(T* pointer, std::size_t) noexcept {
        ::operator delete(pointer);
    }

    [[nodiscard]] constexpr std::size_t max_size() const noexcept {
        return static_cast<std::size_t>(-1) / sizeof(T);
    }
};

template <typename T, typename U>
constexpr bool operator==(const HeapAllocator<T>&, const HeapAllocator<U>&) noexcept {
    return true;
}

template <typename T, typename U>
constexpr bool operator!=(const HeapAllocator<T>&, const HeapAllocator<U>&) noexcept {
    return false;
}

template <typename T>
using CoreUniquePtr = std::unique_ptr<T>;

} // namespace lsg::core
