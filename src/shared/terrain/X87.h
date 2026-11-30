// X87.h -- the few x87 instructions the original terrain code relies on for transcendental results (fsin, fpatan, fyl2x/f2xm1/fscale as used
// by the CRT pow and by the inline log2 sequences).
#ifndef SWG_SHARED_TERRAIN_X87_H
#define SWG_SHARED_TERRAIN_X87_H

#include <cmath>

#if defined(_MSC_VER) && defined(_M_X64)
#include "X87Instructions.h"
// TerrainX87_x64.asm: the last argument is the x87 control word to compute under
extern "C"
{
    double swg_terrain_x87_ln_ratio(double a, double b, unsigned controlWord);
    float swg_terrain_x87_ln_over_float(double a, float c, unsigned controlWord);
    double swg_terrain_x87_pow_positive_with_float(double base, double exponent, float *asFloat, unsigned controlWord);
    double swg_terrain_x87_direction_value(double y, double x, float k, unsigned controlWord);
}
#endif

namespace swg { namespace terrain { namespace x87 {

#if defined(_MSC_VER) && defined(_M_X64)
// x64: the instructions above as ml64 routines (fsin, fpatan, ln, powPositive and fsinFloat are the plain idioms of X87Instructions.h; powPositive's
// `fld base; fld exponent; fxch st(1)` leaves the registers as X87Instructions' `fld exponent; fld base` does)
inline double fsin(double a) { return ::X87::Instr::fsin(a); }
inline double fpatan(double y, double x) { return ::X87::Instr::fpatan(y, x); }
inline double ln(double v) { return ::X87::Instr::ln(v); }
inline double powPositive(double base, double exponent) { return ::X87::Instr::powPositive(base, exponent); }
inline double lnRatio(double a, double b) { return swg_terrain_x87_ln_ratio(a, b, ::X87::controlWord()); }
inline float lnOverFloat(double a, float c) { return swg_terrain_x87_ln_over_float(a, c, ::X87::controlWord()); }
inline float fsinFloat(double a) { return ::X87::Instr::fsinToFloat(a); }
inline double powPositiveWithFloat(double base, double exponent, float *asFloat)
{
    return swg_terrain_x87_pow_positive_with_float(base, exponent, asFloat, ::X87::controlWord());
}
inline double directionValue(double y, double x, float k) { return swg_terrain_x87_direction_value(y, x, k, ::X87::controlWord()); }
#else
inline double fsin(double a) { return std::sin(a); }
inline double fpatan(double y, double x) { return std::atan2(y, x); }
inline double ln(double v) { return std::log(v); }
inline double powPositive(double base, double exponent) { return std::pow(base, exponent); }
inline double lnRatio(double a, double b) { return std::log(a) / std::log(b); }
inline float lnOverFloat(double a, float c) { return static_cast<float>(std::log(a) / c); }
inline float fsinFloat(double a) { return static_cast<float>(std::sin(a)); }
inline double powPositiveWithFloat(double base, double exponent, float *asFloat)
{
    const double r = std::pow(base, exponent);
    *asFloat = static_cast<float>(r);
    return r;
}
inline double directionValue(double y, double x, float k) { return std::atan2(y, x) * k + 0.5; }
#endif

// pow as the CRT routine behaves for the inputs the terrain code produces (values in [0, 1])
inline double pow(double base, double exponent)
{
    if (base > 0.0 && base < 1e300)
        return powPositive(base, exponent);
    if (base == 0.0)
        return exponent > 0.0 ? 0.0 : HUGE_VAL;
    return std::pow(base, exponent);
}
inline double powWithFloat(double base, double exponent, float *asFloat)
{
    if (base > 0.0 && base < 1e300)
        return powPositiveWithFloat(base, exponent, asFloat);
    const double r = pow(base, exponent);
    *asFloat = static_cast<float>(r);
    return r;
}

}}} // namespace swg::terrain::x87

#endif
