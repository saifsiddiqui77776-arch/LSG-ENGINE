#include "lsg/editor/editor.hpp"
#include "lsg/platform/platform.hpp"

#include <jni.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>

namespace lsg::platform {
void set_storage_directory(const char*) noexcept;
void set_lifecycle_state(LifecycleState) noexcept;
void set_surface(ANativeWindow*) noexcept;
void pointer_event(std::int32_t, std::int32_t, std::int32_t, float) noexcept;
void key_event(std::int32_t, bool) noexcept;
}

extern "C" JNIEXPORT void JNICALL
Java_com_lsg_engine_MainActivity_nativeSetStorageDirectory(JNIEnv* env, jobject, jstring path) {
    const char* chars = env->GetStringUTFChars(path, nullptr);
    if (chars == nullptr) return;
    lsg::platform::set_storage_directory(chars);
    env->ReleaseStringUTFChars(path, chars);
}

extern "C" JNIEXPORT void JNICALL
Java_com_lsg_engine_MainActivity_nativeSetDisplayDensity(JNIEnv*, jobject, jfloat density) {
    lsg::platform::set_display_density(static_cast<float>(density));
}

extern "C" JNIEXPORT void JNICALL
Java_com_lsg_engine_MainActivity_nativeLifecycle(JNIEnv*, jobject, jint state) {
    if (state < 0 || state > 2) return;
    lsg::editor::android_ui_set_lifecycle(state);
    lsg::platform::set_lifecycle_state(static_cast<lsg::platform::LifecycleState>(state));
}

extern "C" JNIEXPORT void JNICALL
Java_com_lsg_engine_MainActivity_nativeSurface(JNIEnv* env, jobject, jobject surface) {
    ANativeWindow* window = surface == nullptr ? nullptr : ANativeWindow_fromSurface(env, surface);
    if (window == nullptr) {
        // Join the render thread before releasing the native window so the
        // surface is never touched after surfaceDestroyed returns.
        lsg::editor::android_ui_detach_surface();
        lsg::platform::set_surface(nullptr);
        return;
    }
    lsg::platform::set_surface(window);
    lsg::editor::android_ui_attach_surface(window);
    ANativeWindow_release(window);
}

extern "C" JNIEXPORT void JNICALL
Java_com_lsg_engine_MainActivity_nativePointer(JNIEnv*, jobject, jint action, jint x, jint y,
                                                jfloat pressure) {
    lsg::platform::pointer_event(action, x, y, pressure);
}

extern "C" JNIEXPORT void JNICALL
Java_com_lsg_engine_MainActivity_nativeKey(JNIEnv*, jobject, jint key_code, jboolean down) {
    lsg::platform::key_event(key_code, down == JNI_TRUE);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_lsg_engine_MainActivity_nativeUiStatus(JNIEnv* env, jobject) {
    const char* status = lsg::editor::android_ui_status();
    return env->NewStringUTF(status != nullptr ? status : "");
}
