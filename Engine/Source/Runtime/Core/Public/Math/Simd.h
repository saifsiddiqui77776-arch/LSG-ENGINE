#pragma once

/**
 * Selects the SIMD path of the math library. NEON is used on arm64 (the real target);
 * everything else, including the host unit tests on x86, uses the scalar path.
 * Define LSG_FORCE_SCALAR_MATH to force the scalar path even on arm64.
 */
#if defined(__ARM_NEON) && defined(__aarch64__) && !defined(LSG_FORCE_SCALAR_MATH)
#define LSG_MATH_NEON 1
#include <arm_neon.h>
#else
#define LSG_MATH_NEON 0
#endif
