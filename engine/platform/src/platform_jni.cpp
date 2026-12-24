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
Java_com_lsg_engine_MainActivity_nativeLifecycle(JNIEnv*, jobject, jint state) {
    if (state >= 0 && state <= 2)
        lsg::platform::set_lifecycle_state(static_cast<lsg::platform::LifecycleState>(state));
}

extern "C" JNIEXPORT void JNICALL
Java_com_lsg_engine_MainActivity_nativeSurface(JNIEnv* env, jobject, jobject surface) {
    ANativeWindow* window = surface == nullptr ? nullptr : ANativeWindow_fromSurface(env, surface);
    lsg::platform::set_surface(window);
    if (window != nullptr) ANativeWindow_release(window);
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
