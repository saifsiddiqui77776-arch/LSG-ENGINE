#pragma once

#include "lsg/core/math.hpp"

#include <cstdint>
#include <vector>

namespace lsg::renderer {

struct LodLevel final {
    // Minimum projected screen-radius (pixels) for this level to be selected.
    float minimum_screen_radius = 0.0F;
    std::uint32_t mesh_index = 0;
};

// Levels must be supplied in descending minimum-screen-radius order. The last
// level is the fallback when an object is too small for all thresholds.
[[nodiscard]] std::uint32_t select_lod(const std::vector<LodLevel>& levels,
                                       float projected_screen_radius) noexcept;

struct OcclusionState final {
    std::uint8_t consecutive_occluded_frames = 0;
    bool visible = true;
};

// Consumes a result from an external conservative occlusion test. The engine
// does not create a depth pyramid or perform GPU occlusion queries here.
[[nodiscard]] bool update_occlusion_state(OcclusionState& state, bool occluded,
                                          std::uint8_t required_frames = 2) noexcept;

struct DynamicResolutionConfig final {
    float target_frame_time_ms = 16.67F;
    float minimum_scale = 0.60F;
    float maximum_scale = 1.0F;
    float step = 0.05F;
    float hysteresis_ms = 1.0F;
    std::uint8_t samples_per_decision = 8;
};

enum class DynamicResolutionStatus : std::uint8_t { ok, invalid_config, invalid_sample };

class DynamicResolutionController final {
public:
    explicit DynamicResolutionController(DynamicResolutionConfig config = {}) noexcept;
    [[nodiscard]] DynamicResolutionStatus configure(DynamicResolutionConfig config) noexcept;
    [[nodiscard]] DynamicResolutionStatus add_frame_time(float gpu_frame_time_ms) noexcept;
    [[nodiscard]] float scale() const noexcept { return scale_; }
    void reset() noexcept;
private:
    DynamicResolutionConfig config_{};
    float scale_ = 1.0F;
    float sample_sum_ = 0.0F;
    std::uint8_t sample_count_ = 0;
};

struct RendererStats final {
    float cpu_frame_time_ms = 0.0F;
    float gpu_frame_time_ms = 0.0F;
    std::uint32_t draw_calls = 0;
    std::uint32_t visible_meshes = 0;
    std::uint32_t culled_meshes = 0;
    std::uint64_t estimated_gpu_memory_bytes = 0;
    float render_scale = 1.0F;
};

enum class ScalabilityLevel : std::uint8_t { low, medium, high };

struct ScalabilityPreset final {
    std::uint16_t shadow_resolution = 0;
    std::uint8_t shadow_cascades = 0;
    std::uint8_t max_local_shadow_lights = 0;
    std::uint8_t bloom_quality = 0;
    std::uint8_t ssao_quality = 0;
    float render_scale = 1.0F;
    std::uint8_t max_frames_in_flight = 2;
};

[[nodiscard]] ScalabilityPreset scalability_preset(ScalabilityLevel level) noexcept;

} // namespace lsg::renderer
