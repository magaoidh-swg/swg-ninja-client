// SpaceVisualsX87.h -- reconstruction support (no counterpart in the binary): the x87 sequence `fild r ; fmul float` as the retail client executes it at 24 bit
// precision control (Direct3D 9 leaves the FPU at PC_24, see src/shared/math/X87Precision.h).
//
// The integer is loaded exactly; the product of a 31 bit integer and a 24 bit float has up to 55 significant bits, so `float(double(r) * double(s))` rounds twice
// (to 53, then to 24 bits) and differs from the single x87 rounding when the first rounding lands exactly on a float midpoint.  multiplyIntByFloat rounds the
// exact product once: the double product p is corrected with its exact error (the integer is split into two halves whose products with s are exact in double,
// Fast2Sum gives the error of their sum), and a p that is a midpoint of two floats is resolved in the direction of the error.
// The result is the one the x87 instruction sequence gives at PC_24.
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_SPACEVISUALSX87_H
#define SWG_CLIENT_GAME_SPACEVISUALS_SPACEVISUALSX87_H

#include <cmath>
#include <cstdint>

namespace SpaceVisualsX87
{
    // fild r ; fmul s   (PC_24: the exact product rounded once to a 24 bit mantissa)
    inline float multiplyIntByFloat(int32_t r, float s)
    {
        const int32_t low = r % 65536;                                               // same sign as r, |low| < 2^16
        const double a = static_cast<double>(r - low) * static_cast<double>(s);    // <= 15 significant bits x 24: exact
        const double b = static_cast<double>(low) * static_cast<double>(s);        // <= 16 x 24 bits: exact
        const double p = a + b;
        // Fast2Sum (|a| >= |b| unless a == 0, where the sum is exact): the exact error of p
        const double error = (std::fabs(a) >= std::fabs(b)) ? (b - (p - a)) : (a - (p - b));
        float f = static_cast<float>(p);
        if (error != 0.0)
        {
            const double distance = p - static_cast<double>(f);
            if (distance != 0.0)
            {
                const float other = std::nextafter(f, distance > 0.0 ? HUGE_VALF : -HUGE_VALF);
                // p is the midpoint of f and other: the exact product lies on the side of the error
                if (std::fabs(static_cast<double>(other) - p) == std::fabs(distance) && ((error > 0.0) == (distance > 0.0)))
                    f = other;
            }
        }
        return f;
    }
}

#endif
