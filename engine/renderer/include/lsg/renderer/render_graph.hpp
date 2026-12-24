#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lsg::renderer {

using GraphResourceId = std::uint32_t;
using GraphPassId = std::uint32_t;
constexpr GraphResourceId invalid_graph_resource = UINT32_MAX;
constexpr GraphPassId invalid_graph_pass = UINT32_MAX;

enum class GraphAccess : std::uint8_t { read, write, read_write };
enum class GraphResourceState : std::uint8_t { undefined, shader_read, color_target, depth_target, transfer_source, transfer_destination };
enum class GraphStatus : std::uint8_t { ok, invalid_argument, invalid_resource, read_before_write, cycle, out_of_memory };

struct GraphResourceDesc final {
    std::string name;
    GraphResourceState initial_state = GraphResourceState::undefined;
    bool imported = false;
};

struct GraphUse final {
    GraphResourceId resource = invalid_graph_resource;
    GraphAccess access = GraphAccess::read;
    GraphResourceState state = GraphResourceState::shader_read;
};

struct GraphTransition final {
    GraphResourceId resource = invalid_graph_resource;
    GraphResourceState before = GraphResourceState::undefined;
    GraphResourceState after = GraphResourceState::undefined;
};

struct CompiledPass final {
    GraphPassId id = invalid_graph_pass;
    std::vector<GraphTransition> transitions;
};

struct CompiledGraph final {
    std::vector<CompiledPass> passes;
    std::vector<GraphResourceId> resources_by_first_use;
};

// Declarative dependency/state plan only. No Vulkan barriers, allocations,
// render targets, command recording, or execution callbacks are produced.
class RenderGraph final {
public:
    [[nodiscard]] GraphResourceId add_resource(GraphResourceDesc desc);
    [[nodiscard]] GraphPassId add_pass(std::string name, std::vector<GraphUse> uses);
    [[nodiscard]] GraphStatus depends_on(GraphPassId pass, GraphPassId prerequisite);
    [[nodiscard]] GraphStatus compile(CompiledGraph& output) const;
    void clear() noexcept;
private:
    struct Pass final { std::string name; std::vector<GraphUse> uses; std::vector<GraphPassId> dependencies; };
    std::vector<GraphResourceDesc> resources_;
    std::vector<Pass> passes_;
};

struct ClusterLightBounds final {
    std::uint16_t min_x = 0, max_x = 0;
    std::uint16_t min_y = 0, max_y = 0;
    std::uint16_t min_z = 0, max_z = 0;
    std::uint32_t light_id = 0;
};

struct ClusterGridConfig final {
    std::uint16_t tiles_x = 1, tiles_y = 1, depth_slices = 1;
    std::uint16_t max_lights_per_cluster = 64;
};

struct Cluster final { std::vector<std::uint32_t> light_ids; };
struct ClusterBuildResult final { std::size_t overflow_assignments = 0; std::size_t assigned_lights = 0; };

// CPU-side bounded cluster assignment from already-projected inclusive bounds.
// Projection, depth slicing, lighting, and GPU upload are intentionally separate.
class ClusterGrid final {
public:
    [[nodiscard]] bool configure(ClusterGridConfig config);
    [[nodiscard]] ClusterBuildResult build(const std::vector<ClusterLightBounds>& lights);
    [[nodiscard]] const Cluster* cluster(std::uint16_t x, std::uint16_t y,
                                         std::uint16_t z) const noexcept;
    [[nodiscard]] ClusterGridConfig config() const noexcept { return config_; }
private:
    [[nodiscard]] std::size_t index(std::uint16_t x, std::uint16_t y, std::uint16_t z) const noexcept;
    ClusterGridConfig config_{};
    std::vector<Cluster> clusters_;
};

} // namespace lsg::renderer
