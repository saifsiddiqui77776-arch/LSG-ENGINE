#pragma once

#include "lsg/core/math.hpp"
#include "lsg/renderer/material.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace lsg::renderer {

struct Vertex final {
    lsg::core::Vec3 position{};
    lsg::core::Vec3 normal{0.0F, 0.0F, 1.0F};
    lsg::core::Vec2 uv{};
};

struct MeshBounds final {
    lsg::core::Vec3 center{};
    lsg::core::Vec3 half_extent{};
};

class Mesh final {
public:
    Mesh() = default;
    ~Mesh() = default;
    Mesh(const Mesh&) = default;
    Mesh& operator=(const Mesh&) = default;
    Mesh(Mesh&&) noexcept = default;
    Mesh& operator=(Mesh&&) noexcept = default;

    [[nodiscard]] const std::string& name() const noexcept { return name_; }
    void set_name(std::string name) noexcept { name_ = std::move(name); }

    [[nodiscard]] const std::vector<Vertex>& vertices() const noexcept { return vertices_; }
    [[nodiscard]] const std::vector<std::uint32_t>& indices() const noexcept { return indices_; }
    [[nodiscard]] const MeshBounds& bounds() const noexcept { return bounds_; }
    [[nodiscard]] Material* material() const noexcept { return material_; }
    void set_material(Material* mat) noexcept { material_ = mat; }

    void add_vertex(const Vertex& v);
    void add_index(std::uint32_t index);
    void compute_bounds();

private:
    std::string name_;
    std::vector<Vertex> vertices_;
    std::vector<std::uint32_t> indices_;
    MeshBounds bounds_{};
    Material* material_ = nullptr;
};

} // namespace lsg::renderer
