#include "lsg/platform/platform.hpp"

#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/log.h>

namespace lsg::platform {

static_assert(sizeof(ANativeWindow_Buffer) > 0);

} // namespace lsg::platform
