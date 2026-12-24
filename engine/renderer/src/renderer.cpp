#include "lsg/renderer/renderer.hpp"

#include <vulkan/vulkan.h>

namespace lsg::renderer {

bool renderer_module_available() noexcept {
    return VK_HEADER_VERSION >= 1;
}

} // namespace lsg::renderer
