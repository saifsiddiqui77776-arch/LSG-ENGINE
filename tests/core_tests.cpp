#include "lsg/core/core.hpp"
#include "lsg/runtime/runtime.hpp"

int main() {
    constexpr auto version = lsg::core::engine_version();
    if (version.major != 0 || version.minor != 1 || version.patch != 0) {
        return 1;
    }
    if (lsg::core::engine_name() != "LSG ENGINE") {
        return 2;
    }
    if (!lsg::runtime::runtime_module_available()) {
        return 3;
    }
    return 0;
}
