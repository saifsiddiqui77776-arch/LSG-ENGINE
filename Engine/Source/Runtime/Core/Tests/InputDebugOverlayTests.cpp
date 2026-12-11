#include <EGL/egl.h>
#include <gtest/gtest.h>

#include <array>

#include "InputDebugOverlay.h"

namespace {
struct FOffscreenContext {
    EGLDisplay Display = EGL_NO_DISPLAY;
    EGLSurface Surface = EGL_NO_SURFACE;
    EGLContext Context = EGL_NO_CONTEXT;

    bool Initialize() {
        Display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (Display == EGL_NO_DISPLAY || eglInitialize(Display, nullptr, nullptr) != EGL_TRUE)
            return false;
        if (eglBindAPI(EGL_OPENGL_ES_API) != EGL_TRUE) return false;
        const EGLint Attributes[] = {EGL_RENDERABLE_TYPE,
                                     EGL_OPENGL_ES3_BIT,
                                     EGL_SURFACE_TYPE,
                                     EGL_PBUFFER_BIT,
                                     EGL_RED_SIZE,
                                     8,
                                     EGL_GREEN_SIZE,
                                     8,
                                     EGL_BLUE_SIZE,
                                     8,
                                     EGL_NONE};
        EGLConfig Config = nullptr;
        EGLint Count = 0;
        if (eglChooseConfig(Display, Attributes, &Config, 1, &Count) != EGL_TRUE || Count != 1)
            return false;
        const EGLint Size[] = {EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE};
        Surface = eglCreatePbufferSurface(Display, Config, Size);
        const EGLint Version[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        Context = eglCreateContext(Display, Config, EGL_NO_CONTEXT, Version);
        return Surface != EGL_NO_SURFACE && Context != EGL_NO_CONTEXT &&
               eglMakeCurrent(Display, Surface, Surface, Context) == EGL_TRUE;
    }
    ~FOffscreenContext() {
        if (Display == EGL_NO_DISPLAY) return;
        eglMakeCurrent(Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (Context != EGL_NO_CONTEXT) eglDestroyContext(Display, Context);
        if (Surface != EGL_NO_SURFACE) eglDestroySurface(Display, Surface);
        eglTerminate(Display);
    }
};
std::array<unsigned char, 4> Pixel(int X, int Y) {
    std::array<unsigned char, 4> Result{};
    glReadPixels(X, 63 - Y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, Result.data());
    return Result;
}
void Clear() {
    glViewport(0, 0, 64, 64);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}
}  // namespace

TEST(InputDebugOverlayTests, AtlasGlyphsAndColoredRectanglesRenderWithTopLeftOrigin) {
    FOffscreenContext Context;
    ASSERT_TRUE(Context.Initialize());
    FInputDebugOverlay Overlay;
    FPlatformWindow Window;
    Window.SetMetrics(64, 64, 1, {});
    Clear();
    ASSERT_TRUE(Overlay.Begin(Window));
    Overlay.Rect(1, 1, 8, 6, 1, 0, 0);
    Overlay.Text("A", 20, 3, 2);
    Overlay.End();
    EXPECT_GT(Pixel(2, 2)[0], 240);
    EXPECT_EQ(Pixel(2, 2)[1], 0);
    EXPECT_EQ(Pixel(1, 8)[0], 0);
    // Original A has a transparent first pixel and a white second pixel.
    EXPECT_EQ(Pixel(20, 3)[0], 0);
    EXPECT_GT(Pixel(22, 3)[0], 240);
    EXPECT_GT(Pixel(22, 3)[1], 240);
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST(InputDebugOverlayTests, ResourceRecreationAndSafeAreaTextClipping) {
    FOffscreenContext Context;
    ASSERT_TRUE(Context.Initialize());
    FInputDebugOverlay Overlay;
    FPlatformWindow Window;
    Window.SetMetrics(64, 64, 1, {0, 0, 16, 0});
    Clear();
    ASSERT_TRUE(Overlay.Begin(Window));
    Overlay.Rect(-4, -4, 12, 12, 0, 1, 0);
    Overlay.Text("A", 44, 20, 2);  // Would cross the safe right edge: omitted.
    Overlay.End();
    EXPECT_GT(Pixel(0, 0)[1], 240);
    EXPECT_EQ(Pixel(46, 20)[0], 0);
    Overlay.Release();
    Clear();
    ASSERT_TRUE(Overlay.Begin(Window));
    Overlay.Rect(0, 0, 8, 8, 0, 0, 1);
    Overlay.End();
    EXPECT_GT(Pixel(0, 0)[2], 240);
    EXPECT_EQ(Pixel(0, 0)[1], 0);
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST(InputDebugOverlayTests, PerElementClipPreservesGlyphUvAndBatchOrder) {
    FOffscreenContext Context;
    ASSERT_TRUE(Context.Initialize());
    FInputDebugOverlay Overlay;
    FPlatformWindow Window;
    Window.SetMetrics(64, 64, 1, {});
    Clear();
    ASSERT_TRUE(Overlay.Begin(Window));
    Overlay.SetClip(4, 4, 8, 8);
    Overlay.Rect(0, 0, 20, 20, 1, 0, 0);
    Overlay.SetClip(22, 3, 4, 8);
    Overlay.Text("A", 20, 3, 2);
    Overlay.SetClip(40, 40, 8, 8);
    Overlay.Rect(32, 32, 24, 24, 0, 0, 1);
    Overlay.End();
    EXPECT_EQ(Pixel(3, 4)[0], 0);
    EXPECT_GT(Pixel(4, 4)[0], 240);
    EXPECT_EQ(Pixel(12, 4)[0], 0);
    EXPECT_EQ(Pixel(20, 3)[0], 0);
    EXPECT_GT(Pixel(22, 3)[0], 240);
    EXPECT_EQ(Pixel(26, 3)[0], 0);
    EXPECT_GT(Pixel(40, 40)[2], 240);
    EXPECT_EQ(Pixel(48, 40)[2], 0);
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}
