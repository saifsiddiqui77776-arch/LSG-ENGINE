#include "lsg/renderer/pbr.hpp"
#include <algorithm>

namespace lsg::renderer {

PBRMaterial* PBRMaterialManager::create_pbr_material(const PBRMaterial& desc) {
    if (pbr_material_index_.contains(desc.name)) {
        return nullptr;
    }
    pbr_materials_.push_back(desc);
    size_t idx = pbr_materials_.size() - 1;
    pbr_material_index_[desc.name] = idx;
    return &pbr_materials_[idx];
}

PBRMaterial* PBRMaterialManager::get_pbr_material(const std::string& name) const {
    auto it = pbr_material_index_.find(name);
    if (it == pbr_material_index_.end()) {
        return nullptr;
    }
    return &pbr_materials_[it->second];
}

void PBRMaterialManager::release_pbr_material(PBRMaterial* mat) {
    if (!mat) return;
    auto it = std::find_if(pbr_materials_.begin(), pbr_materials_.end(),
        [mat](const PBRMaterial& m) { return &m == mat; });
    if (it == pbr_materials_.end()) {
        return;
    }
    size_t idx = std::distance(pbr_materials_.begin(), it);
    pbr_material_index_.erase(pbr_materials_[idx].name);
    pbr_materials_.erase(it);
}

} // namespace lsg::renderer