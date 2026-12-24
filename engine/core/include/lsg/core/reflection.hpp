#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <concepts>
#include <string_view>
#include <type_traits>

namespace lsg::core {

enum class PropertyKind : std::uint8_t { boolean, signed_integer, unsigned_integer, real32, text };

struct PropertyDescriptor final {
    std::string_view name;
    PropertyKind kind;
    std::uint32_t since_version;
};

struct TypeDescriptor final {
    std::string_view name;
    std::uint32_t version;
    std::span<const PropertyDescriptor> properties;
};

// Metadata is explicitly declared by each module; this core header does not
// introduce a global registry or static-initialization ordering dependency.
template <typename T>
struct Reflection;

template <typename T>
concept Reflected = requires {
    { Reflection<T>::descriptor() } -> std::same_as<const TypeDescriptor&>;
};

} // namespace lsg::core
