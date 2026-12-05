#pragma once

#include "CoreTypes.h"

namespace LSG::Detail {
[[noreturn]] void AssertFailed(const char* Expr, const char* File, int Line);
bool EnsureFailed(const char* Expr, const char* File, int Line);
}  // namespace LSG::Detail

/** Number of ensure() failures so far (process lifetime). */
uint32 EnsureFailureCount();

/** Fatal check: logs and aborts when false. */
#define check(Expr)                                                         \
    do {                                                                    \
        if (LSG_UNLIKELY(!(Expr))) {                                        \
            ::LSG::Detail::AssertFailed(#Expr, __FILE__, __LINE__);         \
        }                                                                   \
    } while (0)

/** Non-fatal: evaluates to the condition; logs an error and counts when false. */
#define ensure(Expr) \
    (LSG_LIKELY(!!(Expr)) || ::LSG::Detail::EnsureFailed(#Expr, __FILE__, __LINE__))
