#include "DebugInputProbe.h"

#include <jni.h>

#include <array>
#include <mutex>

#include "AndroidInput.h"

namespace {
std::mutex SnapshotMutex;
std::array<jlong, 72> Snapshot{};
}  // namespace

void ResetDebugInput() {
    std::lock_guard Lock(SnapshotMutex);
    Snapshot = {};
}

void RecordDebugGesture(const FGestureEvent& Event) {
    std::lock_guard Lock(SnapshotMutex);
    ++Snapshot[24 + static_cast<std::size_t>(Event.Type) * 4 +
               static_cast<std::size_t>(Event.Phase)];
}

void RecordDebugDevice(const FDeviceEvent& Event) {
    std::lock_guard Lock(SnapshotMutex);
    ++Snapshot[56 + static_cast<std::size_t>(Event.Kind)];
    Snapshot[21] = static_cast<jlong>(Event.Kind);
    Snapshot[22] = Event.Code;
    Snapshot[23] = static_cast<jlong>(Event.Value * 1000);
    if (Event.Kind == EInputKind::Text) {
        Snapshot[16] = static_cast<jlong>(Event.Text.size());
        Snapshot[17] = Event.SelectionStart;
        Snapshot[18] = Event.SelectionEnd;
        Snapshot[19] = Event.CompositionStart;
        Snapshot[20] = Event.CompositionEnd;
    }
}

void PublishDebugInput(const FAndroidInput& Input, const FPlatformWindow& Window, int Fps) {
    std::lock_guard Lock(SnapshotMutex);
    ++Snapshot[0];
    Snapshot[1] = static_cast<jlong>(Input.RawCount);
    Snapshot[2] = static_cast<jlong>(Input.ActiveTouches.Count);
    Snapshot[3] = static_cast<jlong>(Input.PacketCount);
    Snapshot[4] = static_cast<jlong>(Input.StaleCount);
    Snapshot[5] = static_cast<jlong>(Input.PlatformEventCount);
    Snapshot[6] = Window.Width;
    Snapshot[7] = Window.Height;
    Snapshot[8] = static_cast<jlong>(Window.SurfaceGeneration);
    Snapshot[9] = Fps;
    Snapshot[10] = Window.CanRender() ? 1 : 0;
    Snapshot[11] = Input.EditorBottom;
    Snapshot[12] = Input.MemoryLevel;
    Snapshot[13] = Input.ThermalLevel;
    Snapshot[14] = static_cast<jlong>(Input.Mapping.Value("MOVE X") * 1000);
    Snapshot[15] = static_cast<jlong>(Input.Mapping.Value("ACCEPT"));
}

extern "C" JNIEXPORT jlongArray JNICALL Java_com_lsg_engine_DebugInputProbe_snapshot(JNIEnv* Env,
                                                                                  jobject) {
    std::array<jlong, 72> Copy;
    {
        std::lock_guard Lock(SnapshotMutex);
        Copy = Snapshot;
    }
    jlongArray Result = Env->NewLongArray(static_cast<jsize>(Copy.size()));
    if (Result != nullptr)
        Env->SetLongArrayRegion(Result, 0, static_cast<jsize>(Copy.size()), Copy.data());
    return Result;
}
