#include "lsg/runtime/runtime.hpp"

#include "lsg/core/core.hpp"

namespace lsg::runtime {

bool runtime_module_available() noexcept {
    return !lsg::core::engine_name().empty();
}

} // namespace lsg::runtime
