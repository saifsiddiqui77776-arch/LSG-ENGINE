#include "lsg/renderer/material.hpp"
#include <algorithm>

namespace lsg::renderer {

Material* MaterialManager::create_material(const Material& desc) {
    if (material_index_.contains(desc.name)) {
        return nullptr;
    }
    materials_.push_back(desc);
    material_index_[desc.name] = materials_.size() - 1;
    return &materials_.back();
}

Material* MaterialManager::get_material(const std::string& name) const {
    auto it = material_index_.find(name);
    if (it == material_index_.end()) {
        return nullptr;
    }
    return &materials_[it->second];
}

void MaterialManager::release_material(Material* mat) {
    auto it = std::find_if(materials_.begin(), materials_.end(),
        [mat](const Material& m) { return &m == mat; });
    if (it == materials_.end()) {
        return;
    }
    size_t idx = static_cast<size_t>(it - materials_.begin());
    material_index_.erase(materials_[idx].name);
    materials_.erase(it);
}

} // namespace lsg::renderer