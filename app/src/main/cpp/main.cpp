// LSG ENGINE - Phase 2: EGL/GLES3 clear screen + FPS counter (7-segment, no shaders).
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>

#include "Logging.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

extern "C" {
#include <game-activity/native_app_glue/android_native_app_glue.c>
}

#define LSG_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "LSG", __VA_ARGS__)
#define LSG_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "LSG", __VA_ARGS__)

namespace {

using Clock = std::chrono::steady_clock;

struct Engine {
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    bool paused = false;
    int fps = 0;
    int frames = 0;
    Clock::time_point start = Clock::now();
    Clock::time_point lastFps = start;
};

void termEgl(Engine& e) {
    if (e.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(e.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (e.context != EGL_NO_CONTEXT) eglDestroyContext(e.display, e.context);
        if (e.surface != EGL_NO_SURFACE) eglDestroySurface(e.display, e.surface);
        eglTerminate(e.display);
    }
    e.display = EGL_NO_DISPLAY;
    e.surface = EGL_NO_SURFACE;
    e.context = EGL_NO_CONTEXT;
}

bool initEgl(Engine& e, ANativeWindow* window) {
    termEgl(e);
    e.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (e.display == EGL_NO_DISPLAY || !eglInitialize(e.display, nullptr, nullptr)) return false;

    const EGLint cfgAttr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                              EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLConfig cfg = nullptr;
    EGLint num = 0;
    if (!eglChooseConfig(e.display, cfgAttr, &cfg, 1, &num) || num < 1) return false;

    e.surface = eglCreateWindowSurface(e.display, cfg, window, nullptr);
    const EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    e.context = eglCreateContext(e.display, cfg, EGL_NO_CONTEXT, ctxAttr);
    if (e.surface == EGL_NO_SURFACE || e.context == EGL_NO_CONTEXT) return false;
    if (!eglMakeCurrent(e.display, e.surface, e.surface, e.context)) return false;

    eglSwapInterval(e.display, 1);
    LSG_LOGI("GL renderer: %s | %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
         reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    return true;
}

void fillRect(int x, int y, int w, int h, float c) {
    glScissor(x, y, w, h);
    glClearColor(c, c, c, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

// Segments: a=top b=upper-right c=lower-right d=bottom e=lower-left f=upper-left g=middle
void drawDigit(int d, int x, int y, int u) {
    constexpr std::uint8_t kSeg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const std::uint8_t m = kSeg[d];
    if (m & 0x01) fillRect(x, y + 8 * u, 5 * u, u, 1.0f);
    if (m & 0x02) fillRect(x + 4 * u, y + 4 * u, u, 5 * u, 1.0f);
    if (m & 0x04) fillRect(x + 4 * u, y, u, 5 * u, 1.0f);
    if (m & 0x08) fillRect(x, y, 5 * u, u, 1.0f);
    if (m & 0x10) fillRect(x, y, u, 5 * u, 1.0f);
    if (m & 0x20) fillRect(x, y + 4 * u, u, 5 * u, 1.0f);
    if (m & 0x40) fillRect(x, y + 4 * u, 5 * u, u, 1.0f);
}

void drawFps(int fps, int w, int h) {
    const int u = std::max(3, std::min(w, h) / 80);
    int digits[3];
    int count = 0;
    int v = std::min(fps, 999);
    do {
        digits[count++] = v % 10;
        v /= 10;
    } while (v > 0);

    const int x0 = 4 * u;
    const int y0 = 4 * u;
    fillRect(x0, y0, (count * 6 + 1) * u, 11 * u, 0.0f);
    for (int i = 0; i < count; ++i) {
        drawDigit(digits[count - 1 - i], x0 + u + i * 6 * u, y0 + u, u);
    }
}

void renderFrame(Engine& e) {
    EGLint w = 0, h = 0;
    eglQuerySurface(e.display, e.surface, EGL_WIDTH, &w);
    eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &h);
    glViewport(0, 0, w, h);

    const float t = std::chrono::duration<float>(Clock::now() - e.start).count();
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.05f + 0.05f * std::sin(t), 0.25f + 0.10f * std::sin(t * 0.7f),
                 0.60f + 0.20f * std::sin(t * 0.5f), 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glEnable(GL_SCISSOR_TEST);
    drawFps(e.fps, w, h);
    glDisable(GL_SCISSOR_TEST);

    eglSwapBuffers(e.display, e.surface);

    ++e.frames;
    const auto now = Clock::now();
    if (now - e.lastFps >= std::chrono::seconds(1)) {
        e.fps = e.frames;
        e.frames = 0;
        e.lastFps = now;
        LSG_LOGI("FPS: %d (%dx%d)", e.fps, w, h);
    }
}

void handleCmd(android_app* app, int32_t cmd) {
    auto* e = static_cast<Engine*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window != nullptr && !initEgl(*e, app->window)) {
                LSG_LOGE("EGL init failed");
                termEgl(*e);
            }
            break;
        case APP_CMD_TERM_WINDOW:
            termEgl(*e);
            break;
        case APP_CMD_PAUSE:
            e->paused = true;
            break;
        case APP_CMD_RESUME:
            e->paused = false;
            break;
        default:
            break;
    }
}

}  // namespace

extern "C" void android_main(android_app* app) {
    Engine engine;
    app->userData = &engine;
    app->onAppCmd = handleCmd;
    LSG_LOGI("android_main started");
    LOG(LogCore, Display, "LSGCore successfully linked with Android application");

    while (!app->destroyRequested) {
        for (;;) {
            const bool canRender = engine.surface != EGL_NO_SURFACE && !engine.paused;
            int events = 0;
            android_poll_source* source = nullptr;
            const int id = ALooper_pollOnce(canRender ? 0 : -1, nullptr, &events,
                                            reinterpret_cast<void**>(&source));
            if (id < 0) break;
            if (source != nullptr) source->process(app, source);
            if (app->destroyRequested) break;
        }

        android_input_buffer* ib = android_app_swap_input_buffers(app);
        if (ib != nullptr) {
            android_app_clear_motion_events(ib);
            android_app_clear_key_events(ib);
        }

        if (engine.surface != EGL_NO_SURFACE && !engine.paused) renderFrame(engine);
    }

    termEgl(engine);
    LSG_LOGI("android_main finished");
}
