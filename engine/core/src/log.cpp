#include "lsg/core/log.hpp"

#include <atomic>
#include <cstdio>

#if defined(LSG_LOG_ANDROID)
#include <android/log.h>
#endif

namespace lsg::core {
namespace {

std::atomic<LogSink> g_sink{nullptr};
std::atomic<void*> g_context{nullptr};

#if !defined(LSG_LOG_ANDROID)
const char* level_name(LogLevel level) noexcept {
    switch (level) {
    case LogLevel::trace: return "TRACE";
    case LogLevel::info: return "INFO";
    case LogLevel::warning: return "WARN";
    case LogLevel::error: return "ERROR";
    }
    return "UNKNOWN";
}
#endif

} // namespace

void set_log_sink(LogSink sink, void* context) noexcept {
    g_context.store(context, std::memory_order_relaxed);
    g_sink.store(sink, std::memory_order_release);
}

void log_message(LogLevel level, std::string_view message) noexcept {
    if (const auto sink = g_sink.load(std::memory_order_acquire)) {
        sink(level, message, g_context.load(std::memory_order_relaxed));
        return;
    }
#if defined(LSG_LOG_ANDROID)
    int priority = ANDROID_LOG_INFO;
    switch (level) {
    case LogLevel::trace: priority = ANDROID_LOG_VERBOSE; break;
    case LogLevel::info: priority = ANDROID_LOG_INFO; break;
    case LogLevel::warning: priority = ANDROID_LOG_WARN; break;
    case LogLevel::error: priority = ANDROID_LOG_ERROR; break;
    }
    __android_log_print(priority, "LSG", "%.*s", static_cast<int>(message.size()), message.data());
#else
    std::fprintf(stderr, "[LSG][%s] %.*s\n", level_name(level),
                 static_cast<int>(message.size()), message.data());
#endif
}

} // namespace lsg::core
