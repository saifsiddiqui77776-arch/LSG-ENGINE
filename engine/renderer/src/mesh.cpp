#include "lsg/renderer/mesh.hpp"

#include <algorithm>
#include <limits>

namespace lsg::renderer {

void Mesh::add_vertex(const Vertex& v) { vertices_.push_back(v); }

void Mesh::add_index(std::uint32_t index) { indices_.push_back(index); }

void Mesh::compute_bounds() {
    if (vertices_.empty()) {
        bounds_ = {};
        return;
    }
    lsg::core::Vec3 min{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    lsg::core::Vec3 max{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (const auto& v : vertices_) {
        min.x = std::min(min.x, v.position.x);
        min.y = std::min(min.y, v.position.y);
        min.z = std::min(min.z, v.position.z);
        max.x = std::max(max.x, v.position.x);
        max.y = std::max(max.y, v.position.y);
        max.z = std::max(max.z, v.position.z);
    }
    bounds_.center = {(min.x + max.x) * 0.5F, (min.y + max.y) * 0.5F, (min.z + max.z) * 0.5F};
    bounds_.half_extent = {(max.x - min.x) * 0.5F, (max.y - min.y) * 0.5F, (max.z - min.z) * 0.5F};
}

} // namespace lsg::renderer
