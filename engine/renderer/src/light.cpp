#include "lsg/renderer/light.hpp"

#include <algorithm>
#include <cmath>

namespace lsg::renderer {
namespace {

bool finite(float value) noexcept { return std::isfinite(value); }
bool finite(lsg::core::Vec3 value) noexcept {
    return finite(value.x) && finite(value.y) && finite(value.z);
}

} // namespace

bool LightManager::valid(const Light& light) const noexcept {
    if (!finite(light.position) || !finite(light.direction) || !finite(light.color) ||
        !finite(light.intensity) || light.intensity < 0.0F) {
        return false;
    }
    if (light.type == LightType::point || light.type == LightType::spot) {
        if (!finite(light.range) || light.range <= 0.0F) return false;
    }
    if (light.type == LightType::directional || light.type == LightType::spot) {
        if (lsg::core::length(light.direction) <= 1.0e-6F) return false;
    }
    if (light.type == LightType::spot) {
        if (!finite(light.inner_angle_deg) || !finite(light.outer_angle_deg) ||
            light.inner_angle_deg < 0.0F || light.outer_angle_deg <= 0.0F ||
            light.outer_angle_deg > 89.0F || light.inner_angle_deg > light.outer_angle_deg) {
            return false;
        }
    }
    return true;
}

std::uint32_t LightManager::count(LightType type, std::uint32_t excluding) const noexcept {
    std::uint32_t result = 0;
    for (std::uint32_t i = 0; i < lights_.size(); ++i) {
        if (i != excluding && lights_[i].type == type) ++result;
    }
    return result;
}

bool LightManager::has_capacity(LightType type, std::uint32_t replacing) const noexcept {
    std::uint32_t limit = 0;
    switch (type) {
    case LightType::directional: limit = limits_.directional; break;
    case LightType::point: limit = limits_.point; break;
    case LightType::spot: limit = limits_.spot; break;
    case LightType::sky: limit = limits_.sky; break;
    }
    return count(type, replacing) < limit;
}

LightStatus LightManager::add(const Light& light, std::uint32_t* index) {
    if (!valid(light)) return LightStatus::invalid_argument;
    if (!has_capacity(light.type)) return LightStatus::capacity_reached;
    if (lights_.size() >= UINT32_MAX) return LightStatus::capacity_reached;
    lights_.push_back(light);
    if (index) *index = static_cast<std::uint32_t>(lights_.size() - 1);
    return LightStatus::ok;
}

LightStatus LightManager::update(std::uint32_t index, const Light& light) noexcept {
    if (index >= lights_.size()) return LightStatus::invalid_index;
    if (!valid(light)) return LightStatus::invalid_argument;
    if (!has_capacity(light.type, index)) return LightStatus::capacity_reached;
    lights_[index] = light;
    return LightStatus::ok;
}

LightStatus LightManager::remove(std::uint32_t index) noexcept {
    if (index >= lights_.size()) return LightStatus::invalid_index;
    lights_.erase(lights_.begin() + index);
    return LightStatus::ok;
}

const Light* LightManager::get(std::uint32_t index) const noexcept {
    return index < lights_.size() ? &lights_[index] : nullptr;
}

} // namespace lsg::renderer
