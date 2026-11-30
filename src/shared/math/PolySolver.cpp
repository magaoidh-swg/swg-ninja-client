// PolySolver.cpp -- see PolySolver.h.  Statement order follows the original.  The code is x87
// double arithmetic: every operation rounds to the precision control (24 bit mantissa in the retail client), modelled by X87::Ext; the CRT helpers
// (pow, acos) keep the caller precision control (the helper only rewrites the rounding / exception bits) and are replayed with
// the real instructions.
#include "PolySolver.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace
{
    PolySolver::RefineStatistics s_stats = {0.0, 0.0, 0.0, 0.0};

    const double kThird = 0.3333333333333333;
    const double kPiThird = 1.0471975511965976;
    const double kTwoOver27 = 0.07407407407407407;

    // sqrt(-1) computed on the first call (fsqrt of -1.0 gives the x87 "real indefinite" QNaN)
    double indefinite()
    {
        const uint64_t bits = 0xfff8000000000000ull;
        double v;
        std::memcpy(&v, &bits, sizeof(v));
        return v;
    }

// pow(x, y) of the CRT for a positive normal x: y * log2(x) with fyl2x and 2^v by the sequence (f2xm1 + 1.0 is
// added at the 53 bit precision control, then fscale).  That rounding is what makes it differ from a correctly rounded pow in the last
// place, so the sequence is replayed with the same instructions; every other operand (zero, denormal, infinity, NaN, negative) is
// never passed here by cubeRoot.
#if defined(_MSC_VER) && defined(_M_IX86)
double powPositiveNormal(double x, double y)
{
    double r;
    __asm {
        fld   qword ptr [y]
        fld   qword ptr [x]
        fyl2x
        fld   st(0)
        frndint
        fsubr st(1), st
        fxch  st(1)
        fchs
        f2xm1
        fld1
        faddp st(1), st
        fscale
        fstp  st(1)
        fstp  qword ptr [r]
    }
    return r;
}
#else
double powPositiveNormal(double x, double y) { return std::pow(x, y); }
#endif
}   // namespace

// x > 0 -> pow(x, 1/3); x < 0 -> -pow(-x, 1/3); zero and NaN -> 0
double PolySolver::cubeRoot(double x)
{
    if (x > 0.0)
        return powPositiveNormal(x, kThird);
    if (x < 0.0)
        return -powPositiveNormal(-x, kThird);
    return 0.0;
}

// h = c1 / (2 c2); disc = h^2 - c0 / c2; roots sqrt(disc) - h and -sqrt(disc) - h.  Only an ordered "disc < 0" gives 0 roots.
int PolySolver::solveQuadratic(const double c[3], double roots[2])
{
    const X87::Rounder rd;
    const X87::Ext h = rd.e(c[1]) / (rd.e(c[2]) + c[2]);
    const X87::Ext disc = h * h - rd.e(c[0]) / c[2];
    if (disc < 0.0)
        return 0;
    const X87::Ext s = rd.sqrt(disc);
    roots[0] = (s - h).v;
    roots[1] = (-s - h).v;
    return 2;
}

// The three-real-root branch: th = acos(arg) / 3, R = 2 sqrt(-p), roots R cos(th), -R cos(th + pi/3), -R cos(th - pi/3).  The
// CRT acos is atan2(sqrt((1 + x)(1 - x)), x) (fpatan) for |x| < 1; for |x| == 1 (reachable when disc < 0 only through
// rounding) it loads 0 (fldz, x = +1) or the 64 bit pi (fldpi, x = -1) instead.  The transcendental results keep
// their 64 bit mantissa until the next multiplication rounds them, which only the x87 instructions reproduce.
#if defined(_MSC_VER) && defined(_M_IX86)
static void trigRootsX87(double arg, double p, double *rootsOut)
{
    const double third = kThird, pi3 = kPiThird;
    const int edge = (arg == 1.0) ? 1 : ((arg == -1.0) ? 2 : 0);
    __asm {
        mov   eax, rootsOut
        mov   ecx, edge
        cmp   ecx, 1
        je    acosPlusOne
        cmp   ecx, 2
        je    acosMinusOne
        fld   qword ptr [arg]
        fld1
        fadd  st, st(1)
        fld1
        fsub  st, st(2)
        fmulp st(1), st
        fsqrt
        fxch  st(1)
        fpatan
        jmp   haveAngle
    acosPlusOne:
        fldz
        jmp   haveAngle
    acosMinusOne:
        fldpi
    haveAngle:
        fmul  qword ptr [third]
        fld   qword ptr [p]
        fchs
        fsqrt
        fadd  st, st
        fld   st(1)
        fcos
        fmul  st, st(1)
        fstp  qword ptr [eax]
        fld   st(1)
        fadd  qword ptr [pi3]
        fcos
        fmul  st, st(1)
        fchs
        fstp  qword ptr [eax + 8]
        fxch  st(1)
        fsub  qword ptr [pi3]
        fcos
        fmul  st, st(1)
        fchs
        fstp  qword ptr [eax + 16]
        fstp  st(0)
    }
}
#endif

