// LSG ENGINE - Android surface lifecycle, Vulkan 1.1 primary renderer, GLES3 fallback and Phase 5 input diagnostics.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/native_window.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

#include "AndroidDeviceBridge.h"
#include "AndroidInput.h"
#include "AndroidStorage.h"
#include "DebugInputProbe.h"
#include "Logging.h"
#include "NativeCrashHandler.h"
#include "VulkanCubeRenderer.h"
#include "GlesRHI.h"
#include "LitCubeScene.h"
#include "LiveShaderReload.h"
#include "Files/PlatformFile.h"
#include "ShaderAcceptance.h"
#include "SlateGalleryRenderer.h"

extern "C" {
#include <game-activity/native_app_glue/android_native_app_glue.c>
}

#define LSG_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "LSG", __VA_ARGS__)
#define LSG_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "LSG", __VA_ARGS__)

namespace {

using Clock = std::chrono::steady_clock;

enum class ERenderMode : uint8 { None, Vulkan, Gles };

#if !defined(NDEBUG)
constexpr bool kEnableVulkanValidation = true;
#else
constexpr bool kEnableVulkanValidation = false;
#endif

struct Engine {
    ~Engine();
    FPlatformWindow window;
    FAndroidInput input;
    FInputDebugOverlay overlay;
    FVulkanCubeApp vulkan;
    LString internalDataPath;
    ERenderMode renderMode = ERenderMode::None;
    bool bGlesDiagnostics = false;
    std::unique_ptr<FSlateGalleryRenderer> gallery;
    bool bForceGlesCube = false;
    bool bShaderAcceptance = false;
    bool bFailVulkan = false;
    uint64 capturedRevision = UINT64_MAX;
    TUniquePtr<IRHIDevice> glesDevice;
    TUniquePtr<IRHISwapchain> glesSwapchain;
    TUniquePtr<IRHICommandList> glesCommands;
    TUniquePtr<IRHIFence> glesFence;
    FLitCubeRenderer glesCube;
    FLiveShaderReload liveShaders;
    std::string shaderError;
    uint64 shaderRevision = UINT64_MAX;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    int fps = 0;
    int frames = 0;
    Clock::time_point start = Clock::now();
    Clock::time_point lastFps = start;
};

void termEgl(Engine& e) {
    e.capturedRevision = UINT64_MAX;
    e.input.Cancel();
    if (e.gallery) e.gallery->Cancel();
    if (e.gallery) e.gallery->Release();
    e.window.Detach();
    e.overlay.Release();
    if (e.glesDevice) e.glesDevice->WaitIdle();
    e.glesCube.Shutdown();
    e.glesCommands.reset();
    e.glesFence.reset();
    e.glesSwapchain.reset();
    e.glesDevice.reset();
    if (e.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(e.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (e.context != EGL_NO_CONTEXT) eglDestroyContext(e.display, e.context);
        if (e.surface != EGL_NO_SURFACE) eglDestroySurface(e.display, e.surface);
        eglTerminate(e.display);
    }
    e.display = EGL_NO_DISPLAY;
    e.surface = EGL_NO_SURFACE;
    e.context = EGL_NO_CONTEXT;
    if (e.renderMode == ERenderMode::Gles) {
        e.renderMode = ERenderMode::None;
    }
}

Engine::~Engine() {
    termEgl(*this);
    vulkan.Shutdown();
}

bool initEgl(Engine& e, ANativeWindow* window) {
    termEgl(e);
    e.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (e.display == EGL_NO_DISPLAY || !eglInitialize(e.display, nullptr, nullptr)) return false;

    const EGLint cfgAttr[] = {EGL_RENDERABLE_TYPE,
                              EGL_OPENGL_ES3_BIT,
                              EGL_SURFACE_TYPE,
                              EGL_WINDOW_BIT,
                              EGL_RED_SIZE,
                              8,
                              EGL_GREEN_SIZE,
                              8,
                              EGL_BLUE_SIZE,
                              8,
                              EGL_NONE};
    EGLConfig cfg = nullptr;
    EGLint num = 0;
    if (!eglChooseConfig(e.display, cfgAttr, &cfg, 1, &num) || num < 1) return false;

    e.surface = eglCreateWindowSurface(e.display, cfg, window, nullptr);
    const EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    e.context = eglCreateContext(e.display, cfg, EGL_NO_CONTEXT, ctxAttr);
    if (e.surface == EGL_NO_SURFACE || e.context == EGL_NO_CONTEXT) return false;
    if (!eglMakeCurrent(e.display, e.surface, e.surface, e.context)) return false;

    eglSwapInterval(e.display, 1);
    e.window.Attach(window);
    e.renderMode = ERenderMode::Gles;
    LSG_LOGI("GL renderer: %s | %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
             reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    if (!e.bGlesDiagnostics) {
        e.glesDevice = CreateGlesRHIDevice();
        if (!e.glesDevice) return false;
        e.glesDevice->LoadPipelineCache(FPlatformFile::CombinePaths(e.internalDataPath, "lsg_gles_program.cache"));
        EGLint width = 0, height = 0;
        eglQuerySurface(e.display, e.surface, EGL_WIDTH, &width);
        eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &height);
        FRHISwapchainDesc swapDesc;
        swapDesc.NativeWindowHandle = window;
        swapDesc.Width = static_cast<uint32>(width);
        swapDesc.Height = static_cast<uint32>(height);
        e.glesSwapchain = e.glesDevice->CreateSwapchain(swapDesc);
        e.glesCommands = e.glesDevice->CreateCommandList();
        e.glesFence = e.glesDevice->CreateFence(true);
        if (!e.glesSwapchain || !e.glesCommands || !e.glesFence ||
            !e.glesCube.Initialize(*e.glesDevice, e.glesSwapchain->GetFormat(),
                                  e.glesDevice->GetCapabilities().PreferredDepthFormat)) return false;
        LSG_LOGI("Renderer: GLES RHI cube (same scene and shader source as Vulkan)");
#if !defined(NDEBUG)
        e.liveShaders.Initialize(FPlatformFile::CombinePaths(e.internalDataPath, "shaders"));
#endif
    }
    return true;
}

bool hasActiveRenderSurface(const Engine& e) {
    return (e.renderMode == ERenderMode::Vulkan && e.vulkan.CanRender()) ||
           (e.renderMode == ERenderMode::Gles && e.surface != EGL_NO_SURFACE);
}

void updateMetrics(Engine& e, android_app* app) {
    int w = 0;
    int h = 0;
    if (e.renderMode == ERenderMode::Vulkan) {
        if (app->window != nullptr) {
            w = ANativeWindow_getWidth(app->window);
            h = ANativeWindow_getHeight(app->window);
        }
        if (w <= 0 || h <= 0) {
            w = static_cast<int>(e.vulkan.GetLogicalWidth());
            h = static_cast<int>(e.vulkan.GetLogicalHeight());
        }
    } else if (e.surface != EGL_NO_SURFACE) {
        EGLint ew = 0, eh = 0;
        eglQuerySurface(e.display, e.surface, EGL_WIDTH, &ew);
        eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &eh);
        w = static_cast<int>(ew);
        h = static_cast<int>(eh);
    }

    const int density = AConfiguration_getDensity(app->config);
    const float scale = density > 0 && density < ACONFIGURATION_DENSITY_ANY
                            ? static_cast<float>(density) / 160.0f
                            : 1.0f;
    FSafeInsets safe;
    for (const auto type :
         {GAMECOMMON_INSETS_TYPE_DISPLAY_CUTOUT, GAMECOMMON_INSETS_TYPE_SYSTEM_BARS,
          GAMECOMMON_INSETS_TYPE_MANDATORY_SYSTEM_GESTURES, GAMECOMMON_INSETS_TYPE_WATERFALL,
          GAMECOMMON_INSETS_TYPE_IME}) {
        ARect insets{};
        GameActivity_getWindowInsets(app->activity, type, &insets);
        safe.Left = std::max(safe.Left, insets.left);
        safe.Top = std::max(safe.Top, insets.top);
        safe.Right = std::max(safe.Right, insets.right);
        safe.Bottom = std::max(safe.Bottom, insets.bottom);
    }
    if (e.window.Width != w || e.window.Height != h || e.window.Density != scale) e.input.Cancel();
    e.window.SetMetrics(w, h, scale, safe);
}

void publishShaderStatus(Engine& e, android_app* app, const std::string& Error, uint64 Revision) {
    if (e.shaderError == Error && e.shaderRevision == Revision) return;
    e.shaderError = Error; e.shaderRevision = Revision;
    JNIEnv* Env = nullptr;
    if (app->activity->vm->AttachCurrentThread(&Env, nullptr) != JNI_OK) return;
    const auto Class = Env->GetObjectClass(app->activity->javaGameActivity);
    const auto Method = Env->GetMethodID(Class, "showShaderStatus", "(Ljava/lang/String;JLjava/lang/String;)V");
    // Compiler diagnostics are ASCII/UTF-8; NewStringUTF receives bounded text.
    const auto Text = Env->NewStringUTF(Error.substr(0, 4096).c_str());
    const auto Backend = Env->NewStringUTF(e.renderMode == ERenderMode::Vulkan ? "Vulkan" : "GLES");
    if (Method && Text && Backend) Env->CallVoidMethod(app->activity->javaGameActivity, Method, Text, static_cast<jlong>(Revision), Backend);
    if (Env->ExceptionCheck()) Env->ExceptionClear();
    if (Text) Env->DeleteLocalRef(Text);
    if (Backend) Env->DeleteLocalRef(Backend);
    Env->DeleteLocalRef(Class);
    app->activity->vm->DetachCurrentThread();
}

void renderFrame(Engine& e, android_app* app) {
    const int w = e.window.Width;
    const int h = e.window.Height;
    const float elapsed = std::chrono::duration<float>(Clock::now() - e.start).count();
    const float t = e.bShaderAcceptance ? 0.5f : elapsed;

    ++e.frames;
    const auto now = Clock::now();
    bool bLogSecond = false;
    if (now - e.lastFps >= std::chrono::seconds(1)) {
        e.fps = e.frames;
        e.frames = 0;
        e.lastFps = now;
        bLogSecond = true;
    }

    if (e.renderMode == ERenderMode::Vulkan) {
        if (!e.vulkan.RenderFrame(app->window, elapsed, e.fps, bLogSecond)) {
            LSG_LOGE("Vulkan frame failed; attempting GLES fallback");
            e.vulkan.Shutdown();
            e.renderMode = ERenderMode::None;
            if (app->window != nullptr && !initEgl(e, app->window)) termEgl(e);
        }
        if (e.bShaderAcceptance && e.renderMode == ERenderMode::Vulkan && e.capturedRevision != e.vulkan.GetShaderRevision()) {
            e.vulkan.CaptureShaderAcceptance(FPlatformFile::CombinePaths(e.internalDataPath, "shader-acceptance"));
            e.capturedRevision = e.vulkan.GetShaderRevision();
        }
        publishShaderStatus(e, app, e.vulkan.GetShaderError(), e.vulkan.GetShaderRevision());
        return;
    }

    if (e.glesDevice) {
        e.liveShaders.Tick(*e.glesDevice, e.glesCube, elapsed);
        if (e.bShaderAcceptance && e.capturedRevision != e.liveShaders.GetRevision()) {
            const auto Name = LString::Printf("GLES-%llu.rgba", static_cast<unsigned long long>(e.liveShaders.GetRevision()));
            WriteShaderAcceptanceImage(*e.glesDevice, e.glesCube,
                FPlatformFile::CombinePaths(FPlatformFile::CombinePaths(e.internalDataPath, "shader-acceptance"), Name));
            e.capturedRevision = e.liveShaders.GetRevision();
        }
        publishShaderStatus(e, app, e.liveShaders.GetError(), e.liveShaders.GetRevision());
        uint32 image = 0;
        auto status = e.glesSwapchain->AcquireNextImage(image);
        if (status == ERHISwapchainStatus::OutOfDate && w > 0 && h > 0 &&
            e.glesSwapchain->Resize(static_cast<uint32>(w), static_cast<uint32>(h)))
            status = e.glesSwapchain->AcquireNextImage(image);
        if (status != ERHISwapchainStatus::Ok || !e.glesFence->Wait()) {
            LSG_LOGE("GLES cube acquire/wait failed"); termEgl(e); return;
        }
        e.glesFence->Reset();
        if (!e.glesCommands->Begin() || !e.glesCube.RenderFrame(*e.glesDevice, *e.glesCommands,
                e.glesSwapchain->GetImage(image), EResourceState::Undefined, EResourceState::Present,
                w, h, w, h, ERHISurfaceTransform::Identity, t, 0, false) ||
            !e.glesCommands->End() || !e.glesDevice->Submit(e.glesCommands.get(), e.glesFence.get()) ||
            e.glesSwapchain->Present(image) != ERHISwapchainStatus::Ok) {
            LSG_LOGE("GLES cube frame failed"); termEgl(e); return;
        }
        if (bLogSecond) LSG_LOGI("GLES RHI FPS: %d (%dx%d), errors=%u", e.fps, w, h,
                               e.glesDevice->GetValidationErrorCount());
        return;
    }

    if (e.gallery) { e.gallery->Draw(e.window, e.fps, e.overlay, app); return; }

    glViewport(0, 0, w, h);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.05f + 0.05f * std::sin(t), 0.25f + 0.10f * std::sin(t * 0.7f),
                 0.60f + 0.20f * std::sin(t * 0.5f), 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    e.input.Draw(e.window, e.fps, e.overlay);

    if (!eglSwapBuffers(e.display, e.surface)) {
        LSG_LOGE("EGL swap failed: 0x%x", eglGetError());
        termEgl(e);
    }

    if (bLogSecond) {
        LSG_LOGI("FPS: %d (%dx%d)", e.fps, w, h);
    }
}

void syncWindowFocus(Engine& e, android_app* app, const char* reason) {
    // A recreated activity can already own focus before native startup observes
    // GAINED_FOCUS. Query this activity instead of assuming that resume means focus.
    if (app->activity == nullptr || app->activity->vm == nullptr) return;
    JNIEnv* env = nullptr;
    if (app->activity->vm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
        LSG_LOGE("Focus sync (%s): failed to attach native thread", reason);
        return;
    }
    const jclass activityClass = env->GetObjectClass(app->activity->javaGameActivity);
    const jmethodID method = activityClass != nullptr
                                ? env->GetMethodID(activityClass, "hasWindowFocus", "()Z")
                                : nullptr;
    bool bFocused = false;
    if (method != nullptr) {
        bFocused = env->CallBooleanMethod(app->activity->javaGameActivity, method) == JNI_TRUE;
    }
    if (env->ExceptionCheck() || method == nullptr) {
        env->ExceptionClear();
        LSG_LOGE("Focus sync (%s): hasWindowFocus query failed", reason);
    } else {
        const bool bWasFocused = e.window.bFocused;
        e.window.bFocused = bFocused;
        if (!bFocused) e.input.Cancel();
        LSG_LOGI("Focus sync (%s): activity=%p focused=%d->%d resumed=%d", reason,
                 app->activity, bWasFocused ? 1 : 0, bFocused ? 1 : 0,
                 e.window.bResumed ? 1 : 0);
    }
    if (activityClass != nullptr) env->DeleteLocalRef(activityClass);
    app->activity->vm->DetachCurrentThread();
}

void handleCmd(android_app* app, int32_t cmd) {
    auto* e = static_cast<Engine*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window != nullptr) {
                // EGL and Vulkan may not own the same native window concurrently.
                if (e->display != EGL_NO_DISPLAY) termEgl(*e);
                if (!e->bGlesDiagnostics && !e->bForceGlesCube && e->vulkan.OnWindowInitialized(app->window, e->internalDataPath,
                                                  kEnableVulkanValidation, e->bFailVulkan)) {
                    e->renderMode = ERenderMode::Vulkan;
                    e->window.Attach(app->window);
                } else {
                    if (e->bGlesDiagnostics) {
                        LSG_LOGI("Renderer: GLES (selected)");
                    } else if (e->bForceGlesCube) {
                        LSG_LOGI("Renderer: GLES cube (selected)");
                    } else {
                        LSG_LOGI("Vulkan unavailable; initializing GLES3 fallback");
                    }
                    e->vulkan.Shutdown();
                    if (!initEgl(*e, app->window)) {
                        LSG_LOGE("EGL init failed");
                        termEgl(*e);
                    }
                }
            }
            syncWindowFocus(*e, app, "INIT_WINDOW");
            break;
        case APP_CMD_TERM_WINDOW:
            if (e->renderMode == ERenderMode::Vulkan) {
                e->input.Cancel();
                e->window.Detach();
                e->vulkan.OnWindowTerminated();
            } else {
                termEgl(*e);
            }
            break;
        case APP_CMD_PAUSE:
            if (e->gallery) e->gallery->Cancel();
            e->window.bResumed = false;
            e->input.Cancel();
            LSG_LOGI("APP_CMD_PAUSE: activity=%p resumed=0 focused=%d", app->activity,
                     e->window.bFocused ? 1 : 0);
            break;
        case APP_CMD_RESUME:
            e->window.bResumed = true;
            LSG_LOGI("APP_CMD_RESUME: activity=%p resumed=1 focused=%d", app->activity,
                     e->window.bFocused ? 1 : 0);
            syncWindowFocus(*e, app, "RESUME");
            break;
        case APP_CMD_GAINED_FOCUS:
            e->window.bFocused = true;
            LSG_LOGI("APP_CMD_GAINED_FOCUS: activity=%p resumed=%d focused=1", app->activity,
                     e->window.bResumed ? 1 : 0);
            break;
        case APP_CMD_LOST_FOCUS:
            if (e->gallery) e->gallery->Cancel();
            e->window.bFocused = false;
            e->input.Cancel();
            LSG_LOGI("APP_CMD_LOST_FOCUS: activity=%p resumed=%d focused=0", app->activity,
                     e->window.bResumed ? 1 : 0);
            break;
        default:
            break;
    }
