#pragma once

#include <string_view>

namespace lsg::core {

enum class LogLevel {
    trace,
    info,
    warning,
    error,
};

using LogSink = void (*)(LogLevel level, std::string_view message, void* context) noexcept;

// Configuration is process-wide and intended to be set during startup.
void set_log_sink(LogSink sink, void* context = nullptr) noexcept;
void log_message(LogLevel level, std::string_view message) noexcept;

} // namespace lsg::core
