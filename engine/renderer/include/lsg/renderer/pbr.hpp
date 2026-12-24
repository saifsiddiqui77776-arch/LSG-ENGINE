#pragma once

#include "lsg/renderer/rhi.hpp"
#include "lsg/renderer/texture.hpp"
#include <string>

namespace lsg::renderer {

enum class PBRMaterialType { Standard, Skybox };

struct PBRMaterial {
    std::string albedo_texture;
    std::string normal_map_texture;
    std::string roughness_texture;
    std::string metallic_texture;
    float albedo_factor = 1.0f;
    float roughness = 1.0f;
    float metallic = 0.0f;
    float metallic_factor = 1.0f;
    bool is_physical = true;
    PBRMaterialType type = PBRMaterialType::Standard;
};

class PBRMaterialManager final {
public:
    PBRMaterialManager() = default;
    ~PBRMaterialManager() = default;

    PBRMaterial* create_pbr_material(const PBRMaterial& desc);
    PBRMaterial* get_pbr_material(const std::string& name) const;
    void release_pbr_material(PBRMaterial* mat);

private:
    std::vector<PBRMaterial> pbr_materials_;
    std::unordered_map<std::string, size_t> pbr_material_index_;
};

} // namespace lsg::renderer