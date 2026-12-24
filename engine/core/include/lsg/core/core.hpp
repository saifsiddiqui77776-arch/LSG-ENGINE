#pragma once

#include <cstdint>
#include <string_view>

namespace lsg::core {

struct Version final {
    std::uint32_t major;
    std::uint32_t minor;
    std::uint32_t patch;
};

[[nodiscard]] constexpr Version engine_version() noexcept {
    return {0, 1, 0};
}

[[nodiscard]] constexpr std::string_view engine_name() noexcept {
    return "LSG ENGINE";
}

} // namespace lsg::core
