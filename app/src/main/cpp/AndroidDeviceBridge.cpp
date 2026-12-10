#include "AndroidDeviceBridge.h"

#include <jni.h>

#include <mutex>
#include <utility>

namespace {
std::mutex QueueMutex;
FAndroidDeviceBatch Queue;
constexpr std::size_t QueueLimit = 512;
}  // namespace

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
        for (jsize I = 0; I < Length && Event.Text.size() < 16384; ++I) {
            std::uint32_t C = Chars[I];
            if (C >= 0xd800 && C <= 0xdbff && I + 1 < Length && Chars[I + 1] >= 0xdc00 &&
                Chars[I + 1] <= 0xdfff) {
                C = 0x10000 + ((C - 0xd800) << 10) + (Chars[++I] - 0xdc00);
            } else if (C >= 0xd800 && C <= 0xdfff)
                C = 0xfffd;
            if (C < 0x80)
                Event.Text.push_back(static_cast<char>(C));
            else {
                if (C >= 0x10000) Event.Text.push_back(static_cast<char>(0xf0 | (C >> 18)));
                if (C >= 0x800)
                    Event.Text.push_back(static_cast<char>(
                        (C < 0x10000 ? 0xe0 : 0x80) | ((C >> 12) & (C < 0x10000 ? 0x0f : 0x3f))));
                Event.Text.push_back(static_cast<char>((C < 0x800 ? 0xc0 : 0x80) |
                                                       ((C >> 6) & (C < 0x800 ? 0x1f : 0x3f))));
                Event.Text.push_back(static_cast<char>(0x80 | (C & 0x3f)));
            }
        }
        Env->ReleaseStringChars(Text, Chars);
    }
    std::lock_guard Lock(QueueMutex);
    if (Queue.Events.size() == QueueLimit) {
        Queue.Events.clear();
        Queue.bOverflow = true;
    }
    Queue.Events.push_back(std::move(Event));
}

FAndroidDeviceBatch DrainAndroidDeviceEvents() {
    std::lock_guard Lock(QueueMutex);
    FAndroidDeviceBatch Result;
    std::swap(Result, Queue);
    return Result;
}
