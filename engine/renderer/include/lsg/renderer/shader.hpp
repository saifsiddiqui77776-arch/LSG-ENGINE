#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace lsg::renderer {

enum class ShaderStatus : std::uint8_t { ok, empty, malformed, invalid_magic, invalid_version, invalid_instruction };

// Lightweight structural validation for SPIR-V blobs. This does not replace
// Vulkan driver validation or reflection and is safe to run before module creation.
[[nodiscard]] ShaderStatus validate_spirv(std::span<const std::byte> bytes) noexcept;

} // namespace lsg::renderer