static void trigRoots(double arg, double p, double *roots)
{
#if defined(_MSC_VER) && defined(_M_IX86)
    if (std::fabs(arg) <= 1.0)
    {
        trigRootsX87(arg, p, roots);
        return;
    }
#endif
    const double th = std::acos(arg) * kThird;
    const double R = std::sqrt(-p) + std::sqrt(-p);
    roots[0] = std::cos(th) * R;
    roots[1] = -(std::cos(th + kPiThird) * R);
    roots[2] = -(std::cos(th - kPiThird) * R);
}

// depressed cubic t^3 + 3 p t + 2 q with b = c2/c3, p = (c1/c3 - b^2/3)/3, q = (2/27 b^3 - (c1/c3) b / 3 + c0/c3) / 2
int PolySolver::solveCubic(const double c[4], double roots[3])
{
    const X87::Rounder rd;
    const X87::Ext a = 1.0 / rd.e(c[3]);
    const X87::Ext b = a * c[2];
    const X87::Ext cc = a * c[1];
    const X87::Ext b2 = b * b;
    const X87::Ext p = (cc - b2 * kThird) * kThird;
    const X87::Ext M = (b2 * b) * kTwoOver27 - (cc * b) * kThird;
    const X87::Ext q = (M + a * c[0]) * 0.5;
    const X87::Ext p3 = p * p * p;
    const X87::Ext disc = p3 + q * q;
    int count;
    if (disc < 0.0)
    {
        trigRoots((-(q / rd.sqrt(-p3))).v, p.v, roots);
        count = 3;
    }
    else
    {
        const X87::Ext s = rd.sqrt(disc);
        const X87::Ext first = -rd.e(cubeRoot((s + q).v));
        roots[0] = (rd.e(cubeRoot((s - q).v)) + first).v;
        count = 1;
    }
    const X87::Ext shift = b * kThird;
    for (int i = 0; i < count; ++i)
        roots[i] = (rd.e(roots[i]) - shift).v;
    return count;
}

// ((x c3 + c2) x + c1) x + c0
double PolySolver::evaluateCubic(double x, const double c[4])
{
    const X87::Rounder rd;
    return (((rd.e(x) * c[3] + c[2]) * x + c[1]) * x + c[0]).v;
}

// ((2 c2) + 3 x) x + c1
double PolySolver::evaluateCubicDerivative(double x, const double c[4])
{
    const X87::Rounder rd;
    return (((rd.e(c[2]) + c[2]) + rd.e(x) * 3.0) * x + c[1]).v;
}

// damped Newton step; the residual maxima are kept in the statics (the stored value is the signed residual)
double PolySolver::refineCubicRoot(double x, const double c[4])
{
    const X87::Rounder rd;
    const double r0 = evaluateCubic(x, c);
    if (std::fabs(r0) > s_stats.cubicBefore)
        s_stats.cubicBefore = r0;
    const double d = evaluateCubicDerivative(x, c);
    if (d != 0.0)
        x = (rd.e(x) - (rd.e(evaluateCubic(x, c)) * 0.8) / d).v;
    const double r1 = evaluateCubic(x, c);
    if (std::fabs(r1) > s_stats.cubicAfter)
        s_stats.cubicAfter = r1;
    return x;
}

// (((x c4 + c3) x + c2) x + c1) x + c0
double PolySolver::evaluateQuartic(double x, const double c[5])
{
    const X87::Rounder rd;
    return ((((rd.e(x) * c[4] + c[3]) * x + c[2]) * x + c[1]) * x + c[0]).v;
}

