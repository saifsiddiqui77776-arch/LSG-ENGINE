#pragma once

#include "lsg/core/math.hpp"
#include "lsg/renderer/camera.hpp"
#include "lsg/renderer/mesh.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace lsg::renderer {

enum class FrustumPlaneIndex : std::uint8_t { left, right, bottom, top, near, far, count };

struct FrustumPlanes final {
    std::array<lsg::core::Vec4, 6> planes{};
};

// Extracts six normalized world-space frustum planes from the camera view-projection matrix.
[[nodiscard]] FrustumPlanes extract_frustum_planes(const lsg::core::Mat4& view_projection) noexcept;

// Tests an axis-aligned bounding box (given by center + half extent) against
// the frustum planes. Returns true if the box is potentially visible
// (intersecting or inside any plane). Conservative: may report visible boxes
// that are actually outside.
[[nodiscard]] bool box_in_frustum(const FrustumPlanes& frustum,
                                  const lsg::core::Vec3& center,
                                  const lsg::core::Vec3& half_extent) noexcept;

// Returns the mesh indices whose bounds intersect the frustum.
[[nodiscard]] std::vector<std::uint32_t> cull_meshes_by_frustum(
    const FrustumPlanes& frustum,
    const std::vector<Mesh>& meshes,
    const std::vector<lsg::core::Mat4>& instance_transforms) noexcept;

} // namespace lsg::renderer
