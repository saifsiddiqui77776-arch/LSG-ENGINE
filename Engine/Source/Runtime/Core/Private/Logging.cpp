#include "Logging.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>

#if defined(__ANDROID__)
#include <android/log.h>
#endif

FLogCategory LogCore{"LogCore", ELogVerbosity::Log};
FLogCategory LogTemp{"LogTemp", ELogVerbosity::Log};

namespace {

std::atomic<FLogSink> GLogSink{nullptr};

[[maybe_unused]] const char* VerbosityName(ELogVerbosity Level) {
    switch (Level) {
        case ELogVerbosity::Fatal: return "Fatal";
        case ELogVerbosity::Error: return "Error";
        case ELogVerbosity::Warning: return "Warning";
        case ELogVerbosity::Display: return "Display";
        case ELogVerbosity::Log: return "Log";
        case ELogVerbosity::Verbose: return "Verbose";
    }
    return "Unknown";
}

}  // namespace

FLogSink SetLogSink(FLogSink Sink) {
    return GLogSink.exchange(Sink);
}

void LogMessage(const FLogCategory& Category, ELogVerbosity Level, const char* Format, ...) {
    char Buffer[1024];
    va_list Args;
    va_start(Args, Format);
    std::vsnprintf(Buffer, sizeof(Buffer), Format, Args);
    va_end(Args);

#if defined(__ANDROID__)
    int Priority = ANDROID_LOG_INFO;
    switch (Level) {
        case ELogVerbosity::Fatal: Priority = ANDROID_LOG_FATAL; break;
        case ELogVerbosity::Error: Priority = ANDROID_LOG_ERROR; break;
        case ELogVerbosity::Warning: Priority = ANDROID_LOG_WARN; break;
        case ELogVerbosity::Display: Priority = ANDROID_LOG_INFO; break;
        case ELogVerbosity::Log: Priority = ANDROID_LOG_DEBUG; break;
        case ELogVerbosity::Verbose: Priority = ANDROID_LOG_VERBOSE; break;
    }
    __android_log_print(Priority, Category.Name, "%s", Buffer);
#else
    std::fprintf(stderr, "[%s] %s: %s\n", Category.Name, VerbosityName(Level), Buffer);
#endif

    if (FLogSink Sink = GLogSink.load()) {
        Sink(Category, Level, Buffer);
    }
}
