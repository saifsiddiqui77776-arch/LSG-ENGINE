#include "lsg/renderer/render_graph.hpp"

#include <algorithm>
#include <limits>
#include <new>

namespace lsg::renderer {

GraphResourceId RenderGraph::add_resource(GraphResourceDesc desc) {
    if (desc.name.empty() || resources_.size() >= invalid_graph_resource) return invalid_graph_resource;
    resources_.push_back(std::move(desc));
    return static_cast<GraphResourceId>(resources_.size() - 1);
}

GraphPassId RenderGraph::add_pass(std::string name, std::vector<GraphUse> uses) {
    if (name.empty() || passes_.size() >= invalid_graph_pass) return invalid_graph_pass;
    passes_.push_back({std::move(name), std::move(uses), {}});
    return static_cast<GraphPassId>(passes_.size() - 1);
}

GraphStatus RenderGraph::depends_on(GraphPassId pass, GraphPassId prerequisite) {
    if (pass >= passes_.size() || prerequisite >= passes_.size() || pass == prerequisite)
        return GraphStatus::invalid_argument;
    auto& deps = passes_[pass].dependencies;
    if (std::find(deps.begin(), deps.end(), prerequisite) == deps.end()) deps.push_back(prerequisite);
    return GraphStatus::ok;
}

GraphStatus RenderGraph::compile(CompiledGraph& output) const {
    output = {};
    const std::size_t count = passes_.size();
    std::vector<std::uint32_t> indegree(count, 0);
    std::vector<std::vector<GraphPassId>> outgoing(count);
    for (GraphPassId i = 0; i < count; ++i) {
        for (auto dep : passes_[i].dependencies) {
            if (dep >= count) return GraphStatus::invalid_argument;
            ++indegree[i];
            outgoing[dep].push_back(i);
        }
    }
    std::vector<GraphPassId> order;
    order.reserve(count);
    std::vector<GraphPassId> ready;
    for (GraphPassId i = 0; i < count; ++i) if (indegree[i] == 0) ready.push_back(i);
    while (!ready.empty()) {
        const auto pass = ready.front();
        ready.erase(ready.begin());
        order.push_back(pass);
        for (auto next : outgoing[pass]) if (--indegree[next] == 0) ready.push_back(next);
    }
    if (order.size() != count) return GraphStatus::cycle;

    std::vector<bool> initialized(resources_.size(), false);
    std::vector<GraphResourceState> states;
    states.reserve(resources_.size());
    for (std::size_t i = 0; i < resources_.size(); ++i) {
        initialized[i] = resources_[i].imported || resources_[i].initial_state != GraphResourceState::undefined;
        states.push_back(resources_[i].initial_state);
    }
    std::vector<bool> listed(resources_.size(), false);
    output.passes.reserve(count);
    for (auto pass_id : order) {
        CompiledPass compiled{};
        compiled.id = pass_id;
        std::vector<bool> seen(resources_.size(), false);
        for (const auto& use : passes_[pass_id].uses) {
            if (use.resource >= resources_.size()) { output = {}; return GraphStatus::invalid_resource; }
            if (seen[use.resource]) { output = {}; return GraphStatus::invalid_argument; }
            seen[use.resource] = true;
            const bool reads = use.access != GraphAccess::write;
            const bool writes = use.access != GraphAccess::read;
            if (reads && !initialized[use.resource]) { output = {}; return GraphStatus::read_before_write; }
            const auto before = states[use.resource];
            if (before != use.state) compiled.transitions.push_back({use.resource, before, use.state});
            states[use.resource] = use.state;
            if (writes) initialized[use.resource] = true;
            if (!listed[use.resource]) {
                listed[use.resource] = true;
                output.resources_by_first_use.push_back(use.resource);
            }
        }
        output.passes.push_back(std::move(compiled));
    }
    return GraphStatus::ok;
}

void RenderGraph::clear() noexcept { resources_.clear(); passes_.clear(); }

bool ClusterGrid::configure(ClusterGridConfig config) {
    if (config.tiles_x == 0 || config.tiles_y == 0 || config.depth_slices == 0 ||
        config.max_lights_per_cluster == 0) return false;
    const std::size_t x = config.tiles_x, y = config.tiles_y, z = config.depth_slices;
    if (x > std::numeric_limits<std::size_t>::max() / y || x * y > std::numeric_limits<std::size_t>::max() / z)
        return false;
    try { clusters_.assign(x * y * z, {}); }
    catch (const std::bad_alloc&) { return false; }
    config_ = config;
    return true;
}

std::size_t ClusterGrid::index(std::uint16_t x, std::uint16_t y, std::uint16_t z) const noexcept {
    return (static_cast<std::size_t>(z) * config_.tiles_y + y) * config_.tiles_x + x;
}

ClusterBuildResult ClusterGrid::build(const std::vector<ClusterLightBounds>& lights) {
    for (auto& item : clusters_) item.light_ids.clear();
    ClusterBuildResult result{};
    for (const auto& light : lights) {
        if (light.min_x > light.max_x || light.min_y > light.max_y || light.min_z > light.max_z ||
            light.max_x >= config_.tiles_x || light.max_y >= config_.tiles_y || light.max_z >= config_.depth_slices)
            continue;
        for (std::uint32_t z = light.min_z; z <= light.max_z; ++z) {
            for (std::uint32_t y = light.min_y; y <= light.max_y; ++y) {
                for (std::uint32_t x = light.min_x; x <= light.max_x; ++x) {
                    auto& ids = clusters_[index(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y), static_cast<std::uint16_t>(z))].light_ids;
                    if (ids.size() >= config_.max_lights_per_cluster) { ++result.overflow_assignments; continue; }
                    ids.push_back(light.light_id);
                    ++result.assigned_lights;
                }
            }
        }
    }
    return result;
}

const Cluster* ClusterGrid::cluster(std::uint16_t x, std::uint16_t y, std::uint16_t z) const noexcept {
    if (x >= config_.tiles_x || y >= config_.tiles_y || z >= config_.depth_slices) return nullptr;
    return &clusters_[index(x, y, z)];
}

} // namespace lsg::renderer
