// X87.h -- the few x87 instructions the original terrain code relies on for transcendental results (fsin, fpatan, fyl2x/f2xm1/fscale as used
// by the CRT pow at and by the inline log2 sequences).
#ifndef SWG_SHARED_TERRAIN_X87_H
#define SWG_SHARED_TERRAIN_X87_H

#include <cmath>

namespace swg { namespace terrain { namespace x87 {

#if defined(_MSC_VER) && defined(_M_IX86)
inline double fsin(double a) { double r; __asm { fld a
                                                 fsin
                                                 fstp r } return r; }
// atan2(y, x): the original loads y, then x, then fpatan
inline double fpatan(double y, double x) { double r; __asm { fld y
                                                             fld x
                                                             fpatan
                                                             fstp r } return r; }
// ln(v) = fldln2; fld v; fyl2x  (st1 * log2(st0) with st1 = ln 2)
inline double ln(double v) { double r; __asm { fldln2
                                               fld v
                                               fyl2x
                                               fstp r } return r; }
// CRT pow(base, exponent) for finite base > 0
inline double powPositive(double base, double exponent)
{
    double r;
    __asm {
        fld base
        fld exponent
        fxch st(1)
        fyl2x                 ; st0 = exponent * log2(base)  (fyl2x computes st1 * log2(st0))
        fld st(0)
        frndint
        fsubr st(1), st(0)
        fxch st(1)
        fchs
        f2xm1
        fld1
        faddp st(1), st(0)
        fscale
        fstp st(1)
        fstp r
    }
    return r;
}

// ---- helpers that keep intermediate results in the 80 bit x87 registers exactly where the original does (the transcendental instructions
// ignore the precision control: their results carry a 64 bit mantissa until the next fadd/fmul/fdiv/store rounds them) ----
// ln(a) / ln(b): `fldln2; fld a; fyl2x; fldln2; fld b; fyl2x; fdivrp`  (bias exponent)
inline double lnRatio(double a, double b)
{
    double r;
    __asm {
        fldln2
        fld b
        fyl2x
        fldln2
        fld a
        fyl2x
        fdivrp st(1), st(0)
        fstp r
    }
    return r;
}
// float(ln(a) / c) with c a float: `fldln2; fld a; fyl2x; fdiv c; fstp dword`  (gain exponent)
inline float lnOverFloat(double a, float c)
{
    float r;
    __asm {
        fldln2
        fld a
        fyl2x
        fdiv c
        fstp r
    }
    return r;
}
// float(sin(a)): `fld a; fsin; fstp dword`
inline float fsinFloat(double a) { float r; __asm { fld a
                                                     fsin
                                                     fstp r } return r; }
// CRT pow(base, exponent) for base > 0; also returns float(result) taken from the 80 bit register (`fst dword` in the original)
inline double powPositiveWithFloat(double base, double exponent, float *asFloat)
{
    double r;
    float f;
    __asm {
        fld base
        fld exponent
        fxch st(1)
        fyl2x
        fld st(0)
        frndint
        fsubr st(1), st(0)
        fxch st(1)
        fchs
        f2xm1
        fld1
        faddp st(1), st(0)
        fscale
        fstp st(1)
        fst f
        fstp r
    }
    *asFloat = f;
    return r;
}
// atan2(y, x) * k + 0.5 as the direction filter computes it; k is a float, 0.5 the float constant
// the fmul / fadd round to the precision control, fpatan does not
inline double directionValue(double y, double x, float k)
{
    double r;
    const float half = 0.5f;
    __asm {
        fld y
        fld x
        fpatan
        fmul k
        fadd half
        fstp r
    }
    return r;
}
#else
inline double fsin(double a) { return std::sin(a); }
inline double fpatan(double y, double x) { return std::atan2(y, x); }
inline double ln(double v) { return std::log(v); }
inline double powPositive(double base, double exponent) { return std::pow(base, exponent); }
inline double lnRatio(double a, double b) { return std::log(a) / std::log(b); }
inline float lnOverFloat(double a, float c) { return static_cast<float>(std::log(a) / c); }
inline float fsinFloat(double a) { return static_cast<float>(std::sin(a)); }
inline double powPositiveWithFloat(double base, double exponent, float *asFloat) { const double r = std::pow(base, exponent); *asFloat = static_cast<float>(r); return r; }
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