#if defined(LSG_INPUT_DEVICE_TESTS)
    // A pause makes the loop block in ALooper_pollOnce before the next publish;
    // expose the canceled state immediately so device tests can observe it.
    PublishDebugInput(e->input, e->window, e->fps);
#endif
}

}  // namespace

extern "C" void android_main(android_app* app) {
    Engine engine;
#if defined(LSG_INPUT_DEVICE_TESTS)
    ResetDebugInput();
#endif
    SetAndroidDeviceLooper(app->looper);
    JNIEnv* Env = nullptr;
    if (app->activity != nullptr && app->activity->vm != nullptr &&
        app->activity->vm->AttachCurrentThread(&Env, nullptr) == JNI_OK) {
        const jclass ActivityClass = Env->GetObjectClass(app->activity->javaGameActivity);
        const jmethodID Method = Env->GetMethodID(ActivityClass, "useGlesDiagnostics", "()Z");
        if (Method != nullptr)
            engine.bGlesDiagnostics = Env->CallBooleanMethod(app->activity->javaGameActivity, Method) == JNI_TRUE;
        const auto GalleryMethod = Env->GetMethodID(ActivityClass, "useSlateGallery", "()Z");
        const auto DesignerMethod = Env->GetMethodID(ActivityClass, "useUIDesigner", "()Z");
        const bool bDesigner = DesignerMethod && Env->CallBooleanMethod(app->activity->javaGameActivity, DesignerMethod) == JNI_TRUE;
        if (bDesigner || (GalleryMethod && Env->CallBooleanMethod(app->activity->javaGameActivity, GalleryMethod) == JNI_TRUE)) {
            const auto TestMethod = Env->GetMethodID(ActivityClass, "useDesignerAcceptance", "()Z");
            const bool bAcceptance = TestMethod && Env->CallBooleanMethod(app->activity->javaGameActivity, TestMethod) == JNI_TRUE;
            const auto Path = app->activity->internalDataPath ? std::string(app->activity->internalDataPath) + (bAcceptance ? "/ui/Acceptance.lui.json" : "/ui/Designer.lui.json") : std::string{};
            engine.gallery = std::make_unique<FSlateGalleryRenderer>(bDesigner, Path, bAcceptance);
        }
        const jmethodID CubeMethod = Env->GetMethodID(ActivityClass, "useGlesCube", "()Z");
        if (CubeMethod != nullptr)
            engine.bForceGlesCube = Env->CallBooleanMethod(app->activity->javaGameActivity, CubeMethod) == JNI_TRUE;
#if !defined(NDEBUG)
        const auto AcceptanceMethod = Env->GetMethodID(ActivityClass, "useShaderAcceptance", "()Z");
        if (AcceptanceMethod) engine.bShaderAcceptance = Env->CallBooleanMethod(app->activity->javaGameActivity, AcceptanceMethod) == JNI_TRUE;
        const auto FailMethod = Env->GetMethodID(ActivityClass, "failVulkanForAcceptance", "()Z");
        if (FailMethod) engine.bFailVulkan = Env->CallBooleanMethod(app->activity->javaGameActivity, FailMethod) == JNI_TRUE;
#endif
        if (Env->ExceptionCheck()) {
            Env->ExceptionClear();
            engine.bGlesDiagnostics = false;
        }
        Env->DeleteLocalRef(ActivityClass);
        app->activity->vm->DetachCurrentThread();
    }
    app->userData = &engine;
    app->onAppCmd = handleCmd;
    if (app->activity != nullptr && app->activity->internalDataPath != nullptr) {
        engine.internalDataPath = app->activity->internalDataPath;
        InstallNativeCrashHandler(app->activity->internalDataPath);
        ReportPreviousNativeCrash(app->activity->internalDataPath);
    }
    FAndroidInput::EnableAxes();
    android_app_set_motion_event_filter(app, [](const GameActivityMotionEvent* event) {
        return (event->source & AINPUT_SOURCE_TOUCHSCREEN) == AINPUT_SOURCE_TOUCHSCREEN ||
               (event->source & AINPUT_SOURCE_STYLUS) == AINPUT_SOURCE_STYLUS;
    });
    LSG_LOGI("android_main started");
    LOG(LogCore, Display, "LSGCore successfully linked with Android application");

    while (!app->destroyRequested) {
        for (;;) {
            const bool canRender =
                hasActiveRenderSurface(engine) && engine.window.bResumed && engine.window.bFocused;
            int events = 0;
            android_poll_source* source = nullptr;
            const int id = ALooper_pollOnce(canRender ? 0 : -1, nullptr, &events,
                                            reinterpret_cast<void**>(&source));
            if (id < 0) break;
            if (source != nullptr) source->process(app, source);
            if (app->destroyRequested) break;
        }

        const bool active =
            hasActiveRenderSurface(engine) && engine.window.bResumed && engine.window.bFocused;
        auto deviceBatch = DrainAndroidDeviceEvents();
        if (deviceBatch.bOverflow) { engine.input.Cancel(); if (engine.gallery) engine.gallery->Cancel(); }
        for (const auto& event : deviceBatch.Events) {
            if (active || event.Kind == EInputKind::Memory || event.Kind == EInputKind::Thermal ||
                event.Kind == EInputKind::Device)
            {
                engine.input.ProcessDevice(event);
                if (engine.gallery && active) engine.gallery->OnDevice(event);
            }
        }
        for (const auto& storage : DrainAndroidStorageEvents()) {
            LSG_LOGI("Storage id=%d kind=%d ok=%d bytes=%lld name=%s path=%s uri=%s error=%s",
                     storage.RequestId, static_cast<int>(storage.Kind), storage.bOk ? 1 : 0,
                     static_cast<long long>(storage.Bytes), storage.Name.c_str(),
                     storage.Path.c_str(), storage.Uri.c_str(), storage.Error.c_str());
        }
        if (!active) engine.input.Mapping.Cancel();
        if (active) updateMetrics(engine, app);
        android_input_buffer* ib = android_app_swap_input_buffers(app);
        if (ib != nullptr) {
            if (active && !app->destroyRequested)
                for (std::uint64_t i = 0; i < ib->motionEventsCount; ++i) {
                    engine.input.Process(ib->motionEvents[i], engine.window);
                    if (engine.gallery) engine.gallery->Motion(ib->motionEvents[i], engine.window);
                }
            android_app_clear_motion_events(ib);
            android_app_clear_key_events(ib);
        }

        if (!app->destroyRequested && engine.window.CanRender()) {
            engine.input.Tick();
            renderFrame(engine, app);
        }
#if defined(LSG_INPUT_DEVICE_TESTS)
        PublishDebugInput(engine.input, engine.window, engine.fps);
#endif
    }

    SetAndroidDeviceLooper(nullptr);
    LSG_LOGI("android_main finished");
}
