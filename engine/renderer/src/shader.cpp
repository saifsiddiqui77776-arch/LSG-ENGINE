#include "lsg/renderer/shader.hpp"

#include <bit>
#include <cstring>

namespace lsg::renderer {
namespace {
constexpr std::uint32_t spirv_magic = 0x07230203U;
constexpr std::uint32_t max_supported_version = 0x00010600U;
constexpr std::uint32_t max_id_bound = 1U << 24U;
std::uint32_t read_word(const std::byte* ptr, bool swap) noexcept {
    std::uint32_t value = 0;
    std::memcpy(&value, ptr, sizeof(value));
    if (!swap) return value;
    return ((value & 0x000000ffU) << 24U) | ((value & 0x0000ff00U) << 8U) |
           ((value & 0x00ff0000U) >> 8U) | ((value & 0xff000000U) >> 24U);
}
} // namespace

ShaderStatus validate_spirv(std::span<const std::byte> bytes) noexcept {
    if (bytes.empty()) return ShaderStatus::empty;
    if (bytes.size() < 20 || (bytes.size() % sizeof(std::uint32_t)) != 0)
        return ShaderStatus::malformed;
    std::uint32_t magic = read_word(bytes.data(), false);
    const bool swap = magic == 0x03022307U;
    if (swap) magic = read_word(bytes.data(), true);
    if (magic != spirv_magic) return ShaderStatus::invalid_magic;
    const auto version = read_word(bytes.data() + 4, swap);
    if ((version & 0xff0000ffU) != 0 || version > max_supported_version || version < 0x00010000U)
        return ShaderStatus::invalid_version;
    const auto bound = read_word(bytes.data() + 12, swap);
    if (bound == 0 || bound > max_id_bound || read_word(bytes.data() + 16, swap) != 0)
        return ShaderStatus::malformed;
    for (std::size_t offset = 20; offset < bytes.size();) {
        const std::uint32_t instruction = read_word(bytes.data() + offset, swap);
        const auto word_count = instruction >> 16U;
        if (word_count == 0 || static_cast<std::size_t>(word_count) > (bytes.size() - offset) / 4)
            return ShaderStatus::invalid_instruction;
        offset += static_cast<std::size_t>(word_count) * 4;
    }
    return ShaderStatus::ok;
}

} // namespace lsg::renderer
