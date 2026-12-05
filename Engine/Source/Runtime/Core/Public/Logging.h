#pragma once

#include "CoreTypes.h"

enum class ELogVerbosity : uint8 { Fatal, Error, Warning, Display, Log, Verbose };

struct FLogCategory {
    const char* Name;
    ELogVerbosity MaxVerbosity;
};

extern FLogCategory LogCore;
extern FLogCategory LogTemp;

/** Optional extra receiver of every log line (used by tests and later the editor Output Log). */
using FLogSink = void (*)(const FLogCategory& Category, ELogVerbosity Level, const char* Message);

/** Installs a sink and returns the previous one (may be nullptr). */
FLogSink SetLogSink(FLogSink Sink);

void LogMessage(const FLogCategory& Category, ELogVerbosity Level, const char* Format, ...)
    LSG_PRINTF_FORMAT(3, 4);

#define LOG(Category, Level, ...)                                                   \
    do {                                                                            \
        if (::ELogVerbosity::Level <= (Category).MaxVerbosity) {                    \
            ::LogMessage((Category), ::ELogVerbosity::Level, __VA_ARGS__);          \
        }                                                                           \
    } while (0)
