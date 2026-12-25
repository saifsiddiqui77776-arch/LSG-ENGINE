#include "lsg/renderer/scalability.hpp"

#include <algorithm>
#include <cmath>

namespace lsg::renderer {

std::uint32_t select_lod(const std::vector<LodLevel>& levels,
                         float projected_screen_radius) noexcept {
    if (levels.empty() || !std::isfinite(projected_screen_radius)) return 0;
    for (const auto& level : levels) {
        if (projected_screen_radius >= level.minimum_screen_radius) return level.mesh_index;
    }
    return levels.back().mesh_index;
}

bool update_occlusion_state(OcclusionState& state, bool occluded,
                            std::uint8_t required_frames) noexcept {
    required_frames = std::max<std::uint8_t>(1, required_frames);
    if (!occluded) {
        state.consecutive_occluded_frames = 0;
        state.visible = true;
    } else if (state.consecutive_occluded_frames < required_frames) {
        ++state.consecutive_occluded_frames;
        if (state.consecutive_occluded_frames >= required_frames) state.visible = false;
    }
    return state.visible;
}

DynamicResolutionController::DynamicResolutionController(DynamicResolutionConfig config) noexcept {
    if (configure(config) != DynamicResolutionStatus::ok) {
        config_ = {};
        scale_ = config_.maximum_scale;
    }
}

DynamicResolutionStatus DynamicResolutionController::configure(
    DynamicResolutionConfig config) noexcept {
    if (!std::isfinite(config.target_frame_time_ms) || config.target_frame_time_ms <= 0.0F ||
        !std::isfinite(config.minimum_scale) || !std::isfinite(config.maximum_scale) ||
        config.minimum_scale <= 0.0F || config.maximum_scale > 1.0F ||
        config.minimum_scale > config.maximum_scale || !std::isfinite(config.step) ||
        config.step <= 0.0F || !std::isfinite(config.hysteresis_ms) ||
        config.hysteresis_ms < 0.0F || config.samples_per_decision == 0) {
        return DynamicResolutionStatus::invalid_config;
    }
    config_ = config;
    scale_ = std::clamp(scale_, config_.minimum_scale, config_.maximum_scale);
    reset();
    return DynamicResolutionStatus::ok;
}

DynamicResolutionStatus DynamicResolutionController::add_frame_time(float gpu_frame_time_ms) noexcept {
    if (!std::isfinite(gpu_frame_time_ms) || gpu_frame_time_ms <= 0.0F) {
        return DynamicResolutionStatus::invalid_sample;
    }
    sample_sum_ += gpu_frame_time_ms;
    ++sample_count_;
    if (sample_count_ < config_.samples_per_decision) return DynamicResolutionStatus::ok;

    const float average = sample_sum_ / static_cast<float>(sample_count_);
    if (average > config_.target_frame_time_ms + config_.hysteresis_ms) {
        scale_ = std::max(config_.minimum_scale, scale_ - config_.step);
    } else if (average < config_.target_frame_time_ms - config_.hysteresis_ms) {
        scale_ = std::min(config_.maximum_scale, scale_ + config_.step);
    }
    reset();
    return DynamicResolutionStatus::ok;
}

void DynamicResolutionController::reset() noexcept {
    sample_sum_ = 0.0F;
    sample_count_ = 0;
}

ScalabilityPreset scalability_preset(ScalabilityLevel level) noexcept {
    switch (level) {
    case ScalabilityLevel::low: return {512, 1, 0, 0, 0, 0.70F, 1};
    case ScalabilityLevel::medium: return {1024, 2, 2, 1, 1, 0.85F, 2};
    case ScalabilityLevel::high: return {2048, 4, 8, 2, 2, 1.00F, 2};
    }
    return {};
}

} // namespace lsg::renderer
