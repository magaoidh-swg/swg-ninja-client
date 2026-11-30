// x87 precision-control model
// X87Precision.h
//
// Lives in sharedFoundation next to FloatingPointUnit so that sharedRandom can use it; src/shared/math/X87Precision.h forwards here.
// The retail client runs with the x87 precision control at 24 bits (FloatingPointUnit::install sets (cw & 0xf0ff) | 0x3f and
// re-applies it every frame), and the original clientGraphics code is x87 code whose intermediate results stay in 80-bit registers: every add,
// subtract, multiply and divide is rounded to the precision selected by the control word, loads of ints (fild) and floats are exact, and only the
// final fstp rounds to a float.  X87::Rounder models exactly that for code written with double arithmetic: `r(a * b)` rounds the double result to
// 24 bits when the control word says so and leaves it alone otherwise (53-bit, the project-wide test convention).  For float operands one double
// operation followed by a round to float is exactly the correctly rounded float operation (double rounding is innocuous for + - * / and
// operands of at most 24 bits), so the model is bit exact for the original sequences.
// PROJECT DECISION: the reconstruction runs at the precision the retail client runs at.  FloatingPointUnit::install selects 24
// bits; ClientMain opts the hardware application in (FloatingPointUnit::setHardwareApplyEnabled) and the per-frame FloatingPointUnit::update
// re-applies it.  Library code never forces a precision itself: Rounder only OBSERVES the control word, so every function is bit exact
// against the original at PC_24 (the retail setting) and at PC_53 (the setting of unit tests that call no FloatingPointUnit::install).
// Rounder reads the word once per function; a function that constructs it per call pays one fnstcw.
// Transcendental instructions (fptan) are not affected by the precision control and are executed by the instruction itself (inline asm).
#ifndef SWG_SHARED_MATH_X87PRECISION_H
#define SWG_SHARED_MATH_X87PRECISION_H

