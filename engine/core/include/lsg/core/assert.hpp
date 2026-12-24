#pragma once

#include <string_view>

namespace lsg::core {

using AssertHandler = void (*)(std::string_view expression,
                               std::string_view message,
                               std::string_view file,
                               int line) noexcept;

void set_assert_handler(AssertHandler handler) noexcept;
[[noreturn]] void assertion_failed(std::string_view expression,
                                   std::string_view message,
                                   std::string_view file,
                                   int line) noexcept;

} // namespace lsg::core

#define LSG_ASSERT(condition)                                                     \
    do {                                                                          \
        if (!(condition)) {                                                       \
            ::lsg::core::assertion_failed(#condition, {}, __FILE__, __LINE__);    \
        }                                                                         \
    } while (false)

#define LSG_ASSERT_MSG(condition, message)                                        \
    do {                                                                          \
        if (!(condition)) {                                                       \
            ::lsg::core::assertion_failed(#condition, message, __FILE__,         \
                                          __LINE__);                              \
        }                                                                         \
    } while (false)
