#pragma once

#include "lsg/renderer/light.hpp"

#include <cstdint>
#include <vector>

namespace lsg::renderer {

struct ShadowConfig final {
    std::uint8_t cascade_count = 4;
    float camera_near = 0.1F;
    float camera_far = 1000.0F;
    // Blend between logarithmic (1) and uniform (0) split distances.
    float split_lambda = 0.5F;
    std::uint16_t max_local_shadow_lights = 8;
};

struct ShadowCascade final {
    float near_distance = 0.0F;
    float far_distance = 0.0F;
};

struct LocalShadowAssignment final {
    std::uint32_t light_index = 0;
    std::uint16_t shadow_slot = 0;
};

struct ShadowPlan final {
    std::vector<ShadowCascade> cascades;
    std::vector<LocalShadowAssignment> local_lights;
    std::uint32_t skipped_local_lights = 0;
};

enum class ShadowStatus : std::uint8_t { ok, invalid_config };

// CPU-side shadow budget/split planner. Does not fit cascade frusta, allocate
// depth images, build shadow maps, or issue Vulkan rendering work.
class ShadowPlanner final {
public:
    [[nodiscard]] ShadowStatus build(const ShadowConfig& config,
                                     const std::vector<Light>& lights,
                                     ShadowPlan& output) const;
};

} // namespace lsg::renderer
