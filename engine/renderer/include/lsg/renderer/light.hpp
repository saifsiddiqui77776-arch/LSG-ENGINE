#pragma once

#include "lsg/core/math.hpp"

#include <cstdint>
#include <vector>

namespace lsg::renderer {

enum class LightType : std::uint8_t { directional, point, spot, sky };

struct Light final {
    LightType type = LightType::point;
    lsg::core::Vec3 position{};
    // Direction points from the light into the scene.
    lsg::core::Vec3 direction{0.0F, -1.0F, 0.0F};
    lsg::core::Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    float range = 10.0F;
    // Spot cone angles in degrees, with inner_angle <= outer_angle.
    float inner_angle_deg = 20.0F;
    float outer_angle_deg = 30.0F;
    bool enabled = true;
};

struct LightLimits final {
    std::uint32_t directional = 4;
    std::uint32_t point = 256;
    std::uint32_t spot = 64;
    std::uint32_t sky = 1;
};

enum class LightStatus : std::uint8_t {
    ok,
    invalid_argument,
    capacity_reached,
    invalid_index
};

// CPU-side light descriptions and validation only. This class does not create
// Vulkan resources or submit lighting data to a shader.
class LightManager final {
public:
    explicit LightManager(LightLimits limits = {}) noexcept : limits_(limits) {}

    [[nodiscard]] LightStatus add(const Light& light, std::uint32_t* index = nullptr);
    [[nodiscard]] LightStatus update(std::uint32_t index, const Light& light) noexcept;
    [[nodiscard]] LightStatus remove(std::uint32_t index) noexcept;
    [[nodiscard]] const Light* get(std::uint32_t index) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return lights_.size(); }
    [[nodiscard]] const std::vector<Light>& lights() const noexcept { return lights_; }
    void clear() noexcept { lights_.clear(); }

private:
    [[nodiscard]] bool valid(const Light& light) const noexcept;
    [[nodiscard]] bool has_capacity(LightType type, std::uint32_t replacing = UINT32_MAX) const noexcept;
    [[nodiscard]] std::uint32_t count(LightType type, std::uint32_t excluding = UINT32_MAX) const noexcept;

    LightLimits limits_;
    std::vector<Light> lights_;
};

} // namespace lsg::renderer
