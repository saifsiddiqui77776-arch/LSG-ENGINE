#include "AndroidDeviceBridge.h"

#include <jni.h>

#include <mutex>
#include <utility>

#include "PlatformText.h"

namespace {
std::mutex QueueMutex;
FAndroidDeviceBatch Queue;
constexpr std::size_t QueueLimit = 512;
struct FLooperWake {
    ALooper* Handle = nullptr;
    ~FLooperWake() {
        if (Handle != nullptr) ALooper_release(Handle);
    }
} Wake;
}  // namespace

void SetAndroidDeviceLooper(ALooper* Looper) {
    std::lock_guard Lock(QueueMutex);
    if (Looper != nullptr) ALooper_acquire(Looper);
    if (Wake.Handle != nullptr) ALooper_release(Wake.Handle);
    Wake.Handle = Looper;
}

extern "C" JNIEXPORT void JNICALL Java_com_lsg_engine_MainActivity_nativeDeviceEvent(
    JNIEnv* Env, jobject, jint Kind, jint Device, jint Code, jfloat Value, jfloat X, jfloat Y,
    jstring Text, jint Start, jint End, jint ComposeStart, jint ComposeEnd) {
    if (Kind < 0 || Kind > static_cast<int>(EInputKind::Device)) return;
    FDeviceEvent Event;
    Event.Kind = static_cast<EInputKind>(Kind);
    Event.Device = Device;
    Event.Code = Code;
    Event.Value = Value;
    Event.X = X;
    Event.Y = Y;
    Event.SelectionStart = Start;
    Event.SelectionEnd = End;
    Event.CompositionStart = ComposeStart;
    Event.CompositionEnd = ComposeEnd;
    if (Text != nullptr) {
        // JNI modified UTF-8 cannot represent supplementary characters correctly.
        // Decode UTF-16 explicitly into standard UTF-8 for the runtime API.
        const jsize Length = Env->GetStringLength(Text);
        const jchar* Chars = Env->GetStringChars(Text, nullptr);
        if (Chars == nullptr) return;
        std::u16string Snapshot;
        Snapshot.reserve(static_cast<std::size_t>(Length));
        for (jsize I = 0; I < Length && I < 4096; ++I)
            Snapshot.push_back(static_cast<char16_t>(Chars[I]));
        Event.Text = PlatformTextToUtf8(Snapshot);
        Env->ReleaseStringChars(Text, Chars);
    }
    std::lock_guard Lock(QueueMutex);
    if (Queue.Events.size() == QueueLimit) {
        Queue.Events.clear();
        Queue.bOverflow = true;
    }
    Queue.Events.push_back(std::move(Event));
    if (Wake.Handle != nullptr) ALooper_wake(Wake.Handle);
}

FAndroidDeviceBatch DrainAndroidDeviceEvents() {
    std::lock_guard Lock(QueueMutex);
    FAndroidDeviceBatch Result;
    std::swap(Result, Queue);
    return Result;
}

void WakeAndroidDeviceLooper() {
    std::lock_guard Lock(QueueMutex);
    if (Wake.Handle != nullptr) ALooper_wake(Wake.Handle);
}
