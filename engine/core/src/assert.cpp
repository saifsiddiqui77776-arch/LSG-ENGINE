#include "lsg/core/assert.hpp"

#include "lsg/core/log.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>

namespace lsg::core {
namespace {
std::atomic<AssertHandler> g_handler{nullptr};
}

void set_assert_handler(AssertHandler handler) noexcept {
    g_handler.store(handler, std::memory_order_release);
}

[[noreturn]] void assertion_failed(std::string_view expression,
                                   std::string_view message,
                                   std::string_view file,
                                   int line) noexcept {
    if (const auto handler = g_handler.load(std::memory_order_acquire)) {
        handler(expression, message, file, line);
    }
    std::fprintf(stderr, "LSG assertion failed: %.*s (%.*s) at %.*s:%d\n",
                 static_cast<int>(expression.size()), expression.data(),
                 static_cast<int>(message.size()), message.data(),
                 static_cast<int>(file.size()), file.data(), line);
    std::abort();
}

} // namespace lsg::core
