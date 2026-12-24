#pragma once

#include <cmath>

namespace lsg::core {

struct Vec2 final {
    float x = 0.0F;
    float y = 0.0F;
};

struct Vec3 final {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;

    [[nodiscard]] constexpr bool operator==(const Vec3&) const noexcept = default;

    [[nodiscard]] constexpr Vec3 operator+(Vec3 rhs) const noexcept {
        return {x + rhs.x, y + rhs.y, z + rhs.z};
    }
    [[nodiscard]] constexpr Vec3 operator-(Vec3 rhs) const noexcept {
        return {x - rhs.x, y - rhs.y, z - rhs.z};
    }
    [[nodiscard]] constexpr Vec3 operator*(float scalar) const noexcept {
        return {x * scalar, y * scalar, z * scalar};
    }
};

[[nodiscard]] constexpr float dot(Vec3 lhs, Vec3 rhs) noexcept {
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

[[nodiscard]] constexpr Vec3 cross(Vec3 lhs, Vec3 rhs) noexcept {
    return {lhs.y * rhs.z - lhs.z * rhs.y,
            lhs.z * rhs.x - lhs.x * rhs.z,
            lhs.x * rhs.y - lhs.y * rhs.x};
}

[[nodiscard]] inline float length(Vec3 value) noexcept {
    return std::sqrt(dot(value, value));
}

[[nodiscard]] inline Vec3 normalize_or_zero(Vec3 value) noexcept {
    const float magnitude = length(value);
    return magnitude > 0.0F ? value * (1.0F / magnitude) : Vec3{};
}

struct Mat4 final {
    // Column-major storage, matching Vulkan's default matrix convention.
    float elements[16]{};

    [[nodiscard]] static constexpr Mat4 identity() noexcept {
        Mat4 result{};
        result.elements[0] = 1.0F;
        result.elements[5] = 1.0F;
        result.elements[10] = 1.0F;
        result.elements[15] = 1.0F;
        return result;
    }
};

} // namespace lsg::core
