#include "lsg/renderer/frustum.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lsg::renderer {
namespace {

constexpr float kEpsilon = 1.0e-6F;

void set_plane(lsg::core::Vec4& destination, float x, float y, float z, float w) noexcept {
    const float magnitude = std::sqrt(x * x + y * y + z * z);
    if (magnitude <= kEpsilon) {
        destination = {};
        return;
    }
    destination = {x / magnitude, y / magnitude, z / magnitude, w / magnitude};
}

} // namespace

FrustumPlanes extract_frustum_planes(const lsg::core::Mat4& matrix) noexcept {
    // Clip-space plane extraction for the Vulkan [0, w] depth matrix emitted
    // by Camera::projection_matrix(). Mat4 uses column-major storage.
    FrustumPlanes result{};
    const auto row = [&matrix](std::size_t index, std::size_t column) {
        return matrix.elements[column * 4 + index];
    };
    set_plane(result.planes[0], row(3, 0) + row(0, 0), row(3, 1) + row(0, 1),
              row(3, 2) + row(0, 2), row(3, 3) + row(0, 3));
    set_plane(result.planes[1], row(3, 0) - row(0, 0), row(3, 1) - row(0, 1),
              row(3, 2) - row(0, 2), row(3, 3) - row(0, 3));
    set_plane(result.planes[2], row(3, 0) + row(1, 0), row(3, 1) + row(1, 1),
              row(3, 2) + row(1, 2), row(3, 3) + row(1, 3));
    set_plane(result.planes[3], row(3, 0) - row(1, 0), row(3, 1) - row(1, 1),
              row(3, 2) - row(1, 2), row(3, 3) - row(1, 3));
    set_plane(result.planes[4], row(2, 0), row(2, 1), row(2, 2), row(2, 3));
    set_plane(result.planes[5], row(3, 0) - row(2, 0), row(3, 1) - row(2, 1),
              row(3, 2) - row(2, 2), row(3, 3) - row(2, 3));
    return result;
}

bool box_in_frustum(const FrustumPlanes& frustum, const lsg::core::Vec3& center,
                    const lsg::core::Vec3& half_extent) noexcept {
    for (const auto& plane : frustum.planes) {
        const float distance = plane.x * center.x + plane.y * center.y +
                               plane.z * center.z + plane.w;
        const float radius = std::fabs(plane.x) * half_extent.x +
                             std::fabs(plane.y) * half_extent.y +
                             std::fabs(plane.z) * half_extent.z;
        if (distance + radius < -kEpsilon) return false;
    }
    return true;
}

std::vector<std::uint32_t> cull_meshes_by_frustum(
    const FrustumPlanes& frustum, const std::vector<Mesh>& meshes,
    const std::vector<lsg::core::Mat4>& instance_transforms) noexcept {
    std::vector<std::uint32_t> visible;
    const auto count = std::min(meshes.size(),
                                static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()));
    visible.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& bounds = meshes[i].bounds();
        const auto transform = i < instance_transforms.size()
                                   ? instance_transforms[i]
                                   : lsg::core::Mat4::identity();
        // Transform local AABB center and conservatively transform its extents
        // using the absolute linear part of the matrix (supports rotation/scale).
        const auto& c = bounds.center;
        const auto& e = bounds.half_extent;
        const float cx = transform.elements[0] * c.x + transform.elements[4] * c.y +
                         transform.elements[8] * c.z + transform.elements[12];
        const float cy = transform.elements[1] * c.x + transform.elements[5] * c.y +
                         transform.elements[9] * c.z + transform.elements[13];
        const float cz = transform.elements[2] * c.x + transform.elements[6] * c.y +
                         transform.elements[10] * c.z + transform.elements[14];
        const lsg::core::Vec3 world_center{cx, cy, cz};
        const lsg::core::Vec3 world_extent{
            std::fabs(transform.elements[0]) * e.x + std::fabs(transform.elements[4]) * e.y +
                std::fabs(transform.elements[8]) * e.z,
            std::fabs(transform.elements[1]) * e.x + std::fabs(transform.elements[5]) * e.y +
                std::fabs(transform.elements[9]) * e.z,
            std::fabs(transform.elements[2]) * e.x + std::fabs(transform.elements[6]) * e.y +
                std::fabs(transform.elements[10]) * e.z};
        if (box_in_frustum(frustum, world_center, world_extent)) {
            visible.push_back(static_cast<std::uint32_t>(i));
        }
    }
    return visible;
}

} // namespace lsg::renderer
