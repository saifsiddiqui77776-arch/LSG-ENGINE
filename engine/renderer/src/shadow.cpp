#include "lsg/renderer/shadow.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lsg::renderer {

ShadowStatus ShadowPlanner::build(const ShadowConfig& config,
                                  const std::vector<Light>& lights,
                                  ShadowPlan& output) const {
    if (config.cascade_count == 0 || config.cascade_count > 8 ||
        !std::isfinite(config.camera_near) || !std::isfinite(config.camera_far) ||
        config.camera_near <= 0.0F || config.camera_far <= config.camera_near ||
        !std::isfinite(config.split_lambda) || config.split_lambda < 0.0F ||
        config.split_lambda > 1.0F) {
        return ShadowStatus::invalid_config;
    }

    ShadowPlan candidate;
    candidate.cascades.reserve(config.cascade_count);
    const float near_distance = config.camera_near;
    const float far_distance = config.camera_far;
    const float ratio = far_distance / near_distance;
    float previous = near_distance;
    for (std::uint32_t i = 1; i <= config.cascade_count; ++i) {
        const float fraction = static_cast<float>(i) / static_cast<float>(config.cascade_count);
        const float logarithmic = near_distance * std::pow(ratio, fraction);
        const float uniform = near_distance + (far_distance - near_distance) * fraction;
        const float split = config.split_lambda * logarithmic +
                            (1.0F - config.split_lambda) * uniform;
        candidate.cascades.push_back({previous, split});
        previous = split;
    }

    const auto local_limit = std::min<std::size_t>(config.max_local_shadow_lights,
                                                    std::numeric_limits<std::uint16_t>::max());
    for (std::size_t i = 0; i < lights.size(); ++i) {
        const auto& light = lights[i];
        if (!light.enabled || (light.type != LightType::point && light.type != LightType::spot)) continue;
        if (candidate.local_lights.size() < local_limit &&
            i <= std::numeric_limits<std::uint32_t>::max()) {
            candidate.local_lights.push_back({static_cast<std::uint32_t>(i),
                static_cast<std::uint16_t>(candidate.local_lights.size())});
        } else {
            ++candidate.skipped_local_lights;
        }
    }
    output = std::move(candidate);
    return ShadowStatus::ok;
}

} // namespace lsg::renderer
