#include "lsg/renderer/camera.hpp"

#include <algorithm>
#include <cmath>

namespace lsg::renderer {
namespace {
constexpr float kDegToRad = 0.0174532925F;
constexpr float kEpsilon = 1.0e-6F;
}

lsg::core::Mat4 Camera::view_matrix() const noexcept {
    const auto f = lsg::core::normalize_or_zero(forward);
    auto r = lsg::core::normalize_or_zero(lsg::core::cross(f, up));
    if (lsg::core::length(r) <= kEpsilon) r = {1.0F, 0.0F, 0.0F};
    const auto u = lsg::core::cross(r, f);
    auto view = lsg::core::Mat4::identity();
    view.elements[0] = r.x; view.elements[4] = r.y; view.elements[8] = r.z;
    view.elements[1] = u.x; view.elements[5] = u.y; view.elements[9] = u.z;
    view.elements[2] = -f.x; view.elements[6] = -f.y; view.elements[10] = -f.z;
    view.elements[12] = -lsg::core::dot(r, position);
    view.elements[13] = -lsg::core::dot(u, position);
    view.elements[14] = lsg::core::dot(f, position);
    return view;
}

lsg::core::Mat4 Camera::projection_matrix() const noexcept {
    auto result = lsg::core::Mat4{};
    const float near_value = std::max(near_plane, kEpsilon);
    const float far_value = std::max(far_plane, near_value + kEpsilon);
    if (projection == ProjectionType::perspective) {
        const float fov = std::clamp(field_of_view_deg, 1.0F, 179.0F) * kDegToRad;
        const float f = 1.0F / std::tan(fov * 0.5F);
        const float aspect = std::max(aspect_ratio, kEpsilon);
        result.elements[0] = f / aspect;
        result.elements[5] = f;
        result.elements[10] = -far_value / (far_value - near_value);
        result.elements[11] = -1.0F;
        result.elements[14] = -(far_value * near_value) / (far_value - near_value);
    } else {
        const float width = std::max(ortho_width, kEpsilon);
        const float height = std::max(ortho_height, kEpsilon);
        result = lsg::core::Mat4::identity();
        result.elements[0] = 2.0F / width;
        result.elements[5] = 2.0F / height;
        result.elements[10] = 1.0F / (far_value - near_value);
        result.elements[14] = far_value / (far_value - near_value);
    }
    return result;
}

lsg::core::Mat4 Camera::view_projection_matrix() const noexcept {
    return projection_matrix() * view_matrix();
}

void Camera::set_look_at(lsg::core::Vec3 target) noexcept {
    const auto direction = lsg::core::normalize_or_zero(target - position);
    if (lsg::core::length(direction) <= kEpsilon) return;
    forward = direction;
    right = lsg::core::normalize_or_zero(lsg::core::cross(forward, {0.0F, 1.0F, 0.0F}));
    if (lsg::core::length(right) <= kEpsilon) right = {1.0F, 0.0F, 0.0F};
    up = lsg::core::cross(right, forward);
}

} // namespace lsg::renderer