// ((c2 + c2) + (c3 * 3 + (x c4) * 4) x) x + c1
double PolySolver::evaluateQuarticDerivative(double x, const double c[5])
{
    const X87::Rounder rd;
    return (((rd.e(c[2]) + c[2]) + (rd.e(c[3]) * 3.0 + (rd.e(x) * c[4]) * 4.0) * x) * x + c[1]).v;
}

double PolySolver::refineQuarticRoot(double x, const double c[5])
{
    const X87::Rounder rd;
    const double r0 = evaluateQuartic(x, c);
    if (std::fabs(r0) > s_stats.quarticBefore)
        s_stats.quarticBefore = r0;
    const double d = evaluateQuarticDerivative(x, c);
    if (d != 0.0)
        x = (rd.e(x) - (rd.e(evaluateQuartic(x, c)) * 0.8) / d).v;
    const double r1 = evaluateQuartic(x, c);
    if (std::fabs(r1) > s_stats.quarticAfter)
        s_stats.quarticAfter = r1;
    return x;
}

// Ferrari.  v8 = c3/c4, v18 = c2/c4, v20 = c1/c4, a0 = c0/c4 (names are the stack slots of the original).
int PolySolver::solveQuartic(const double c[5], double roots[4])
{
    const X87::Rounder rd;
    typedef X87::Ext E;
    const E A = 1.0 / rd.e(c[4]);
    const E v8 = A * c[3];
    const E v18 = A * c[2];
    E v20 = A * c[1];
    const E a0 = A * c[0];

    // resolvent cubic y^3 - v18 y^2 + (v20 v8 - 4 a0) y + ((v18 a0 4 - v20^2) - a0 v8^2) = 0 (monic: the cubic solver sees c3 = 1.0)
    const E v38 = 4.0 * a0;
    double k[4];
    k[3] = 1.0;
    k[2] = (-v18).v;
    k[1] = (v20 * v8 - v38).v;
    k[0] = ((v18 * a0 * 4.0 - v20 * v20) - (a0 * v8) * v8).v;
    double resolvent[3];
    const int count = solveCubic(k, resolvent);

    double y = 1.0;                                          // [ebp-0x10]: initial value 1.0
    for (int i = 0; i < count; ++i)
        if (resolvent[i] == resolvent[i])                    // the first root that is not a NaN, refined
        {
            y = refineCubicRoot(resolvent[i], k);
            break;
        }

    const E ye = rd.e(y);
    const E s8 = v8 * v8;
    const E u = s8 * 0.75;
    const E R = rd.sqrt((0.25 * s8 - v18) + ye);
    const E w = v18 + v18;
    const bool rIsZero = (R.v == 0.0);
    E v28 = rd.e(0.0);
    if (rIsZero)
    {
        const E S = rd.sqrt(ye * ye - v38);
        v28 = rd.sqrt((S + S) + (u - w));
    }
    else
    {
        const E Z = ((v18 * v8) * 4.0 - v20 * 8.0) - s8 * v8;
        v28 = rd.sqrt(Z / (R * 4.0) + ((u - R * R) - w));
    }
    if (rIsZero)
    {
        const E S = rd.sqrt(ye * ye - v38);
        v20 = rd.sqrt((u - w) - (S + S));
    }
    else
    {
        const E E1 = (u - R * R) - w;
        const E Z = ((v18 * v8) * 4.0 - v20 * 8.0) - s8 * v8;
        v20 = rd.sqrt(E1 - Z / (R * 4.0));
    }

    const double nan = indefinite();
    const E q8 = v8 * 0.25;
    if (v28.v != v28.v)
    {
        roots[0] = nan;
        roots[1] = nan;
    }
    else
    {
        roots[0] = ((v28 + R) * 0.5 - q8).v;
        roots[1] = ((R * 0.5 - q8) - v28 * 0.5).v;
    }
    if (v20.v != v20.v)
    {
        roots[2] = nan;
        roots[3] = nan;
        return 4;
    }
    const E h1 = v20 * 0.5;
    const E h2 = R * 0.5;
    roots[2] = (h1 - (q8 + h2)).v;
    roots[3] = ((v8 * -0.25 - h2) - h1).v;
    return 4;
}

PolySolver::RefineStatistics &PolySolver::refineStatistics() { return s_stats; }
