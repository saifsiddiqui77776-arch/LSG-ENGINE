#pragma once

#include "lsg/renderer/rhi.hpp"
#include "lsg/renderer/texture.hpp"
#include <string>

namespace lsg::renderer {

struct Material final {
    std::string name;
    std::string albedo_texture;
    std::string normal_map_texture;
    std::string roughness_texture;
    std::string metallic_texture;
    float albedo_factor = 1.0f;
    float roughness = 1.0f;
    float metallic = 0.0f;
    float metallic_factor = 1.0f;
    bool is_physical = true;
    // Additional properties could be added later (emissive, opacity, etc.)
};

class MaterialManager final {
public:
    MaterialManager() = default;
    ~MaterialManager() = default;

    Material* create_material(const Material& desc);
    Material* get_material(const std::string& name) const;
    void release_material(Material* mat);
private:
    std::vector<Material> materials_;
    std::unordered_map<std::string, size_t> material_index_;
};

} // namespace lsg::renderer