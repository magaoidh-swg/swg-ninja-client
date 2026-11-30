// MathCommon.h -- shared helpers for the sharedMath reconstruction.
#ifndef SWG_SHARED_MATH_COMMON_H
#define SWG_SHARED_MATH_COMMON_H

#include <cmath>
#include <cstdint>
#include <cstdarg>
#include <stdexcept>
#include <string>

#include "Fatal.h"

namespace SharedMath
{
    constexpr float PI            = 3.1415927f;
    constexpr float PI_TIMES_2    = PI + PI;      // static init ab59c0: fld PI; fadd st0,st0
    constexpr float PI_OVER_2     = 1.5707964f;
    // Radians per degree as the client builds it: the float PI times the float 1/180 (0.0055555557f), the exact product rounded once to a float.  That is one ulp
    // above the float nearest to pi / 180.  Only for code whose original reads this premultiplied factor: multiplying by PI and by 1/180 in two steps rounds differently.
    constexpr float PI_OVER_180   = 0.017453294f;
    constexpr float REAL_MAX      = 3.4028235e+38f;
    constexpr float NORMALIZE_THRESHOLD = 1.0e-5f;
    constexpr float ONE_OVER_RAND_MAX   = 4.656613e-10f; // 1 / 2^31 (the literal 4.656613e-10 of every Random::randomReal user)

    template <class T> constexpr T sqr(T v) { return v * v; }
    template <class T> constexpr T clamp(T lo, T v, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // Diagnostics: the former SharedMath::warning / SharedMath::fatal / FatalError adapter is retired.  sharedMath code calls the
    // reconstructed Fatal / Warning of sharedFoundation directly; tests observe fatals with
    // FoundationDebug::setThrowOnFatal(true) (FatalException) and warnings with FoundationDebug::getWarningCount().
}

#endif
