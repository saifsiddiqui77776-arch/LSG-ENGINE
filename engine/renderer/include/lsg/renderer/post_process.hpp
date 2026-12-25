#pragma once

#include <cstdint>
#include <vector>

namespace lsg::renderer {

enum class PostProcessPass : std::uint8_t { exposure, ssao, fog, bloom, antialiasing, tonemap };
enum class AntiAliasingMode : std::uint8_t { none, fxaa };

struct PostProcessSettings final {
    bool tonemap_enabled = true;
    float exposure = 1.0F;
    bool bloom_enabled = false;
    float bloom_threshold = 1.0F;
    float bloom_intensity = 0.1F;
    AntiAliasingMode antialiasing = AntiAliasingMode::none;
    bool ssao_enabled = false;
    float ssao_radius = 0.5F;
    float ssao_intensity = 1.0F;
    bool fog_enabled = false;
    float fog_density = 0.01F;
    float fog_height_falloff = 0.1F;
};

enum class PostProcessStatus : std::uint8_t { ok, invalid_settings };

// Builds an ordered CPU pass plan from validated settings. This does not
// allocate render targets, run post-process shaders, or submit GPU work.
class PostProcessPlanner final {
public:
    [[nodiscard]] PostProcessStatus build(const PostProcessSettings& settings,
                                          std::vector<PostProcessPass>& output) const;
};

} // namespace lsg::renderer
