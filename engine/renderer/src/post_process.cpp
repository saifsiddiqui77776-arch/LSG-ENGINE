#include "lsg/renderer/post_process.hpp"

#include <cmath>

namespace lsg::renderer {

PostProcessStatus PostProcessPlanner::build(const PostProcessSettings& settings,
                                             std::vector<PostProcessPass>& output) const {
    const auto finite = [](float value) { return std::isfinite(value); };
    if (!finite(settings.exposure) || settings.exposure < 0.0F ||
        !finite(settings.bloom_threshold) || settings.bloom_threshold < 0.0F ||
        !finite(settings.bloom_intensity) || settings.bloom_intensity < 0.0F ||
        !finite(settings.ssao_radius) || settings.ssao_radius <= 0.0F ||
        !finite(settings.ssao_intensity) || settings.ssao_intensity < 0.0F ||
        !finite(settings.fog_density) || settings.fog_density < 0.0F ||
        !finite(settings.fog_height_falloff) || settings.fog_height_falloff < 0.0F) {
        return PostProcessStatus::invalid_settings;
    }

    std::vector<PostProcessPass> plan;
    if (settings.exposure != 1.0F) plan.push_back(PostProcessPass::exposure);
    if (settings.ssao_enabled) plan.push_back(PostProcessPass::ssao);
    if (settings.fog_enabled) plan.push_back(PostProcessPass::fog);
    if (settings.bloom_enabled) plan.push_back(PostProcessPass::bloom);
    if (settings.antialiasing == AntiAliasingMode::fxaa) {
        plan.push_back(PostProcessPass::antialiasing);
    }
    if (settings.tonemap_enabled) plan.push_back(PostProcessPass::tonemap);
    output = std::move(plan);
    return PostProcessStatus::ok;
}

} // namespace lsg::renderer
