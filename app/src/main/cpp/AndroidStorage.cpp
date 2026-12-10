#include "AndroidStorage.h"

#include <jni.h>

#include <mutex>
#include <string>
#include <utility>

#include "AndroidDeviceBridge.h"
#include "PlatformText.h"

namespace {

std::mutex QueueMutex;
std::vector<FAndroidStorageEvent> Queue;
constexpr std::size_t QueueLimit = 64;

std::string ToUtf8(JNIEnv* Env, jstring Text) {
    if (Text == nullptr) return {};
    const jsize Length = Env->GetStringLength(Text);
    const jchar* Chars = Env->GetStringChars(Text, nullptr);
    if (Chars == nullptr) return {};
    std::u16string Snapshot;
    Snapshot.reserve(static_cast<std::size_t>(Length));
    for (jsize Index = 0; Index < Length; ++Index)
        Snapshot.push_back(static_cast<char16_t>(Chars[Index]));
    Env->ReleaseStringChars(Text, Chars);
    return PlatformTextToUtf8(Snapshot);
}

}  // namespace

extern "C" JNIEXPORT void JNICALL Java_com_lsg_engine_MainActivity_nativeStorageResult(
    JNIEnv* Env, jobject, jint Id, jint Kind, jboolean Ok, jstring Uri, jstring Name, jstring Path,
    jlong Bytes, jstring Error) {
    if (Kind < 0 || Kind > static_cast<int>(EAndroidStorageKind::Tree)) return;
    FAndroidStorageEvent Event;
    Event.RequestId = Id;
    Event.Kind = static_cast<EAndroidStorageKind>(Kind);
    Event.bOk = Ok == JNI_TRUE;
    Event.Uri = ToUtf8(Env, Uri);
    Event.Name = ToUtf8(Env, Name);
    Event.Path = ToUtf8(Env, Path);
    Event.Error = ToUtf8(Env, Error);
    Event.Bytes = static_cast<std::int64_t>(Bytes);
    {
        std::lock_guard Lock(QueueMutex);
        if (Queue.size() == QueueLimit) Queue.erase(Queue.begin());
        Queue.push_back(std::move(Event));
    }
    WakeAndroidDeviceLooper();
}

std::vector<FAndroidStorageEvent> DrainAndroidStorageEvents() {
    std::lock_guard Lock(QueueMutex);
    std::vector<FAndroidStorageEvent> Result;
    std::swap(Result, Queue);
    return Result;
}
