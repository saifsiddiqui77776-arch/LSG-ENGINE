#pragma once

#include "lsg/core/math.hpp"

#include <cstdint>
#include <string>

namespace lsg::renderer {

enum class ProjectionType : std::uint8_t { perspective, orthographic };

struct Camera final {
    std::string name;
    ProjectionType projection = ProjectionType::perspective;
    float field_of_view_deg = 60.0F;
    float aspect_ratio = 16.0F / 9.0F;
    float near_plane = 0.1F;
    float far_plane = 1000.0F;
    float ortho_width = 10.0F;
    float ortho_height = 10.0F;

    // World-space camera transform (position + rotation).
    lsg::core::Vec3 position{0.0F, 0.0F, 0.0F};
    lsg::core::Vec3 forward{0.0F, 0.0F, -1.0F};
    lsg::core::Vec3 up{0.0F, 1.0F, 0.0F};
    lsg::core::Vec3 right{1.0F, 0.0F, 0.0F};

    [[nodiscard]] lsg::core::Mat4 view_matrix() const noexcept;
    [[nodiscard]] lsg::core::Mat4 projection_matrix() const noexcept;
    [[nodiscard]] lsg::core::Mat4 view_projection_matrix() const noexcept;

    void set_position(lsg::core::Vec3 pos) noexcept { position = pos; }
    void set_look_at(lsg::core::Vec3 target) noexcept;
    void set_aspect(float aspect) noexcept { aspect_ratio = aspect; }
};

} // namespace lsg::renderer