#include <float.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace X87
{
    // The x87 control word of the executing thread (fnstcw): bits 8-9 are the precision control (00 = 24 bit, 10 = 53 bit, 11 = 64 bit).
    // One instruction instead of the CRT's _controlfp_s (which also reads and merges the SSE control register and is a full call chain):
    // Rounder is constructed in hot paths such as Vector::normalize (project decision, see below).
    // Not inlined on purpose: MSVC compiles a function containing __asm without optimisation, and inlining this one would do that to every caller.
#if defined(_M_IX86)
    __declspec(noinline)
#endif
    inline unsigned short controlWord()
    {
#if defined(_M_IX86)
        unsigned short cw = 0;
        __asm { fnstcw cw }
        return cw;
#else
        unsigned int cw = 0;
        _controlfp_s(&cw, 0, 0);
        return (cw & _MCW_PC) == _PC_24 ? 0x007f : 0x027f;
#endif
    }

    inline bool precision24() { return (controlWord() & 0x0300) == 0x0000; }

    // ---- rounding a double to the 24 bit mantissa of PC_24 -------------------------------------------------------------------------------------
    //
    // round24Float: a cast to float and back.  Exactly the x87 result for every value in the normal float range (1.18e-38 <= |v| <= 3.4e38) -- round to
    // nearest even at 24 bits -- and the model Rounder uses: the operands of the hot paths (Vector::normalize, the Plane / Transform / Quaternion
    // chains) are floats and their intermediates stay in that range.  Outside it the x87 keeps its extended exponent range (24 bit mantissa, 15 bit
    // exponent) where the cast overflows to infinity or denormalises.
    inline double round24Float(double v) { return static_cast<double>(static_cast<float>(v)); }

    // round24: the same rounding with the extended exponent range, for expressions over arbitrary doubles (X87::Ext: PolySolver, whose operands are not
    // floats).  Inside the float range it is the cast; a value in 1e-60 .. 1.18e-38 or 3.4e38 .. 1e60 is scaled by an exact power of two into the float
    // range, rounded there and scaled back; zero, infinity and NaN are returned unchanged.  the values beyond 1e+-60 are reached after all (the
    // contacts of Contact3d at the time -REAL_MAX square coordinates of 1e37): their mantissa is rounded through frexp / ldexp (round24Wide), which the
    // earlier version left unrounded.  The result is assigned first and fixed afterwards because MSVC otherwise merges the two paths through a stack
    // slot, which doubles the cost of every operation.
    inline double round24Wide(double v)
    {
        int exponent = 0;
        const double mantissa = std::frexp(v, &exponent);                                    // 0.5 <= |mantissa| < 1: inside the float range
        return std::ldexp(static_cast<double>(static_cast<float>(mantissa)), exponent);      // 24-bit round to nearest even, then the exponent back
    }
    inline double round24(double v)
    {
        double r = static_cast<double>(static_cast<float>(v));
        const double a = v < 0.0 ? -v : v;
        if (!(a >= 1.1754943508222875e-38 && a <= 3.4e38))
        {
            if (a < 1.1754943508222875e-38)
                r = a >= 1e-60 ? static_cast<double>(static_cast<float>(v * 1.6069380442589903e+60)) * 6.223015277861142e-61   // 2^200, 2^-200
                               : (a > 0.0 ? round24Wide(v) : v);
            else
                r = a <= 1e60 ? static_cast<double>(static_cast<float>(v * 6.223015277861142e-61)) * 1.6069380442589903e+60
                              : (a <= 1.7976931348623157e+308 ? round24Wide(v) : v);                                  // infinity and NaN unchanged
        }
        return r;
    }

    // ---- single rounding to 24 bits for operands WIDER than 24 bits --------------------------------------------------------------------------------
    //
    // round24(a op b) is the x87 PC_24 result only when the exact result of `a op b` survives the double operation unrounded or the double rounding
    // is innocuous -- true for + - * / sqrt of operands of at most 24 bits (floats, earlier PC_24 results, small ints).  With a wider operand -- an
    // fild of an int with more than 24 significant bits (Random draws), an fld qword / fmul qword of a double (PolySolver's coefficients, 0.8,
    // 1/3) -- the 53 bit rounding now and then (about 2^-29 per operation) lands exactly on a 24 bit tie the exact result was not on, and rounding
    // that tie again goes the wrong way (e.g. 1396930451 * 5.3513922691345215f: 7475522560 instead of the x87's 7475523072).  These helpers obtain
    // the exact error of the double operation (error-free transformations, exact under SSE2 / fp:precise unless the error term under- or
    // overflows), round to odd at 53 bits and then to 24 bits: 53 >= 24 + 2, so that is the single correctly rounded result the x87 computes.
    namespace detail
    {
        // v = RN53(exact), `err` has the sign of exact - v (0: v is exact).  Round to odd: an inexact v with an even last bit moves one ulp
        // towards the exact value (the exact value lies strictly between v and that neighbour).
        inline double toOdd(double v, double err)
        {
            if (!(err > 0.0 || err < 0.0) || v == 0.0 || !(v - v == 0.0))   // exact, zero, infinite or NaN (a NaN error: out of range)
                return v;
            uint64_t bits;
            std::memcpy(&bits, &v, sizeof(bits));
            if ((bits & 1u) == 0u)
            {
                if ((err > 0.0) == (v > 0.0))
                    ++bits;
                else
                    --bits;
                std::memcpy(&v, &bits, sizeof(bits));
            }
            return v;
        }
        // exact a * b - p for p = RN53(a * b) (Dekker / Veltkamp split)
        inline double productError(double a, double b, double p)
        {
            const double ca = 134217729.0 * a, cb = 134217729.0 * b;   // 2^27 + 1
            const double ah = ca - (ca - a), al = a - ah;
            const double bh = cb - (cb - b), bl = b - bh;
            return (((ah * bh - p) + ah * bl) + al * bh) + al * bl;
        }
    }

    inline double add24(double a, double b)
    {
        const double s = a + b;
        const double bb = s - a;
        return round24(detail::toOdd(s, (a - (s - bb)) + (b - bb)));   // TwoSum error
    }
    inline double sub24(double a, double b) { return add24(a, -b); }
    inline double mul24(double a, double b)
    {
        const double p = a * b;
        if (!(p - p == 0.0))
            return round24(p);
        return round24(detail::toOdd(p, detail::productError(a, b, p)));
    }
    inline double div24(double a, double b)
    {
        const double q = a / b;
        if (q == 0.0 || !(q - q == 0.0))
            return round24(q);
        const double p = q * b;
        const double r = (a - p) - detail::productError(q, b, p);           // the exact remainder a - q*b (representable for a correctly rounded q)
        return round24(detail::toOdd(q, b > 0.0 ? r : -r));
    }
    inline double sqrt24(double a)
    {
        const double s = std::sqrt(a);
        if (!(s > 0.0) || !(s - s == 0.0))
            return round24(s);
        const double p = s * s;
        return round24(detail::toOdd(s, (a - p) - detail::productError(s, s, p)));
    }

    // An x87 register value: a double that rounds to the precision control after every + - * / (the flag is the Rounder's, copied from operand to
    // result).  Lets a function replay a machine-code expression with its association unchanged -- `q.e(a) * b + q.e(c) * d` rounds the two
    // products and the sum exactly as the fmul / fmul / faddp chain does -- instead of wrapping every operation in r(...).  At PC_24 every
    // operation is the single rounding of the exact result (add24 .. div24), so operands wider than 24 bits (PolySolver's doubles) are exact too.
    struct Ext
    {
        double v;
        bool   pc24;
        double round(double x) const { return pc24 ? round24(x) : x; }
        Ext   make(double x) const { Ext r = { round(x), pc24 }; return r; }
        Ext   add(double x, double y) const { Ext r = { pc24 ? add24(x, y) : x + y, pc24 }; return r; }
        Ext   sub(double x, double y) const { Ext r = { pc24 ? sub24(x, y) : x - y, pc24 }; return r; }
        Ext   mul(double x, double y) const { Ext r = { pc24 ? mul24(x, y) : x * y, pc24 }; return r; }
        Ext   div(double x, double y) const { Ext r = { pc24 ? div24(x, y) : x / y, pc24 }; return r; }
        float toFloat() const { return static_cast<float>(v); }          // fstp dword
        Ext   operator-() const { Ext r = { -v, pc24 }; return r; }       // fchs (exact)
    };
    inline Ext operator+(const Ext &a, const Ext &b) { return a.add(a.v, b.v); }
    inline Ext operator-(const Ext &a, const Ext &b) { return a.sub(a.v, b.v); }
    inline Ext operator*(const Ext &a, const Ext &b) { return a.mul(a.v, b.v); }
    inline Ext operator/(const Ext &a, const Ext &b) { return a.div(a.v, b.v); }
    inline Ext operator+(const Ext &a, double b) { return a.add(a.v, b); }
    inline Ext operator-(const Ext &a, double b) { return a.sub(a.v, b); }
    inline Ext operator*(const Ext &a, double b) { return a.mul(a.v, b); }
    inline Ext operator/(const Ext &a, double b) { return a.div(a.v, b); }
    inline Ext operator+(double a, const Ext &b) { return b.add(a, b.v); }
    inline Ext operator-(double a, const Ext &b) { return b.sub(a, b.v); }
    inline Ext operator*(double a, const Ext &b) { return b.mul(a, b.v); }
    inline Ext operator/(double a, const Ext &b) { return b.div(a, b.v); }
    inline bool operator<(const Ext &a, double b) { return a.v < b; }
    inline bool operator>(const Ext &a, double b) { return a.v > b; }
    inline bool operator<=(const Ext &a, double b) { return a.v <= b; }
    inline bool operator>=(const Ext &a, double b) { return a.v >= b; }
    inline bool operator<(const Ext &a, const Ext &b) { return a.v < b.v; }
    inline bool operator>(const Ext &a, const Ext &b) { return a.v > b.v; }
    inline bool operator<=(const Ext &a, const Ext &b) { return a.v <= b.v; }
    inline bool operator>=(const Ext &a, const Ext &b) { return a.v >= b.v; }
    inline float toFloat(const Ext &a) { return a.toFloat(); }

    struct Rounder
    {
        Rounder() : m_pc24(precision24()) {}
        double operator()(double v) const { return m_pc24 ? round24Float(v) : v; }
        // the same rounding with the x87's exponent range (round24): for float-sized operands whose results may leave the float range (the squares of
        // large components, their reciprocals); operator() overflows to infinity / denormalises there
        double full(double v) const { return m_pc24 ? round24(v) : v; }
        bool pc24() const { return m_pc24; }
        // an exact load (fld dword / fild) as an x87 register value
        Ext e(double v) const { Ext r = { v, m_pc24 }; return r; }
        Ext sqrt(const Ext &a) const { Ext r = { m_pc24 ? sqrt24(a.v) : std::sqrt(a.v), m_pc24 }; return r; }   // fsqrt rounds to the precision control
        // one multiply with an operand wider than 24 bits (fild of a 31 bit Random draw, fmul qword), rounded once like the x87 does;
        // operator() suffices when both operands have at most 24 bits
        double mul(double a, double b) const { return m_pc24 ? mul24(a, b) : a * b; }
        // ((a1*b1 + a2*b2) + a3*b3) with every multiply and add rounded, in the machine code's order (the usual fmul / faddp chain)
        double dot3(double a1, double b1, double a2, double b2, double a3, double b3) const
        {
            return (*this)((*this)((*this)(a1 * b1) + (*this)(a2 * b2)) + (*this)(a3 * b3));
        }
    private:
        bool m_pc24;
    };

    // The MSVC 6 CRT acos (_CIacos): acos(x) = fpatan(sqrt((1 + x) * (1 - x)), x).  The sum, difference, product and square root are
    // rounded to the precision control (so the result is a 24 bit accurate angle in the retail client), fpatan itself is not.  |x| > 1 and NaN
    // give the x87 indefinite NaN (the CRT's domain error handler returns it as well).
    inline double acos(const Rounder &q, double x)
    {
        if (!(x >= -1.0 && x <= 1.0))
            return std::numeric_limits<double>::quiet_NaN();
        if (x == 1.0)
            return 0.0;
        if (x == -1.0)
            return 3.14159265358979323846;
        return std::atan2(q(std::sqrt(q(q(1.0 + x) * q(1.0 - x)))), x);
    }

    // (float)fpatan(y, x) = atan2(y, x) as the original's `fld y; fld x; fpatan; fstp dword` (ST1 = y, ST0 = x): fpatan computes with the full 64 bit
    // mantissa whatever the precision control says, only the store rounds to a float.  The C library atan2 is a different approximation, so the
    // instruction itself is executed (inline assembly on x86; the C library elsewhere).  This is the one body of SkyMath::fpatan
    // (PlanetAppearance) and CombatActionMath::fpatanToFloat (FaceTargetAction::update).
#if defined(_M_IX86)
    __declspec(noinline) inline float fpatanToFloat(float y, float x)      // not inlined: see controlWord
    {
        float result;
        __asm {
            fld dword ptr [y]
            fld dword ptr [x]
            fpatan
            fstp dword ptr [result]
        }
        return result;
    }
#else
    inline float fpatanToFloat(float y, float x) { return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x))); }
#endif
}

#endif
