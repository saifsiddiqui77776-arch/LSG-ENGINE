#include "Assert.h"

#include <atomic>
#include <cstdlib>

#include "Logging.h"

namespace {
std::atomic<uint32> GEnsureFailures{0};
}

namespace LSG::Detail {

void AssertFailed(const char* Expr, const char* File, int Line) {
    LOG(LogCore, Fatal, "check failed: %s (%s:%d)", Expr, File, Line);
    std::abort();
}

bool EnsureFailed(const char* Expr, const char* File, int Line) {
    GEnsureFailures.fetch_add(1, std::memory_order_relaxed);
    LOG(LogCore, Error, "ensure failed: %s (%s:%d)", Expr, File, Line);
    return false;
}

}  // namespace LSG::Detail

uint32 EnsureFailureCount() {
    return GEnsureFailures.load(std::memory_order_relaxed);
}
