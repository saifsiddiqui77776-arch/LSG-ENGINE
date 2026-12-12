#pragma once

#include "Geometry.h"
#include <cstdint>
#include <string>
#include <vector>

namespace LSG::Slate {
/** Original normalized vector strokes, rasterized with 4x coverage at 16/20/40 px. */
struct FSlateIcons {
    static constexpr unsigned AtlasSize = 256;
    static std::vector<std::string> Names();
    static FRect UV(const std::string& Name, unsigned Size = 20);
    static std::vector<std::uint8_t> Rasterize();
};
} // namespace LSG::Slate
