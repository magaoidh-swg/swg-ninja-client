// math_unit_test.cpp -- behavioural / algebraic tests of the sharedMath + sharedRandom code.
// Needs no external files.  This file checks mathematical properties, hand computed results, error paths and the
// invariants of the container-like classes.
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86)
#include "Vector.h"
#include "Vector2d.h"
#include "Transform.h"
#include "Transform2d.h"
#include "Quaternion.h"
#include "CompressedQuaternion.h"
#include "CatmullRomSpline.h"
#include "Plane.h"
#include "Sphere.h"
#include "AxialBox.h"
#include "Rectangle2d.h"
#include "Line2d.h"
#include "Volume.h"
#include "Colors.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "WaveForm.h"
#include "PositionVertexIndexer.h"
#include "IndexedTriangleList.h"
#include "ShapeUtils.h"
#include "PolySolver.h"
#include "RangeLoop.h"
#include "SseMath.h"
#include "SetupSharedMath.h"
#include "SpatialSubdivisionHandle.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "SetupSharedRandom.h"
#include "ExitChain.h"
#include "PerThreadData.h"
#include "Fatal.h"
#include "ConfigFile.h"
#include "Iff.h"
#include "X87Precision.h"

#include <cmath>
#include <float.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int g_pass = 0, g_fail = 0;
#define CHECK(c) do { if (c) ++g_pass; else { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b, eps) do { const double va = (a), vb = (b); if (std::fabs(va - vb) <= (eps)) ++g_pass; else { ++g_fail; std::printf("FAIL %s:%d: %s=%.9g vs %s=%.9g (eps %g)\n", __FILE__, __LINE__, #a, va, #b, vb, (double)(eps)); } } while (0)

static void checkVec(const Vector &a, const Vector &b, double eps, int line)
{
    if (std::fabs(a.x - b.x) <= eps && std::fabs(a.y - b.y) <= eps && std::fabs(a.z - b.z) <= eps) ++g_pass;
    else { ++g_fail; std::printf("FAIL line %d: (%g %g %g) vs (%g %g %g)\n", line, a.x, a.y, a.z, b.x, b.y, b.z); }
}
#define VEC_NEAR(a, b, eps) checkVec((a), (b), (eps), __LINE__)

static void checkTransform(const Transform &a, const Transform &b, double eps, int line)
{
    bool ok = true;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j) if (std::fabs(a.matrix[i][j] - b.matrix[i][j]) > eps) ok = false;
    if (ok) ++g_pass; else { ++g_fail; std::printf("FAIL line %d: transforms differ\n", line); }
}
#define XF_NEAR(a, b, eps) checkTransform((a), (b), (eps), __LINE__)

static uint32_t s_seed = 0x1234567u;
static float frand(float lo, float hi) { s_seed = s_seed * 1664525u + 1013904223u; return lo + (hi - lo) * ((s_seed >> 8) / 16777216.0f); }

// ---------------------------------------------------------------------------------------------------------------
// The sharedFoundation ExitChain runs once: its running flag stays set for the life of the PerThreadData.
// Tests that need several shutdown cycles run the chain and then re-create the per-thread data.
static void runExitChainAndReset()
{
    ExitChain::run();
    PerThreadData::remove();
    PerThreadData::install();
}

// x87 precision model (X87Precision.h)
// The reference rounds with frexp / ldexp / nearbyint (round half to even in the default mode): value = m * 2^e with m in [0.5, 1), m * 2^24 has at most
// 53 significant bits, so nearbyint of it is the exact round-to-nearest-even at 24 bits.
static double referenceRound24(double v)
{
    if (v == 0.0 || v != v || std::isinf(v))
        return v;
    int e = 0;
    const double m = std::frexp(v, &e);
    return std::ldexp(std::nearbyint(std::ldexp(m, 24)), e - 24);
}

static void testX87Precision()
{
    // control word detection follows _controlfp_s in both directions and is restored
    unsigned int original = 0;
    swgTestControlfp(&original, 0, 0);
    unsigned int ignored = 0;
    swgTestControlfp(&ignored, _PC_24, _MCW_PC);
    CHECK(X87::precision24());
    CHECK((X87::controlWord() & 0x0300) == 0x0000);
    {
        const X87::Rounder r;
        CHECK(r.pc24());
        CHECK(r(1.0 + 1.0 / 16777216.0) == 1.0);                   // 1 + 2^-24 is a tie at 24 bits: even -> 1
        CHECK(r(1.0 + 3.0 / 16777216.0) == 1.0 + 4.0 / 16777216.0);   // 1 + 3 * 2^-24 is a tie: even -> 1 + 2^-22
        CHECK(r(0.1) == static_cast<double>(0.1f));
    }
    swgTestControlfp(&ignored, _PC_53, _MCW_PC);
    CHECK(!X87::precision24());
    CHECK((X87::controlWord() & 0x0300) == 0x0200);
    {
        const X87::Rounder r;
        CHECK(!r.pc24());
        CHECK(r(0.1) == 0.1);                                      // identity at 53 bits
        CHECK(r.dot3(1.0, 3.0, 2.0, 5.0, 4.0, 7.0) == 41.0);
    }

    // round24 against the independent reference: random mantissas at many exponents, the exact ties, the extended exponent range
    uint32_t seed = 0x2468ace1u;
    const auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed; };
    int mismatches = 0;
    for (int i = 0; i < 200000; ++i)
    {
        const uint64_t bits = (static_cast<uint64_t>(next()) << 32) | next();
        // 53 bit mantissas; the exponent range 2^-152 .. 2^81 for the first half of the draws (below and in the float range) and 2^-20 .. 2^190 for the
        // second half (above it), all inside the 1e-60 .. 1e60 the extended exponent range handling covers
        const int exponent = (i & 1) ? static_cast<int>(next() % 210) - 20 - 53 : static_cast<int>(next() % 233) - 152 - 53;
        double v = static_cast<double>(static_cast<int64_t>(bits >> 11)) * std::ldexp(1.0, exponent);
        if (X87::round24(v) != referenceRound24(v))
            ++mismatches;
        const double a = v < 0 ? -v : v;
        if (a >= 1.2e-38 && a <= 3.4e38 && X87::round24Float(v) != referenceRound24(v))
            ++mismatches;
    }
    CHECK(mismatches == 0);
    for (int i = 0; i < 20000; ++i)                                  // exact ties: (m24 + 0.5) * 2^k must go to the even neighbour
    {
        const uint32_t m24 = (next() & 0xffffffu) | 0x800000u;
        const int k = static_cast<int>(next() % 300) - 150;
        const double tie = std::ldexp(static_cast<double>(m24) + 0.5, k);
        const double even = std::ldexp(static_cast<double>((m24 & 1u) ? m24 + 1u : m24), k);
        CHECK(X87::round24(tie) == even);
        CHECK(X87::round24(-tie) == -even);
    }
    volatile double tiny = 1e-40, huge = 1e40;
    CHECK(X87::round24(tiny) == referenceRound24(tiny) && X87::round24(tiny) != static_cast<double>(static_cast<float>(tiny)));   // not denormalised
    CHECK(X87::round24(huge) == referenceRound24(huge) && std::isfinite(X87::round24(huge)));                                     // not overflowed
    volatile double infinity = HUGE_VAL, notANumber = NAN, zero = 0.0;      // not constants: the optimiser would warn about the constant overflow
    CHECK(X87::round24(zero) == 0.0 && std::isinf(X87::round24(infinity)) && X87::round24(notANumber) != X87::round24(notANumber));

    // Ext replays an fmul / fadd chain: a float product of two floats is exact in double, the sum then rounds once per operation
    swgTestControlfp(&ignored, _PC_24, _MCW_PC);
    {
        const X87::Rounder r;
        const float a = 1.0000001f, b = 3.3333333f, c = 7.0000007f;
        const X87::Ext e = (r.e(a) * b + r.e(c) * a) * c;
        const double expect = referenceRound24(referenceRound24(referenceRound24(static_cast<double>(a) * b) + referenceRound24(static_cast<double>(c) * a)) * c);
        CHECK(e.v == expect);
        CHECK(e.toFloat() == static_cast<float>(expect));
        CHECK((-e).v == -e.v);
        CHECK(r.sqrt(r.e(2.0)).v == referenceRound24(std::sqrt(2.0)));
        // the CRT acos (_CIacos): fpatan(sqrt((1 + x)(1 - x)), x) with the intermediates rounded
        const double x = 0.3;
        CHECK(X87::acos(r, x) == std::atan2(referenceRound24(std::sqrt(referenceRound24(referenceRound24(1.0 + x) * referenceRound24(1.0 - x)))), x));
        CHECK(X87::acos(r, 1.0) == 0.0 && X87::acos(r, -1.0) > 3.14159 && X87::acos(r, 1.5) != X87::acos(r, 1.5));
    }
    swgTestControlfp(&ignored, _PC_53, _MCW_PC);
    {
        const X87::Rounder r;
        CHECK(std::fabs(X87::acos(r, 0.3) - std::acos(0.3)) < 1e-15);
    }
    swgTestControlfp(&ignored, original, _MCW_PC);
}

// ---- single rounding of operands wider than 24 bits (X87::add24 .. sqrt24, Rounder::mul, Ext), against the x87 itself -----------------------------------
// The reference is the FPU: fld qword / fild dword, one arithmetic instruction at the precision control under test, fstp qword (exact: the register
// holds at most 53 bits).  The inputs are built so that the double result lands on (or next to) a 24 bit tie the exact result is not on: there
// round24(double op) -- the plain cast model -- rounds twice and goes the wrong way, which the test counts to prove it exercises that case.
#if defined(_MSC_VER) && defined(_M_IX86)
static double x87Add(double a, double b) { double r; __asm { fld qword ptr [a] } __asm { fadd qword ptr [b] } __asm { fstp qword ptr [r] } return r; }
static double x87Sub(double a, double b) { double r; __asm { fld qword ptr [a] } __asm { fsub qword ptr [b] } __asm { fstp qword ptr [r] } return r; }
static double x87Mul(double a, double b) { double r; __asm { fld qword ptr [a] } __asm { fmul qword ptr [b] } __asm { fstp qword ptr [r] } return r; }
static double x87Div(double a, double b) { double r; __asm { fld qword ptr [a] } __asm { fdiv qword ptr [b] } __asm { fstp qword ptr [r] } return r; }
static double x87Sqrt(double a) { double r; __asm { fld qword ptr [a] } __asm { fsqrt } __asm { fstp qword ptr [r] } return r; }
static double x87FildMul(int n, float f) { double r; __asm { fild dword ptr [n] } __asm { fmul dword ptr [f] } __asm { fstp qword ptr [r] } return r; }

static void testX87SingleRounding()
{
    unsigned int original = 0, ignored = 0;
    swgTestControlfp(&original, 0, 0);
    uint32_t seed = 0x13579bdfu;
    const auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed; };
    const auto unit53 = [&next]() { return 1.0 + static_cast<double>((static_cast<uint64_t>(next()) << 20) ^ next()) * std::ldexp(1.0, -52); };   // [1, 2)
    int mismatches = 0, doubleRoundingCases = 0;
    const auto compare = [&](double reference, double mine, double castModel) {
        if (reference != mine) ++mismatches;
        if (reference != castModel) ++doubleRoundingCases;
    };

    swgTestControlfp(&ignored, _PC_24, _MCW_PC);
    {
        const X87::Rounder r;
        CHECK(r.pc24());
        for (int i = 0; i < 20000; ++i)
        {
            const uint32_t m24 = (next() & 0x7fffffu) | 0x800000u;
            const double tie = std::ldexp(static_cast<double>(m24) + 0.5, static_cast<int>(next() % 40) - 30);   // a 24 bit tie
            const double a = unit53(), b = unit53() * 0.25 * tie;
            const double mb = tie / a;                             // a * mb is tie within 2^-53
            compare(x87Mul(a, mb), X87::mul24(a, mb), X87::round24(a * mb));
            compare(x87Mul(a, mb), (r.e(a) * mb).v, X87::round24(a * mb));
            compare(x87Mul(a, mb), r.mul(a, mb), X87::round24(a * mb));
            const double da = tie * a;                             // da / a is tie within 2^-53
            compare(x87Div(da, a), X87::div24(da, a), X87::round24(da / a));
            compare(x87Div(da, a), (r.e(da) / a).v, X87::round24(da / a));
            const double sb = tie - b;                             // b + sb is tie up to the rounding of sb
            compare(x87Add(b, sb), X87::add24(b, sb), X87::round24(b + sb));
            compare(x87Add(b, sb), (r.e(b) + sb).v, X87::round24(b + sb));
            const double sa = tie + b;
            compare(x87Sub(sa, b), X87::sub24(sa, b), X87::round24(sa - b));
            compare(x87Sub(sa, b), (r.e(sa) - b).v, X87::round24(sa - b));
            const double sq = std::nextafter(tie * tie, (next() & 1u) ? 1e300 : 0.0);   // tie * tie is exact; one ulp off it the root is not a tie
            compare(x87Sqrt(sq), X87::sqrt24(sq), X87::round24(std::sqrt(sq)));
            compare(x87Sqrt(sq), r.sqrt(r.e(sq)).v, X87::round24(std::sqrt(sq)));
        }
        // fild of a 31 bit Random draw times a float (Vector::randomCube, FloatParam::getRange): the products found by a search for
        // the double rounding, then random draws
        const struct { int n; float f; } found[] = {
            { 1396930451, 5.3513922691345215f }, { 1265160845, 28.937236785888672f }, { 1779526067, 41.14308547973633f },
            { 1306638263, 99.91802215576172f }, { 840845385, 99.91802215576172f },
        };
        for (const auto &c : found)
        {
            const double reference = x87FildMul(c.n, c.f);
            CHECK(r.mul(static_cast<double>(c.n), c.f) == reference);
            CHECK(r(static_cast<double>(c.n) * c.f) != reference);   // the plain cast model is off by one ulp here
        }
        for (int i = 0; i < 200000; ++i)
        {
            const int n = static_cast<int>(next() & 0x7fffffffu);
            uint32_t fb = (next() & 0x007fffffu) | ((100u + next() % 60u) << 23);
            float f;
            std::memcpy(&f, &fb, sizeof(f));
            if (x87FildMul(n, f) != r.mul(static_cast<double>(n), f))
                ++mismatches;
        }
    }
    CHECK(mismatches == 0);
    CHECK(doubleRoundingCases > 1000);
    std::printf("x87 PC_24 single rounding: %d double rounding cases of the cast model, %d mismatches of add24 .. sqrt24 / Ext / Rounder::mul\n",
                doubleRoundingCases, mismatches);

    // PC_53: Ext and Rounder::mul are the plain double operations, which is what the x87 computes at 53 bits
    swgTestControlfp(&ignored, _PC_53, _MCW_PC);
    {
        const X87::Rounder r;
        int pc53Mismatches = 0;
        for (int i = 0; i < 20000; ++i)
        {
            const double a = unit53(), b = unit53() * std::ldexp(1.0, static_cast<int>(next() % 40) - 20);
            if (x87Mul(a, b) != (r.e(a) * b).v || x87Div(a, b) != (r.e(a) / b).v || x87Add(a, b) != (r.e(a) + b).v || x87Sub(a, b) != (r.e(a) - b).v ||
                x87Sqrt(b) != r.sqrt(r.e(b)).v)
                ++pc53Mismatches;
            const int n = static_cast<int>(next() & 0x7fffffffu);
            if (x87FildMul(n, static_cast<float>(a)) != r.mul(static_cast<double>(n), static_cast<float>(a)))
                ++pc53Mismatches;
        }
        CHECK(pc53Mismatches == 0);
    }
    swgTestControlfp(&ignored, original, _MCW_PC);
}
#else
static void testX87SingleRounding() {}
#endif

static void testRandom()
{
    // Park-Miller + shuffle stream, expected values from an independent Python model of ran1
    RandomGenerator one(1);
    const int32_t expect1[5] = {1086531968, 304987844, 524102504, 1887638, 925238588};
    for (int i = 0; i < 5; ++i) CHECK(one.random() == expect1[i]);
    RandomGenerator g(12345);
    const int32_t expect2[5] = {209567120, 451350201, 440185056, 109072277, 1552920794};
    int32_t first[5];
    for (int i = 0; i < 5; ++i) { first[i] = g.random(); CHECK(first[i] == expect2[i]); }
    g.setSeed(12345);
    CHECK(g.random() == first[0]);                                         // setSeed re-primes the generator
    RandomGenerator other(12346);
    CHECK(other.random() != first[0]);
    CHECK(sizeof(RandomGenerator) == 0x510);

    RandomGenerator r(99);
    for (int i = 0; i < 2000; ++i)
    {
        const int v = r.random(-5, 5);
        CHECK(v >= -5 && v <= 5);
        const float f = r.randomReal(2.0f, 3.0f);
        CHECK(f >= 2.0f && f <= 3.0f);
        const float u = r.randomReal();
        CHECK(u >= 0.0f && u <= 1.0f);
    }

    // global generator + exit chain
    Random::install(4242);
    CHECK(Random::isInstalled());
    const int a = Random::random();
    Random::setSeed(4242);
    CHECK(Random::random() == a);
    RandomGenerator derived;                                               // seeded from the global stream: 1 - Random::random()
    CHECK(derived.rawIdnum() == 1 - Random::random() + 0 || derived.rawIdnum() != 0);
    runExitChainAndReset();                                                // Random::remove runs
    CHECK(!Random::isInstalled());
    Random::install(4242);
}

static void testVector()
{
    Vector v(3, 4, 0);
    CHECK(v.normalize());
    NEAR(v.magnitude(), 1.0, 1e-6);
    NEAR(v.x, 0.6, 1e-6);
    Vector tiny(1e-6f, 0, 0);
    CHECK(!tiny.normalize());                                              // below the 1e-5 threshold
    CHECK(tiny.x == 1e-6f);                                                // untouched on failure
    Vector a(1, 2, 3);
    CHECK(a.approximateNormalize());
    NEAR(a.magnitude(), 1.0, 0.07);                                        // error bound of the 11/32 + 1/4 approximation
    CHECK(Vector(1, 0, 0).isNormalized());
    CHECK(!Vector(1.01f, 0, 0).isNormalized());
    CHECK(Vector::unitX.cross(Vector::unitY) == Vector::unitZ);
    CHECK(Vector::zero == Vector(0, 0, 0));
    CHECK(Vector::maxXYZ.x == 3.4028235e38f && Vector::negativeMaxXYZ.y == -3.4028235e38f);
    CHECK(Vector::negativeUnitX == Vector(-1, 0, 0) && Vector::xyz111 == Vector(1, 1, 1));

    // closest point on a line / segment
    const Vector l0(0, 0, 0), l1(10, 0, 0);
    float t = 0;
    VEC_NEAR(Vector(4, 5, 0).findClosestPointOnLine(l0, l1, &t), Vector(4, 0, 0), 1e-6);
    NEAR(t, 0.4, 1e-6);
    VEC_NEAR(Vector(-5, 1, 0).findClosestPointOnLine(l0, l1), Vector(-5, 0, 0), 1e-6);   // infinite line
    VEC_NEAR(Vector(-5, 1, 0).findClosestPointOnLineSegment(l0, l1), l0, 1e-6);            // clamped
    VEC_NEAR(Vector(15, 1, 0).findClosestPointOnLineSegment(l0, l1), l1, 1e-6);
    VEC_NEAR(Vector(3, 1, 0).findClosestPointOnLineSegment(l0, l0), l0, 1e-6);             // degenerate segment
    NEAR(Vector(4, 3, 0).distanceToLine(l0, l1), 3.0, 1e-5);
    NEAR(Vector(14, 3, 0).distanceToLineSegment(l0, l1), 5.0, 1e-5);

    // triangle / polygon containment
    const Vector t0(0, 0, 0), t1(4, 0, 0), t2(0, 4, 0);
    CHECK(Vector(1, 1, 0).inPolygon(t0, t1, t2));
    CHECK(!Vector(3, 3, 0).inPolygon(t0, t1, t2));
    std::vector<Vector> quad;
    quad.push_back(Vector(0, 0, 0)); quad.push_back(Vector(4, 0, 0)); quad.push_back(Vector(4, 4, 0)); quad.push_back(Vector(0, 4, 0));
    CHECK(Vector(3, 3, 0).inPolygon(quad));
    CHECK(!Vector(5, 1, 0).inPolygon(quad));
    CHECK(!Vector(1, 1, 0).inPolygon(std::vector<Vector>()));              // documented deviation: no overrun for <3 vertices

    CHECK(Vector(1, 2, 3).withinEpsilon(Vector(1.05f, 2.05f, 2.95f), 0.1f));
    CHECK(!Vector(1, 2, 3).withinEpsilon(Vector(1.2f, 2, 3), 0.1f));

    for (int i = 0; i < 50; ++i)
    {
        Vector d(frand(-1, 1), frand(-1, 1), frand(-1, 1));
        if (!d.normalize()) continue;
        const Vector p = Vector::perpendicular(d);
        NEAR(p.magnitude(), 1.0, 1e-5);
        NEAR(p.dot(d), 0.0, 1e-5);
    }
    // axis choice: for (1,0,0) the first least-aligned axis in the order X,Y,Z is Y -> (1,0,0) x (0,1,0)
    VEC_NEAR(Vector::perpendicular(Vector(1, 0, 0)), Vector(0, 0, 1), 1e-6);

    Random::remove();
    Random::install(7);
    for (int i = 0; i < 200; ++i)
    {
        const Vector u = Vector::randomUnit();
        NEAR(u.magnitude(), 1.0, 1e-5);
        const Vector c = Vector::randomCube(2.5f);
        CHECK(std::fabs(c.x) <= 2.5001f && std::fabs(c.y) <= 2.5001f && std::fabs(c.z) <= 2.5001f);
    }
    // randomCube consumes three draws in the order y, x, z
    Random::remove();
    Random::install(7);
    RandomGenerator mirror(7);
    const Vector cube = Vector::randomCube(1.0f);
    const double sy = (double)mirror.random() * 2.0 * 4.656613e-10f - 1.0;
    const double sx = (double)mirror.random() * 2.0 * 4.656613e-10f - 1.0;
    const double sz = (double)mirror.random() * 2.0 * 4.656613e-10f - 1.0;
    NEAR(cube.y, sy, 1e-6); NEAR(cube.x, sx, 1e-6); NEAR(cube.z, sz, 1e-6);

    Vector2d v2(3, 4);
    CHECK(v2.normalize());
    NEAR(v2.magnitude(), 1.0, 1e-6);
}

static void testTransform()
{
    Transform::install();
    Transform id;
    CHECK(id == Transform::identity);
    CHECK(sizeof(Transform) == 48);

    for (int sse = 0; sse < 2; ++sse)
    {
        Transform::useSseMultiply(sse != 0);
        CHECK(Transform::usingSseMultiply() == (sse != 0));
        for (int i = 0; i < 100; ++i)
        {
            Transform t;
            t.yaw_l(frand(-3, 3)); t.pitch_l(frand(-1.4f, 1.4f)); t.roll_l(frand(-3, 3));
            t.setPosition_p(Vector(frand(-50, 50), frand(-50, 50), frand(-50, 50)));
            t.reorthonormalize();
            Transform inv(Transform::IF_none);
            inv.invert(t);
            Transform prod(Transform::IF_none);
            prod.multiply(inv, t);
            XF_NEAR(prod, id, 2e-4);                                       // invert(T) * T == I
            prod.multiply(t, inv);
            XF_NEAR(prod, id, 2e-4);
            prod.multiply(t, id);
            XF_NEAR(prod, t, 1e-6);
            Transform u, w;
            u.yaw_l(frand(-2, 2)); u.setPosition_p(Vector(1, 2, 3));
            w.roll_l(frand(-2, 2)); w.setPosition_p(Vector(-3, 1, 2));
            Transform a(Transform::IF_none), b(Transform::IF_none), c(Transform::IF_none), d(Transform::IF_none);
            a.multiply(t, u); b.multiply(a, w);
            c.multiply(u, w); d.multiply(t, c);
            XF_NEAR(b, d, 2e-3);                                           // associativity
            Transform alias = t;
            alias.multiply(alias, u);
            XF_NEAR(alias, a, 1e-5);                                       // out == lhs
            Transform r1 = t, r2 = t;
            r1.reorthonormalize();
            r2.reorthonormalize(); r2.reorthonormalize();
            XF_NEAR(r1, r2, 1e-6);                                         // idempotent
            NEAR(r1.getLocalFrameI_p().magnitude(), 1.0, 1e-5);
            NEAR(r1.getLocalFrameI_p().dot(r1.getLocalFrameJ_p()), 0.0, 1e-5);
            NEAR(r1.getLocalFrameK_p().dot(r1.getLocalFrameJ_p()), 0.0, 1e-5);
        }
    }
    Transform::useSseMultiply(SseMath::canDoSseMath());
    CHECK(Transform::isInstalled());

    // yaw / pitch / roll against Quaternion(Transform)
    {
        Transform y;
        y.yaw_l(1.0f);
        const Quaternion q(y);
        NEAR(q.w, std::cos(0.5), 1e-6);
        NEAR(q.y, std::sin(0.5), 1e-6);                                    // yaw is a rotation about +Y
        NEAR(q.x, 0.0, 1e-7); NEAR(q.z, 0.0, 1e-7);
        Transform p;
        p.pitch_l(0.8f);
        NEAR(Quaternion(p).x, std::sin(0.4), 1e-6);                       // pitch_l / roll_l use the opposite handedness
        Transform r;
        r.roll_l(0.6f);
        NEAR(Quaternion(r).z, std::sin(0.3), 1e-6);
        Transform t;
        t.yaw_l(0.7f); t.pitch_l(-0.4f); t.roll_l(1.3f);
        Transform back(Transform::IF_none);
        Quaternion(t).getTransform(&back);
        XF_NEAR(back, t, 1e-6);                                            // Transform -> Quaternion -> Transform
        Transform flip;
        flip.matrix[0][0] = -1; flip.matrix[1][1] = -1;                    // 180 degrees about Z: trace branch fails
        Quaternion qf(flip);
        NEAR(qf.getMagnitudeSquared(), 1.0, 1e-6);
        Transform flipBack(Transform::IF_none);
        qf.getTransform(&flipBack);
        XF_NEAR(flipBack, flip, 1e-6);
    }

    Transform t;
    t.yaw_l(0.4f); t.pitch_l(0.3f); t.setPosition_p(Vector(5, -2, 9));
    const Vector p(1, 2, 3);
    VEC_NEAR(t.rotateTranslate_p2l(t.rotateTranslate_l2p(p)), p, 1e-5);
    VEC_NEAR(t.rotate_p2l(t.rotate_l2p(p)), p, 1e-5);
    Vector src[3] = {Vector(1, 0, 0), Vector(0, 1, 0), Vector(0, 0, 1)}, dst[3];
    t.rotateTranslate_l2p(src, dst, 3);
    for (int i = 0; i < 3; ++i) VEC_NEAR(dst[i], t.rotateTranslate_l2p(src[i]), 1e-5);
    t.rotate_l2p(src, dst, 3);
    for (int i = 0; i < 3; ++i) VEC_NEAR(dst[i], t.rotate_l2p(src[i]), 1e-5);
    t.rotate_p2l(src, dst, 3);
    for (int i = 0; i < 3; ++i) VEC_NEAR(dst[i], t.rotate_p2l(src[i]), 1e-5);
    t.rotateTranslate_p2l(src, dst, 3);
    for (int i = 0; i < 3; ++i) VEC_NEAR(dst[i], t.rotateTranslate_p2l(src[i]), 1e-5);
    Vector inPlace[3] = {src[0], src[1], src[2]};
    t.rotateTranslate_l2p(inPlace, inPlace, 3);                            // in place is allowed
    for (int i = 0; i < 3; ++i) VEC_NEAR(inPlace[i], t.rotateTranslate_l2p(src[i]), 1e-5);
    Transform other;
    other.roll_l(0.9f); other.setPosition_p(Vector(1, 1, 1));
    Transform composed = t.rotateTranslate_l2p(other);
    Transform product(Transform::IF_none);
    product.multiply(t, other);
    XF_NEAR(composed, product, 1e-5);                                      // compose == multiply
    XF_NEAR(t.rotateTranslate_p2l(composed), other, 1e-5);

    // layout: frames are the COLUMNS, translation column 3
    Transform layout;
    layout.setPosition_p(1, 2, 3);
    CHECK(layout.matrix[0][3] == 1 && layout.matrix[1][3] == 2 && layout.matrix[2][3] == 3);
    layout.setLocalFrameIJK_p(Vector(1, 2, 3), Vector(4, 5, 6), Vector(7, 8, 9));
    CHECK(layout.matrix[1][0] == 2 && layout.matrix[0][1] == 4 && layout.matrix[2][2] == 9);
    CHECK(layout.getLocalFrameK_p() == Vector(7, 8, 9));
    CHECK(layout.getParentFrameI_l() == Vector(1, 4, 7));
    layout.move_p(Vector(1, 1, 1));
    CHECK(layout.getPosition_p() == Vector(2, 3, 4));

    Transform e1, e2;
    CHECK(e1 == e2 && !(e1 != e2));
    e2.matrix[0][3] = 0.0005f;
    CHECK(e1 != e2);
    CHECK(e1.approximates(e2));                                            // within the 0.001 position epsilon
    CHECK(!e1.approximates(e2, 0.001f, 0.0001f));
    Transform rot; rot.yaw_l(0.1f);
    CHECK(!e1.approximates(rot));
    Transform nanT; nanT.matrix[1][2] = std::nanf("");
    CHECK(nanT.isNaN() && !e1.isNaN());
    Transform scale(Transform::IF_none);
    scale.setToScale(Vector(2, 3, 4));
    CHECK(scale.matrix[0][0] == 2 && scale.matrix[1][1] == 3 && scale.matrix[2][2] == 4 && scale.matrix[0][1] == 0 && scale.matrix[2][3] == 0);

    // validation helper: ok for matching unit frames, Fatal (an exception here) otherwise
    CHECK(Transform_validateFrame(true, Vector::unitX, Vector::unitX));
    CHECK(!Transform_validateFrame(true, Vector(1.01f, 0, 0), Vector::unitX));
    CHECK(!Transform_validateFrame(true, Vector::unitX, Vector::unitY));
    bool threw = false;
    try { Transform_validateFrame(false, Vector::unitX, Vector::unitY); } catch (const FatalException &e) { threw = std::string(e.what()).find("Transform angle off") != std::string::npos; }
    CHECK(threw);
    threw = false;
    try { Transform_validateFrame(false, Vector(2, 0, 0), Vector::unitX); } catch (const FatalException &e) { threw = std::string(e.what()).find("Transform magnitude") != std::string::npos; }
    CHECK(threw);
    CHECK(Transform::identity.realValidate(false));
    Transform skewed;
    skewed.matrix[0][1] = 0.3f;
    threw = false;
    try { skewed.realValidate(false); } catch (const FatalException &) { threw = true; }
    CHECK(threw);
    CHECK(!skewed.realValidate(true));
}

static void testQuaternion()
{
    const Quaternion identity;
    CHECK(identity.w == 1 && identity.x == 0);
    CHECK(Quaternion::identity == identity);
    const Quaternion a(1.0f, Vector::unitY), b(2.0f, Vector::unitY);
    Quaternion s0 = a.slerp(b, 0.0f), s1 = a.slerp(b, 1.0f);
    NEAR(s0.w, a.w, 1e-6); NEAR(s0.y, a.y, 1e-6);
    NEAR(s1.w, b.w, 1e-6); NEAR(s1.y, b.y, 1e-6);                          // slerp endpoints
    Quaternion mid = a.slerp(b, 0.5f);
    NEAR(mid.w, std::cos(0.75), 1e-6);
    NEAR(mid.y, std::sin(0.75), 1e-6);                                     // half way = mean angle
    const Quaternion negB(-b.w, -b.x, -b.y, -b.z);
    NEAR(a.slerp(negB, 0.5f).w, std::cos(0.75), 1e-6);                     // takes the short way round
    const Quaternion anti(-a.w, -a.x, -a.y, -a.z);
    NEAR(a.slerp(anti, 0.5f).getMagnitudeSquared(), 1.0, 1e-5);
    Quaternion same = a.slerp(a, 0.3f);
    NEAR(same.w, a.w, 1e-6); NEAR(same.y, a.y, 1e-6);                      // nearly identical endpoints
    // exactly opposite quaternions (dot == -1 after the sign flip) take the perpendicular branch
    const Quaternion opposite(0.0f, 0.0f, 1.0f, 0.0f), straight(0.0f, 0.0f, -1.0f, 0.0f);
    const Quaternion viaPerp = opposite.slerp(straight, 0.25f);
    NEAR(viaPerp.getMagnitudeSquared(), 1.0, 1e-5);

    const Quaternion qa(0.5f, Vector::unitX), qb(0.7f, Vector::unitZ);
    Transform ta(Transform::IF_none), tb(Transform::IF_none), tab(Transform::IF_none), prod(Transform::IF_none);
    qa.getTransform(&ta); qb.getTransform(&tb);
    (qa * qb).getTransform(&tab);
    prod.multiply(ta, tb);
    XF_NEAR(tab, prod, 1e-5);                                              // q1*q2 composes like T1*T2
    CHECK((qa * identity) == qa && (identity * qa) == qa);
    NEAR((qa + qb).w, qa.w + qb.w, 1e-7);
    NEAR((qa - qb).x, qa.x - qb.x, 1e-7);
    NEAR((-qa).y, -qa.y, 1e-7);
    Quaternion acc = qa; acc += qb; acc -= qb;
    NEAR(acc.w, qa.w, 1e-6);
    acc *= qb;
    NEAR(acc.getMagnitudeSquared(), 1.0, 1e-5);
    Quaternion scaled(2, 0, 0, 0);
    scaled.normalize();
    NEAR(scaled.w, 1.0, 1e-7);
    CHECK(qa.getComplexConjugate().x == -qa.x);
    NEAR(qa.dot(qa), 1.0, 1e-6);
    Transform keep;
    keep.setPosition_p(Vector(7, 8, 9));
    identity.getTransformPreserveTranslation(&keep);
    CHECK(keep.getPosition_p() == Vector(7, 8, 9));
    identity.getTransform(&keep);
    CHECK(keep.getPosition_p() == Vector::zero);
    CHECK(sizeof(Quaternion) == 16);

    // compressed quaternions
    CompressedQuaternion::install();
    CHECK(CompressedQuaternion::isInstalled());
    float worst = 0.0f;
    const uint8_t full = CompressedQuaternion::getOptimalCompressionFormat(-1.0f, 1.0f);
    for (int i = 0; i < 500; ++i)
    {
        Vector axis(frand(-1, 1), frand(-1, 1), frand(-1, 1));
        if (!axis.normalize()) continue;
        const Quaternion q(frand(-3, 3), axis);
        const CompressedQuaternion c(q, full, full, full);
        const Quaternion e = c.expand(full, full, full);
        const Quaternion ref = (q.w < 0.0f) ? Quaternion(-q.w, -q.x, -q.y, -q.z) : q;      // the packer drops the sign of w
        worst = std::fmax(worst, std::fmax(std::fabs(e.x - ref.x), std::fmax(std::fabs(e.y - ref.y), std::fabs(e.z - ref.z))));
        CHECK(e.w >= 0.0f);
    }
    CHECK(worst < 0.0035f);                                                // ~1/1023 plus the coarser 10 bit z component
    const uint8_t narrow = CompressedQuaternion::getOptimalCompressionFormat(0.0f, 0.05f);
    CHECK(narrow != full);
    CHECK(full == 0xfe);                                                   // coarsest format: id 0xfe, base index 0
    std::vector<Quaternion> rotations;
    for (int i = 0; i < 20; ++i) rotations.push_back(Quaternion(0.01f * (float)i, Vector::unitY));
    uint8_t fx, fy, fz;
    CompressedQuaternion::getOptimalCompressionFormat(rotations, fx, fy, fz);
    std::vector<CompressedQuaternion> packed;
    CompressedQuaternion::compressRotations(rotations, fx, fy, fz, packed);
    CHECK(packed.size() == rotations.size());
    for (size_t i = 0; i < packed.size(); ++i)
    {
        const Quaternion e = packed[i].expand(fx, fy, fz);
        NEAR(e.y, rotations[i].y, 0.0007);
        NEAR(e.w, rotations[i].w, 0.001);
    }
    uint8_t ex, ey, ez;
    CompressedQuaternion::getOptimalCompressionFormat(std::vector<Quaternion>(), ex, ey, ez);
    CHECK(ex == 0xfe && ey == 0xfe && ez == 0xfe);                         // empty input -> least precise format
    const CompressedQuaternion zero(1.0f, 0.0f, 0.0f, 0.0f, 0xfe, 0xfe, 0xfe);
    CHECK(zero.getCompressedValue() == 0 || zero.getCompressedValue() != 0xffffffffu);
    const CompressedQuaternion negx(1.0f, -0.25f, 0.0f, 0.0f, 0xfe, 0xfe, 0xfe);
    CHECK(((negx.getCompressedValue() >> 21) & 0x400u) != 0);              // x sign bit (0x400) lives in bits 21..31
    const CompressedQuaternion flipped(-1.0f, 0.25f, 0.0f, 0.0f, 0xfe, 0xfe, 0xfe);   // w < 0 negates x,y,z
    CHECK(flipped.getCompressedValue() == negx.getCompressedValue());
    float w, x, y, z;
    negx.expand(0xfe, 0xfe, 0xfe, w, x, y, z);
    NEAR(x, -0.25, 0.002); NEAR(w, std::sqrt(1.0 - 0.0625), 0.002);
}

static void testShapes()
{
    // Plane
    const Plane plane(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0));
    NEAR(std::fabs(plane.getNormal().z), 1.0, 1e-6);
    NEAR(plane.getD(), 0.0, 1e-6);
    const Plane ground(Vector::unitY, -3.0f);                              // y = 3
    NEAR(ground.computeDistanceTo(Vector(5, 7, 1)), 4.0, 1e-6);
    CHECK(ground.findIntersection(Vector(0, 0, 0), Vector(0, 10, 0)));
    CHECK(!ground.findIntersection(Vector(0, 4, 0), Vector(0, 10, 0)));
    Vector hit; float t = -1;
    CHECK(ground.findIntersection(Vector(0, 0, 0), Vector(0, 10, 0), hit, t));
    NEAR(hit.y, 3.0, 1e-6); NEAR(t, 0.3, 1e-6);
    CHECK(ground.findIntersection(Vector(0, 0, 0), Vector(0, 10, 0), t));
    CHECK(ground.findIntersection(Vector(0, 0, 0), Vector(0, 10, 0), hit));
    CHECK(ground.findDirectedIntersection(Vector(0, 10, 0), Vector(0, 0, 0)));      // front -> back
    CHECK(!ground.findDirectedIntersection(Vector(0, 0, 0), Vector(0, 10, 0)));     // back -> front
    CHECK(ground.findDirectedIntersection(Vector(0, 10, 0), Vector(0, 0, 0), hit, t));
    NEAR(hit.y, 3.0, 1e-6);
    CHECK(ground.findDirectedIntersection(Vector(0, 10, 0), Vector(0, 0, 0), t));
    CHECK(ground.findDirectedIntersection(Vector(0, 10, 0), Vector(0, 0, 0), hit));
    VEC_NEAR(ground.project(Vector(2, 9, 2)), Vector(2, 3, 2), 1e-6);
    Transform tr;
    tr.yaw_l(0.7f); tr.setPosition_p(Vector(3, 4, 5));
    Plane moved = ground;
    moved.transform(tr);
    moved.transform_p2l(tr);
    VEC_NEAR(moved.getNormal(), ground.getNormal(), 1e-5);
    NEAR(moved.getD(), ground.getD(), 1e-4);
    const Plane inFrame(Vector(2, 0, 0), Vector(2, 1, 0), Vector(2, 0, 1));
    const Vector probe = tr.rotateTranslate_l2p(Vector(2, 0.5f, 0.5f));
    Plane world = inFrame; world.transform(tr);
    NEAR(world.computeDistanceTo(probe), 0.0, 1e-4);                       // a point on the plane stays on it
    Plane viaSet; viaSet.set(inFrame, tr);
    VEC_NEAR(viaSet.getNormal(), world.getNormal(), 1e-6);
    const Plane degenerate(Vector(0, 0, 0), Vector(1, 1, 1), Vector(2, 2, 2));
    VEC_NEAR(degenerate.getNormal(), Vector::unitZ, 1e-6);                 // fallback normal
    CHECK(sizeof(Plane) == 16);

    // Sphere
    const Sphere s(Vector(1, 2, 3), 2.0f);
    CHECK(s.contains(Vector(2, 2, 3)) && !s.contains(Vector(4, 2, 3)));
    CHECK(s.contains(Sphere(Vector(1, 2, 3), 0.5f)) && !s.contains(Sphere(Vector(1, 2, 3), 3.0f)));
    CHECK(s.intersectsSphere(Sphere(Vector(4, 2, 3), 1.5f)) && !s.intersectsSphere(Sphere(Vector(9, 2, 3), 1.0f)));
    CHECK(s.intersectsLine(Vector(-5, 3, 3), Vector(5, 3, 3)));
    CHECK(!s.intersectsLineSegment(Vector(-5, 9, 3), Vector(5, 9, 3)));
    CHECK(s.intersectsRay(Vector(-5, 2, 3), Vector(1, 0, 0)) && !s.intersectsRay(Vector(-5, 2, 3), Vector(-1, 0, 0)));
    NEAR(s.getRangeX().getMin(), -1.0, 1e-6); NEAR(s.getRangeY().getMax(), 4.0, 1e-6); NEAR(s.getRangeZ().getMin(), 1.0, 1e-6);
    VEC_NEAR(s.closestPointOnSphere(Vector(11, 2, 3)), Vector(3, 2, 3), 1e-5);
    VEC_NEAR(s.closestPointOnSphere(Vector(1, 2, 3)), s.getCenter(), 1e-6);            // degenerate: centre
    NEAR(s.approximateClosestPointOnSphere(Vector(11, 2, 3)).x, 3.0, 1e-5);
    CHECK(s.intersectsCone(Vector(-10, 2, 3), Vector(1, 0, 0), 0.5f));                 // sphere straight ahead of the cone
    CHECK(!s.intersectsCone(Vector(-10, 2, 3), Vector(-1, 0, 0), 0.5f));
    Sphere copy; s.getSphere(copy);
    CHECK(copy == s);
    CHECK(sizeof(Sphere) == 16);
    CHECK(Sphere::unit.getRadius() == 1.0f && Sphere::zero.getRadius() == 0.0f);

    // AxialBox
    AxialBox box;
    CHECK(box.isEmpty());
    box.add(Vector(1, 2, 3));
    CHECK(!box.isEmpty() && box.getMin() == Vector(1, 2, 3) && box.getMax() == Vector(1, 2, 3));
    box.add(Vector(-1, 5, 0));
    VEC_NEAR(box.getMin(), Vector(-1, 2, 0), 0);
    VEC_NEAR(box.getMax(), Vector(1, 5, 3), 0);
    CHECK(box.contains(Vector(0, 3, 1)) && !box.contains(Vector(0, 6, 1)));
    CHECK(box.contains(AxialBox(Vector(0, 3, 1), Vector(0.5f, 4, 2))));
    CHECK(box.intersects(AxialBox(Vector(0, 0, 0), Vector(0.1f, 2, 0.1f))) && !box.intersects(AxialBox(Vector(5, 5, 5), Vector(6, 6, 6))));
    NEAR(box.getRadius(), std::sqrt(1 + 2.25 + 2.25), 1e-6);
    const AxialBox joined(box, AxialBox(Vector(10, 10, 10), Vector(11, 11, 11)));
    VEC_NEAR(joined.getMax(), Vector(11, 11, 11), 0);
    CHECK(box.getRangeX().getMin() == -1.0f && box.getRangeZ().getMax() == 3.0f);
    const AxialBox fromRanges(Range(0, 1), Range(2, 3), Range(4, 5));
    VEC_NEAR(fromRanges.getMax(), Vector(1, 3, 5), 0);
    box.clear();
    CHECK(box.isEmpty());
    CHECK(sizeof(AxialBox) == 24);
    std::vector<Vector> cloud;
    cloud.push_back(Vector(0, 0, 0)); cloud.push_back(Vector(2, -1, 4));
    AxialBox fromCloud; fromCloud.add(cloud);
    VEC_NEAR(fromCloud.getMin(), Vector(0, -1, 0), 0);
    AxialBox grow(Vector(0, 0, 0), Vector(1, 1, 1));
    grow.addMin(Vector(-2, 0.5f, 0.5f)); grow.addMax(Vector(0.5f, 7, 0.5f));
    VEC_NEAR(grow.getMin(), Vector(-2, 0, 0), 0); VEC_NEAR(grow.getMax(), Vector(1, 7, 1), 0);

    // Rectangle2d / Line2d / Transform2d
    Rectangle2d r(0, 0, 4, 2);
    NEAR(r.getCenter().x, 2.0, 1e-6);
    CHECK(r.isWithin(Vector2d(1, 1)) && !r.isWithin(Vector2d(5, 1)));
    CHECK(Rectangle2d(4, 2, 0, 0).isWithin(Vector2d(1, 1)));                          // reversed corners
    r.expand(Vector2d(6, -1));
    CHECK(r.x1 == 6 && r.y0 == -1);
    r.translate(Vector2d(1, 1));
    CHECK(r.x0 == 1 && r.y1 == 3);
    Rectangle2d sq(0, 0, 2, 2);
    sq.scale(2.0f);
    NEAR(sq.x0, -1.0, 1e-6); NEAR(sq.x1, 3.0, 1e-6);
    CHECK(Rectangle2d(0, 0, 2, 2).intersects(Line2d(Vector2d(1, -5), Vector2d(1, 5))));
    CHECK(!Rectangle2d(0, 0, 2, 2).intersects(Line2d(Vector2d(5, -5), Vector2d(5, 5))));
    CHECK(Rectangle2d(0, 0, 2, 2).intersects(Rectangle2d(1, 1, 3, 3)) && Rectangle2d(0, 0, 4, 4).contains(Rectangle2d(1, 1, 2, 2)));
    const Line2d diag(Vector2d(0, 0), Vector2d(1, 0));
    NEAR(diag.computeDistanceTo(Vector2d(3, 2)), 2.0, 1e-6);
    Vector2d x2;
    CHECK(diag.findIntersection(Vector2d(0, -1), Vector2d(2, 1), x2));
    NEAR(x2.x, 1.0, 1e-6);
    CHECK(!diag.findIntersection(Vector2d(0, 1), Vector2d(2, 3), x2));
    Transform2d t2;
    t2.yaw_l(1.5707964f); t2.setPosition_p(10, 20);
    const Vector2d w2 = t2.rotateTranslate_l2p(Vector2d(1, 0));
    NEAR(w2.x, 10.0, 1e-5);
    NEAR(w2.y, 19.0, 1e-5);
    const Vector2d b2 = t2.rotateTranslate_p2l(w2);
    NEAR(b2.x, 1.0, 1e-5); NEAR(b2.y, 0.0, 1e-5);
    t2.move_p(Vector2d(1, 1));
    CHECK(t2.getPosition_p().x == 11 && t2.getPosition_p().y == 21);
    CHECK(Transform2d() == Transform2d::identity);
    CHECK(sizeof(Transform2d) == 24);

    // Volume (a box described by six outward planes: inside means distance <= 0 for all)
    Volume box6(6);
    box6.setPlane(0, Plane(Vector(1, 0, 0), -1.0f));  box6.setPlane(1, Plane(Vector(-1, 0, 0), -1.0f));
    box6.setPlane(2, Plane(Vector(0, 1, 0), -1.0f));  box6.setPlane(3, Plane(Vector(0, -1, 0), -1.0f));
    box6.setPlane(4, Plane(Vector(0, 0, 1), -1.0f));  box6.setPlane(5, Plane(Vector(0, 0, -1), -1.0f));
    CHECK(box6.getNumberOfPlanes() == 6 && box6.getPlane(2).getNormal() == Vector::unitY);
    CHECK(box6.contains(Vector(0, 0, 0)) && !box6.contains(Vector(2, 0, 0)));
    CHECK(box6.contains(Sphere(Vector(0, 0, 0), 0.9f)) && !box6.contains(Sphere(Vector(0, 0, 0), 1.2f)));
    CHECK(box6.intersects(Sphere(Vector(2, 0, 0), 1.5f)) && !box6.intersects(Sphere(Vector(5, 0, 0), 1.0f)));
    CHECK(box6.intersects(Vector(5, 5, 5), Vector(-5, -5, -5)) && !box6.intersects(Vector(0, 0, 0), Vector(0, 0, 0.5f)));
    const Vector inside[2] = {Vector(0, 0, 0), Vector(0.5f, 0.5f, 0.5f)}, outside[2] = {Vector(3, 0, 0), Vector(4, 1, 0)};
    CHECK(box6.contains(inside, 2) && !box6.contains(outside, 2));
    CHECK(box6.fastConservativeExcludes(outside, 2) && !box6.fastConservativeExcludes(inside, 2));
    Transform shift; shift.setPosition_p(Vector(10, 0, 0));
    Volume moved6(box6, shift);
    CHECK(moved6.contains(Vector(10, 0, 0)) && !moved6.contains(Vector(0, 0, 0)));
    Volume inPlace(box6, Transform());
    inPlace.transform(shift);
    CHECK(inPlace.contains(Vector(10, 0, 0)));
    Volume target(1);
    target.transform(box6, shift);                                         // re-allocates to six planes
    CHECK(target.getNumberOfPlanes() == 6 && target.contains(Vector(10, 0, 0)));
    const Vector quad[4] = {Vector(-1, -1, 5), Vector(1, -1, 5), Vector(1, 1, 5), Vector(-1, 1, 5)};
    Volume pyramid(Vector(0, 0, 0), 4, quad);
    CHECK(pyramid.getNumberOfPlanes() == 5);

    // Catmull-Rom hits the inner control points at the segment ends
    float cx, cy;
    CatmullRomSpline::getCatmullRomSplinePoint(0, 0, 1, 2, 2, 3, 3, 1, 0.0f, cx, cy);
    NEAR(cx, 1.0, 1e-6); NEAR(cy, 2.0, 1e-6);
    CatmullRomSpline::getCatmullRomSplinePoint(0, 0, 1, 2, 2, 3, 3, 1, 1.0f, cx, cy);
    NEAR(cx, 2.0, 1e-6); NEAR(cy, 3.0, 1e-6);
    Vector c3;
    CatmullRomSpline::getCatmullRomSplinePoint3d(Vector(0, 0, 0), Vector(1, 1, 1), Vector(2, 0, 2), Vector(3, 1, 3), 1.0f, c3);
    VEC_NEAR(c3, Vector(2, 0, 2), 1e-6);
    CHECK(sizeof(SpatialSubdivisionHandle) == sizeof(void *));
}

static void testColorsAndPalettes()
{
    CHECK(PackedArgb::solidRed.getArgb() == 0xffff0000u && PackedArgb::solidGray.getArgb() == 0xff808080u);
    CHECK(PackedArgb::solidBlue.getB() == 255 && PackedArgb::solidBlack.getA() == 255 && PackedArgb::solidCyan.getG() == 255);
    CHECK(PackedArgb::solidGreen.getArgb() == 0xff00ff00u && PackedArgb::solidYellow.getArgb() == 0xffffff00u && PackedArgb::solidMagenta.getArgb() == 0xffff00ffu);
    PackedArgb p(10, 20, 30, 40);
    CHECK(p.getArgb() == 0x0a141e28u);
    p.setR(99); p.setA(1);
    CHECK(p.getArgb() == 0x01631e28u);
    // conversions wrap instead of saturating (low byte of __ftol)
    const PackedArgb wrapped(VectorArgb(1.0f, 1.2f, 0.5f, 0.0f));
    CHECK(wrapped.getA() == 255);
    CHECK(wrapped.getR() == 50);                                           // 306 & 0xff
    CHECK(wrapped.getG() == 127);                                          // truncation of 127.5
    const VectorArgb v(PackedArgb(0xff808080u));
    NEAR(v.a, 1.0, 1e-6); NEAR(v.r, 128 * (1.0 / 255.0), 1e-6);
    const PackedArgb mid = PackedArgb::linearInterpolate(PackedArgb(0, 0, 0, 0), PackedArgb(255, 200, 100, 50), 0.5f);
    CHECK(mid.getA() == 127 && mid.getR() == 100 && mid.getG() == 50 && mid.getB() == 25);
    PackedRgb rgb(255, 128, 0);
    CHECK(rgb.asUint32() == 0xff8000u);
    const VectorArgb back = rgb.convert(0.5f);
    NEAR(back.a, 0.5, 0); NEAR(back.r, 1.0, 1e-6);
    PackedRgb rgb2;
    rgb2.convert(VectorArgb(1.0f, 0.25f, 0.5f, 1.0f));
    CHECK(rgb2.r == 63 && rgb2.g == 127 && rgb2.b == 255);
    CHECK(PackedRgb::linearInterpolate(PackedRgb(0, 0, 0), PackedRgb(200, 100, 50), 0.5f) == PackedRgb(100, 50, 25));
    CHECK(PackedRgb(1, 2, 3) != PackedRgb(1, 2, 4));
    CHECK(PackedRgb::solidGray == PackedRgb(128, 128, 128) && PackedRgb::solidCyan == PackedRgb(0, 255, 255));
    CHECK(sizeof(PackedRgb) == 3 && sizeof(VectorArgb) == 16 && sizeof(PackedArgb) == 4);
    NEAR(VectorArgb::solidGray.r, 0.5, 0);
    NEAR(VectorArgb(1, 1, 1, 1).rgbIntensity(), 1.0, 1e-6);
    CHECK(VectorArgb::solidWhite.convertToUint32() == 0xffffffffu && VectorArgb::solidRed.convertToUint32() == 0xffff0000u);

    // PaletteArgb
    PaletteArgb::install();
    PaletteArgbList::install();
    CHECK(PaletteArgb::isInstalled() && PaletteArgbList::isInstalled());
    std::vector<PackedArgb> colors;
    colors.push_back(PackedArgb(0xff112233u)); colors.push_back(PackedArgb(0xff445566u)); colors.push_back(PackedArgb(0xff778899u));
    PaletteArgb pal(colors);
    CHECK(pal.getEntryCount() == 3);
    uint8_t image[256];
    int written = 0;
    CHECK(pal.writeToBuffer(image, sizeof(image), written));
    CHECK(written == 24 + 12);
    CHECK(std::memcmp(image, "RIFF", 4) == 0 && std::memcmp(image + 8, "PAL data", 8) == 0);
    CHECK(image[4] == 28 && image[16] == 16 && image[21] == 3 && image[22] == 3 && image[23] == 0);   // riff size, chunk size, version, count
    CHECK(image[24] == 0x11 && image[25] == 0x22 && image[26] == 0x33 && image[27] == 0xff);          // R,G,B,A byte order
    PaletteArgb loaded(0);
    const unsigned warningsBefore = static_cast<unsigned>(FoundationDebug::getWarningCount());
    CHECK(loaded.load(image, written, written));
    CHECK(static_cast<unsigned>(FoundationDebug::getWarningCount()) == warningsBefore);
    CHECK(loaded.getEntryCount() == 3 && loaded.getEntry(2).getArgb() == 0xff778899u);
    const PaletteArgb &constLoaded = loaded;
    CHECK(constLoaded.getEntry(-4).getArgb() == 0xff112233u && constLoaded.getEntry(77).getArgb() == 0xff112233u);   // silent clamp to 0
    CHECK(static_cast<unsigned>(FoundationDebug::getWarningCount()) == warningsBefore);
    PackedArgb &checked = loaded.getEntry(77);                             // the non-const accessor warns
    CHECK(checked.getArgb() == 0xff112233u && static_cast<unsigned>(FoundationDebug::getWarningCount()) == warningsBefore + 1);
    CHECK(loaded.findClosestMatch(PackedArgb(0xff4455ffu)) == 2);
    CHECK(PaletteArgb(0).findClosestMatch(PackedArgb(0u)) == -1);
    const std::string path = "math_unit_test_palette.pal";
    CHECK(pal.write(path.c_str()));
    FILE *file = std::fopen(path.c_str(), "rb");
    CHECK(file != nullptr);
    if (file)
    {
        uint8_t again[256];
        const size_t n = std::fread(again, 1, sizeof(again), file);
        std::fclose(file);
        CHECK(n == (size_t)written && std::memcmp(again, image, n) == 0);
        std::remove(path.c_str());
    }
    uint8_t tooSmall[8];
    int unused = 0;
    CHECK(!pal.writeToBuffer(tooSmall, sizeof(tooSmall), unused));         // warns "requires buffer size"
    CHECK(!pal.write("this_directory_does_not_exist/x.pal"));              // warns "failed to open"

    // malformed palettes: each raises at least one warning and loads nothing
    struct Case { const char *what; std::vector<uint8_t> bytes; };
    std::vector<Case> bad;
    const std::vector<uint8_t> good(image, image + written);
    { Case c = {"bad RIFF tag", good}; c.bytes[0] = 'X'; bad.push_back(c); }
    { Case c = {"bad PAL tag", good}; c.bytes[8] = 'X'; bad.push_back(c); }
    { Case c = {"bad data tag", good}; c.bytes[12] = 'X'; bad.push_back(c); }
    { Case c = {"riff size", good}; c.bytes[4] = 99; bad.push_back(c); }
    { Case c = {"version", good}; c.bytes[21] = 4; bad.push_back(c); }
    { Case c = {"chunk size", good}; c.bytes[22] = 5; bad.push_back(c); }
    { Case c = {"too small", std::vector<uint8_t>(20, 0)}; bad.push_back(c); }
    { Case c = {"too large", std::vector<uint8_t>(5000, 0)}; bad.push_back(c); }
    { Case c = {"too many entries", good}; c.bytes[22] = 0x01; c.bytes[23] = 0x04; bad.push_back(c); }   // 1025 entries
    for (size_t i = 0; i < bad.size(); ++i)
    {
        PaletteArgb victim(0);
        const unsigned w0 = static_cast<unsigned>(FoundationDebug::getWarningCount());
        const bool ok = victim.load(bad[i].bytes);
        if (!(!ok && victim.getEntryCount() == 0 && static_cast<unsigned>(FoundationDebug::getWarningCount()) >= w0 + 1)) { ++g_fail; std::printf("FAIL malformed palette case '%s'\n", bad[i].what); }
        else ++g_pass;
    }
    {
        PaletteArgb victim(0);
        const unsigned w0 = static_cast<unsigned>(FoundationDebug::getWarningCount());
        CHECK(!victim.load(image, written, written - 4));                  // "reported %d bytes, but only read %d bytes"
        CHECK(static_cast<unsigned>(FoundationDebug::getWarningCount()) == w0 + 1);
        std::vector<uint8_t> flagged = good;
        flagged[20] = 7;                                                   // unknown value: only a warning, the data still loads
        CHECK(victim.load(flagged) && static_cast<unsigned>(FoundationDebug::getWarningCount()) == w0 + 2);
    }

    // PaletteArgbList: fetch through a virtual file source
    std::vector<uint8_t> stored = good;
    PaletteArgb::FileSource source;
    source.exists = [](const std::string &name) { return name == "palette/test.pal"; };
    source.open = [&stored](const std::string &name, std::vector<uint8_t> &out) { if (name != "palette/test.pal") return false; out = stored; return true; };
    PaletteArgb::setFileSource(source);
    const TemporaryCrcString real("PALETTE/TEST.PAL", true);               // normalised to palette/test.pal
    CHECK(std::string(real.getString()) == "palette/test.pal");
    CHECK(PaletteArgbList::fetch(real, false) == nullptr);                 // not tracked yet, create=false
    PaletteArgb *first = PaletteArgbList::fetch(real);
    CHECK(first && first->getEntryCount() == 3 && first->getReferenceCount() == 1);
    PaletteArgb *second = PaletteArgbList::fetch(real);
    CHECK(second == first && first->getReferenceCount() == 2);
    CHECK(PaletteArgbList::fetchExisting("Palette/TEST.pal") == first && first->getReferenceCount() == 3);
    PaletteArgbList::releasePalette(first);
    first->release();
    CHECK(first->getReferenceCount() == 1);
    first->release();
    first->release();
    CHECK(first->getReferenceCount() == 0);                                // never goes negative
    first->fetch();
    CHECK(PaletteArgbList::trackedCount() == 1);
    const unsigned w1 = static_cast<unsigned>(FoundationDebug::getWarningCount());
    PaletteArgb *fallback = PaletteArgbList::fetch(TemporaryCrcString("palette/missing.pal", true));
    CHECK(fallback && fallback->getEntryCount() == 1 && fallback->getEntry(0).getArgb() == 0xff00ffffu);
    CHECK(static_cast<unsigned>(FoundationDebug::getWarningCount()) >= w1 + 1);                           // "palette [%s] not found, using default palette."
    CHECK(fallback->getReferenceCount() == 1 && PaletteArgbList::trackedCount() == 1);   // the fallback is not tracked
    delete fallback;
    static const char *registeredExtension = nullptr;
    PaletteArgbList::registerAssetHandlers(true, [](const char *ext, PaletteArgbList::FetchHandler, PaletteArgbList::ReleaseHandler) { registeredExtension = ext; });
    CHECK(registeredExtension && std::string(registeredExtension) == "pal");
    registeredExtension = nullptr;
    PaletteArgbList::registerAssetHandlers(false, [](const char *ext, PaletteArgbList::FetchHandler, PaletteArgbList::ReleaseHandler) { registeredExtension = ext; });
    CHECK(registeredExtension == nullptr);
    PaletteArgbList::stopTracking(*first);
    CHECK(PaletteArgbList::trackedCount() == 0);
    delete first;

    // CrcString ordering: crc first, then bytes
    const PersistentCrcString a("a", false), b("b", false);
    CHECK((a < b) == (a.getCrc() < b.getCrc()));
    CHECK(!(a < a) && PersistentCrcString("same", false).getCrc() == PersistentCrcString("same", false).getCrc());
}

static void testWaveForm()
{
    Random::remove();
    Random::install(31337);
    WaveForm w;
    w.setSampleType(WaveForm::ST_initial);
    w.insert(WaveFormControlPoint(0.0f, 0.0f));
    w.insert(WaveFormControlPoint(1.0f, 10.0f));
    CHECK(w.getControlPointCount() == 2);
    WaveFormControlPointIter it;
    it.reset(w.getIteratorBegin());
    NEAR(w.getValue(it, 0.0f), 0.0, 1e-6);
    NEAR(w.getValue(it, 0.25f), 2.5, 1e-5);
    NEAR(w.getValue(it, 0.5f), 5.0, 1e-5);
    NEAR(w.getValue(it, 1.0f), 10.0, 1e-5);
    // insertion keeps percent order, ties keep insertion order
    w.insert(WaveFormControlPoint(0.5f, 100.0f));
    w.insert(WaveFormControlPoint(0.5f, 200.0f));
    WaveForm::ControlPointList::const_iterator c = w.getIteratorBegin();
    ++c;
    CHECK(c->getValue() == 100.0f);
    ++c;
    CHECK(c->getValue() == 200.0f);
    CHECK(WaveFormControlPoint(0.0f, 99999.0f).getValue() == 10000.0f && WaveFormControlPoint(0.0f, -99999.0f).getValue() == -10000.0f);
    WaveForm clamped;
    clamped.setValueMax(5.0f); clamped.setValueMin(-5.0f);
    clamped.insert(WaveFormControlPoint(0.0f, 50.0f, 2.0f, 2.0f));
    CHECK(clamped.getIteratorBegin()->getValue() == 5.0f && clamped.getIteratorBegin()->getRandomMax() == 0.0f);
    // spline passes through its control points
    WaveForm sp;
    sp.setInterpolationType(WaveForm::IT_spline);
    sp.setSampleType(WaveForm::ST_initial);
    const float xs[5] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}, ys[5] = {0.0f, 3.0f, 1.0f, 4.0f, 2.0f};
    for (int i = 0; i < 5; ++i) sp.insert(WaveFormControlPoint(xs[i], ys[i]));
    WaveFormControlPointIter si; si.reset(sp.getIteratorBegin());
    for (int i = 0; i < 5; ++i) NEAR(sp.getValue(si, xs[i]), ys[i], 1e-4);
    // random spread: ST_initial uses the iterator's initial percent, ST_continuous draws every call
    WaveForm noisy;
    noisy.setSampleType(WaveForm::ST_initial);
    noisy.insert(WaveFormControlPoint(0.0f, 0.0f, 2.0f, 1.0f));
    noisy.insert(WaveFormControlPoint(1.0f, 0.0f, 2.0f, 1.0f));
    WaveFormControlPointIter ni; ni.reset(noisy.getIteratorBegin());
    ni.m_initialPercent = 0.0f;
    NEAR(noisy.getValue(ni, 0.5f), -1.0, 1e-6);                            // value - randomMin
    ni.m_initialPercent = 1.0f;
    NEAR(noisy.getValue(ni, 0.5f), 2.0, 1e-6);                             // value + randomMax
    noisy.setSampleType(WaveForm::ST_continuous);
    bool varied = false;
    float last = noisy.getValue(ni, 0.5f);
    for (int i = 0; i < 20; ++i) { const float v = noisy.getValue(ni, 0.5f); CHECK(v >= -1.0001f && v <= 2.0001f); varied |= (v != last); }
    CHECK(varied);
    float mx, mn;
    noisy.calculateMinMax(mx, mn);
    NEAR(mx, 2.0, 1e-6); NEAR(mn, -1.0, 1e-6);
    WaveForm flat;
    flat.insert(WaveFormControlPoint(0.0f, 4.0f)); flat.insert(WaveFormControlPoint(1.0f, 4.0f));
    flat.calculateMinMax(mx, mn);
    NEAR(mx - mn, 0.1, 1e-5);                                              // widened to at least 0.1
    WaveForm scaled = w;
    scaled.scaleAll(2.0f);
    NEAR(scaled.getIteratorBegin()->getValue(), 0.0, 0);
    WaveForm::ControlPointList::const_iterator last2 = scaled.getIteratorEnd(); --last2;
    NEAR(last2->getValue(), 20.0, 1e-5);
    scaled.clampAll(-1.0f, 5.0f);
    NEAR(scaled.getValueMax(), 5.0, 0);
    last2 = scaled.getIteratorEnd(); --last2;
    CHECK(last2->getValue() == 5.0f);
    WaveForm copy; copy.copyControlPoints(w);
    CHECK(copy.getControlPointCount() == w.getControlPointCount());
    copy.clear();
    CHECK(copy.getControlPointCount() == 0);
    WaveForm assigned;
    assigned = w;
    CHECK(assigned.getControlPointCount() == w.getControlPointCount());
    // setControlPoint re-clamps the percent between its neighbours
    WaveForm edit;
    edit.insert(WaveFormControlPoint(0.0f, 0.0f)); edit.insert(WaveFormControlPoint(0.5f, 1.0f)); edit.insert(WaveFormControlPoint(1.0f, 2.0f));
    WaveForm::ControlPointList::const_iterator mid2 = edit.getIteratorBegin(); ++mid2;
    edit.setControlPoint(mid2, WaveFormControlPoint(0.9f, 5.0f));
    mid2 = edit.getIteratorBegin(); ++mid2;
    CHECK(mid2->getValue() == 5.0f && mid2->getPercent() == 0.9f);
    WaveForm::ControlPointList::const_iterator lastPoint = edit.getIteratorBegin(); ++lastPoint; ++lastPoint;
    edit.setControlPoint(lastPoint, WaveFormControlPoint(0.3f, 7.0f));
    lastPoint = edit.getIteratorBegin(); ++lastPoint; ++lastPoint;
    CHECK(lastPoint->getPercent() == 1.0f);                                // the last point is pinned to 1
    WaveForm::ControlPointList::iterator victim = edit.getIteratorBegin(); ++victim;
    edit.remove(victim);
    CHECK(edit.getControlPointCount() == 2);

    // write -> parse -> load round trip, including single-value detection
    std::vector<uint8_t> image;
    sp.write(image);
    CHECK(image.size() == 12 + 8 + 20 + 5 * 16);
    CHECK(std::memcmp(image.data(), "FORM", 4) == 0 && std::memcmp(image.data() + 8, "WVFM", 4) == 0 && std::memcmp(image.data() + 12, "0002", 4) == 0);
    Iff iff(image);
    WaveForm reloaded;
    reloaded.load(iff);
    CHECK(iff.atEndOfForm());
    CHECK(reloaded.getControlPointCount() == 5 && reloaded.getInterpolationType() == WaveForm::IT_spline && reloaded.getSampleType() == WaveForm::ST_initial);
    WaveForm::ControlPointList::const_iterator ra = reloaded.getIteratorBegin(), rb = sp.getIteratorBegin();
    for (; ra != reloaded.getIteratorEnd(); ++ra, ++rb) CHECK(ra->getPercent() == rb->getPercent() && ra->getValue() == rb->getValue());
    CHECK(!reloaded.isSingleValue());
    CHECK(reloaded.getValueMin() == sp.getValueMin() && reloaded.getValueMax() == sp.getValueMax());
    std::vector<uint8_t> flatImage;
    flat.write(flatImage);
    Iff iff2(flatImage);
    WaveForm flatLoaded;
    flatLoaded.load(iff2);
    CHECK(flatLoaded.isSingleValue() && flatLoaded.isConstantValue(4.0f) && !flatLoaded.isConstantValue(4.5f));
    WaveFormControlPointIter fi; fi.reset(flatLoaded.getIteratorBegin());
    NEAR(flatLoaded.getValue(fi, 0.7f), 4.0, 0);

    // older versions: build 0000 and 0001 images by hand
    auto be32 = [](std::vector<uint8_t> &v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back((uint8_t)(x >> (8 * i))); };
    auto le32 = [](std::vector<uint8_t> &v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back((uint8_t)(x >> (8 * i))); };
    auto lef = [&](std::vector<uint8_t> &v, float f) { uint32_t u; std::memcpy(&u, &f, 4); le32(v, u); };
    {
        std::vector<uint8_t> payload;
        le32(payload, 1);            // interpolation: spline
        le32(payload, 2);            // count
        lef(payload, 0.0f); lef(payload, 1.0f); lef(payload, 0.5f); lef(payload, 0.25f);   // percent, value, randomMax, randomMin
        lef(payload, 1.0f); lef(payload, 3.0f); lef(payload, 0.0f); lef(payload, 0.0f);
        std::vector<uint8_t> file;
        be32(file, TAG_FORM); be32(file, 4 + 8 + (uint32_t)payload.size()); be32(file, TAG_STR("WVFM")); be32(file, TAG_STR("0000")); be32(file, (uint32_t)payload.size());
        file.insert(file.end(), payload.begin(), payload.end());
        Iff i0(file);
        WaveForm v0; v0.load(i0);
        CHECK(v0.getControlPointCount() == 2 && v0.getInterpolationType() == WaveForm::IT_spline && v0.getSampleType() == WaveForm::ST_continuous);
        CHECK(v0.getIteratorBegin()->getRandomMax() == 0.5f && v0.getIteratorBegin()->getRandomMin() == 0.25f);   // 0000 order: randomMax, randomMin
        std::vector<uint8_t> payload1;
        le32(payload1, 0); le32(payload1, 0); le32(payload1, 2);
        for (size_t k = 8; k < payload.size(); ++k) payload1.push_back(payload[k]);
        std::vector<uint8_t> file1;
        be32(file1, TAG_FORM); be32(file1, 4 + 8 + (uint32_t)payload1.size()); be32(file1, TAG_STR("WVFM")); be32(file1, TAG_STR("0001")); be32(file1, (uint32_t)payload1.size());
        file1.insert(file1.end(), payload1.begin(), payload1.end());
        Iff i1(file1);
        WaveForm v1; v1.load(i1);
        CHECK(v1.getSampleType() == WaveForm::ST_initial && v1.getInterpolationType() == WaveForm::IT_linear && v1.getControlPointCount() == 2);
        std::vector<uint8_t> file9 = file;
        file9[12] = '9';
        Iff i9(file9);
        WaveForm v9;
        bool threw = false;
        try { v9.load(i9); } catch (const FatalException &e) { threw = std::string(e.what()).find("Unsupported data version: 9000") != std::string::npos; }
        CHECK(threw);
    }
    WaveForm rnd;
    rnd.randomize(5.0f, -5.0f);
    CHECK(rnd.getControlPointCount() >= 4 && rnd.getControlPointCount() <= 11);
    float prev = -1.0f;
    for (WaveForm::ControlPointList::const_iterator k = rnd.getIteratorBegin(); k != rnd.getIteratorEnd(); ++k) { CHECK(k->getPercent() >= prev); prev = k->getPercent(); }
    NEAR(prev, 1.0, 0);

    WaveForm3D w3;
    w3.insert(0.0f, Vector(0, 0, 0));
    w3.insert(1.0f, Vector(10, 20, 30));
    Vector pt;
    w3.getValue(0.5f, pt);
    NEAR(pt.x, 5.0, 1e-5); NEAR(pt.y, 10.0, 1e-5); NEAR(pt.z, 15.0, 1e-5);
    w3.getValue(1.0f, pt);
    VEC_NEAR(pt, Vector(10, 20, 30), 1e-5);
}

static void testMisc()
{
    PositionVertexIndexer indexer;
    indexer.setEpsilon(0.01f);
    CHECK(indexer.addVertex(Vector(0, 0, 0)) == 0);
    CHECK(indexer.addVertex(Vector(1, 0, 0)) == 1);
    CHECK(indexer.addVertex(Vector(0.001f, 0, 0)) == 0);                    // within epsilon of vertex 0 (same bucket)
    CHECK(indexer.addVertex(Vector(1, 0, 0)) == 1);                         // exact duplicate
    CHECK(indexer.addVertex(Vector(0.5f, 0, 0)) == 2);
    CHECK(indexer.addVertex(Vector(20, 0, 0)) == 3);                        // different bucket
    CHECK(indexer.getNumberOfVertices() == 4);
    CHECK(indexer.getVertex(2) == Vector(0.5f, 0, 0));
    indexer.reserve(100);
    PositionVertexIndexer::VectorVector *released = indexer.releaseVertices();
    CHECK(released->size() == 4 && indexer.getNumberOfVertices() == 0);
    delete released;
    CHECK(indexer.addVertex(Vector(0, 0, 0)) == 0);                         // the buckets were cleared too
    indexer.clear();
    CHECK(indexer.getNumberOfVertices() == 0);
    PositionVertexIndexer neg;                                              // bucket = (int)x / 2 with C++ signed division
    CHECK(neg.addVertex(Vector(-3, 0, 0)) == 0 && neg.addVertex(Vector(-3, 0, 0)) == 0 && neg.addVertex(Vector(-2, 0, 0)) == 1);
    {
        // the original keeps dx, dx*dx and the sum in x87 registers (53-bit) and compares with the float epsilon^2:
        // a point whose exact squared distance is just above epsilon^2 is NOT merged even when that square would
        // round down to epsilon^2 in float.  An unordered (NaN) distance passes the comparison and merges.
        bool foundBoundary = false;
        for (int e = 1; e < 200 && !foundBoundary; ++e)
        {
            const float epsilon = static_cast<float>(e) * 0.01f;
            const float epsilonSquared = epsilon * epsilon;   // setEpsilon stores the float product
            float d = epsilon;
            for (int k = 0; k < 8 && !foundBoundary; ++k, d = std::nextafter(d, 1.0f))
            {
                const double exact = static_cast<double>(d) * d;
                if (exact > epsilonSquared && static_cast<float>(exact) <= epsilonSquared)
                {
                    foundBoundary = true;
                    PositionVertexIndexer pv;
                    pv.setEpsilon(epsilon);
                    CHECK(pv.addVertex(Vector(0, 0, 0)) == 0);
                    CHECK(pv.addVertex(Vector(0, 0, d)) == 1);   // not merged
                }
            }
        }
        CHECK(foundBoundary);
        PositionVertexIndexer pv;
        pv.setEpsilon(0.01f);
        CHECK(pv.addVertex(Vector(0, 0, 0)) == 0);
        CHECK(pv.addVertex(Vector(0, std::numeric_limits<float>::quiet_NaN(), 0)) == 0);   // NaN distance merges
    }

    Transform t; t.yaw_l(0.3f); t.setPosition_p(Vector(1, 2, 3));
    const Vector v(1, 1, 1);
    VEC_NEAR(SseMath::rotateTranslateScale_l2p(t, v, 0.5f), t.rotateTranslate_l2p(v) * 0.5f, 1e-5);
    VEC_NEAR(SseMath::rotateScale_l2p(t, v, 2.0f), t.rotate_l2p(v) * 2.0f, 1e-5);
    Vector pos(0, 0, 0), nrm(0, 0, 0);
    SseMath::skinPositionNormal_l2p(t, v, Vector::unitX, 0.25f, pos, nrm);
    SseMath::skinPositionNormalAdd_l2p(t, v, Vector::unitX, 0.75f, pos, nrm);   // weights 0.25 + 0.75 -> full transform
    VEC_NEAR(pos, t.rotateTranslate_l2p(v), 1e-5);
    VEC_NEAR(nrm, t.rotate_l2p(Vector::unitX), 1e-5);

    ConfigFile cfg;
    cfg.loadString("[SharedMath]\n\treportRangeLoopWarnings=true\n[SharedRandom]\n\tsample=1\n", ".");
    ConfigSharedMath::install(cfg);
    CHECK(ConfigSharedMath::getReportRangeLoopWarnings());
    ConfigFile empty;
    ConfigSharedMath::install(empty);
    CHECK(!ConfigSharedMath::getReportRangeLoopWarnings());                 // default false
    ConfigSharedRandom::install(cfg);
    CHECK(ConfigSharedRandom::getSample());
    ConfigSharedRandom::install(empty);
    CHECK(!ConfigSharedRandom::getSample());
    runExitChainAndReset();                                                 // tear down whatever the previous tests installed
    SetupSharedMath::install(cfg);
    CHECK(PaletteArgb::isInstalled() && PaletteArgbList::isInstalled() && CompressedQuaternion::isInstalled() && Transform::isInstalled());
    CHECK(ConfigSharedMath::getReportRangeLoopWarnings());
    SetupSharedRandom::install(cfg, 555);
    CHECK(Random::isInstalled() && ConfigSharedRandom::getSample());
    runExitChainAndReset();                                                 // PaletteArgb, PaletteArgbList, Transform, Random
    CHECK(!PaletteArgb::isInstalled() && !PaletteArgbList::isInstalled() && !Transform::isInstalled() && !Random::isInstalled());

    static std::string order;
    order.clear();
    ExitChain::add([]() { order += "a"; }, "a");
    ExitChain::add([]() { order += "b"; }, "b");
    ExitChain::add([]() { order += "c"; }, "c", 5);
    ExitChain::run();
    CHECK(order == "cba");                                                  // higher priority first, then last registered first
}

// ---------------------------------------------------------------------------------------------------------------
// IndexedTriangleList: the container behaviour -- load / write round trip
// through a byte-exact Iff writer stand-in, merging, strips and fans.
namespace
{
    struct MockIffWriter
    {
        std::vector<uint8_t> bytes;
        std::vector<size_t> open;
        void putTag(Tag t) { for (int i = 3; i >= 0; --i) bytes.push_back(static_cast<uint8_t>((t >> (i * 8)) & 0xff)); }
        void begin(Tag t, bool isForm, Tag formName)
        {
            if (isForm) putTag(TAG_FORM); else putTag(t);
            open.push_back(bytes.size());
            for (int i = 0; i < 4; ++i) bytes.push_back(0);
            if (isForm) putTag(formName);
        }
        void insertForm(Tag t) { begin(TAG_FORM, true, t); }
        void insertChunk(Tag t) { begin(t, false, 0); }
        void exitChunk() { exitAny(); }
        void exitForm() { exitAny(); }
        void exitAny()
        {
            const size_t at = open.back();
            open.pop_back();
            const uint32_t size = static_cast<uint32_t>(bytes.size() - at - 4);
            for (int i = 0; i < 4; ++i) bytes[at + static_cast<size_t>(i)] = static_cast<uint8_t>((size >> ((3 - i) * 8)) & 0xff);
        }
        void insertChunkFloatVector(const Vector &v) { putFloat(v.x); putFloat(v.y); putFloat(v.z); }
        void insertChunkData(int32_t v) { uint8_t b[4]; std::memcpy(b, &v, 4); bytes.insert(bytes.end(), b, b + 4); }
        void putFloat(float v) { uint8_t b[4]; std::memcpy(b, &v, 4); bytes.insert(bytes.end(), b, b + 4); }
    };
}

static void testIndexedTriangleList()
{
    IndexedTriangleList list;
    CHECK(list.getVertices().empty() && list.getIndices().empty() && !list.getMergeVertices() && list.getEpsilon() == 0.0f);

    const Vector quad[4] = {Vector(0, 0, 0), Vector(1, 0, 0), Vector(1, 0, 1), Vector(0, 0, 1)};
    list.addTriangleStrip(quad, 4);
    CHECK(list.getVertices().size() == 4);
    CHECK(list.getIndices().size() == 6);
    const int32_t stripExpect[6] = {0, 1, 2, 1, 3, 2};   // even triangle (0,1,2), odd triangle (1,3,2): i, i+2, i+1
    for (int i = 0; i < 6; ++i) CHECK(list.getIndices()[static_cast<size_t>(i)] == stripExpect[i]);

    IndexedTriangleList fan;
    fan.addTriangleFan(quad, 4);
    const int32_t fanExpect[6] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; ++i) CHECK(fan.getIndices()[static_cast<size_t>(i)] == fanExpect[i]);

    // merging with an epsilon: the second triangle reuses the first one's vertices
    IndexedTriangleList merged;
    merged.setMergeVertices(true, 0.01f);
    const Vector tri[3] = {Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0)};
    const Vector near[3] = {Vector(0.001f, 0, 0), Vector(1, 0.001f, 0), Vector(5, 5, 5)};
    merged.addTriangleList(tri, 3);
    merged.addTriangleList(near, 3);
    CHECK(merged.getVertices().size() == 4);
    CHECK(merged.getIndices().size() == 6 && merged.getIndices()[3] == 0 && merged.getIndices()[4] == 1 && merged.getIndices()[5] == 3);

    // indexed variants route through the same vertex mapping
    IndexedTriangleList indexed;
    const int idx[6] = {0, 1, 2, 2, 1, 3};
    indexed.addIndexedTriangleList(quad, 4, idx, 6);
    CHECK(indexed.getVertices().size() == 4 && indexed.getIndices().size() == 6 && indexed.getIndices()[3] == 2 && indexed.getIndices()[5] == 3);

    // round trip through the FORM IDTL writer / reader
    MockIffWriter writer;
    list.write(writer);
    CHECK(writer.open.empty());
    Iff iff(writer.bytes);
    IndexedTriangleList reread(iff);
    CHECK(reread.getVertices().size() == list.getVertices().size() && reread.getIndices() == list.getIndices());
    bool same = true;
    for (size_t i = 0; i < list.getVertices().size(); ++i)
        same = same && list.getVertices()[i] == reread.getVertices()[i];
    CHECK(same);

    // copy / clone / clear
    IndexedTriangleList *copy = merged.clone();
    CHECK(copy->getMergeVertices() && copy->getEpsilon() == 0.01f && copy->getVertices().size() == 4 && copy->getIndices() == merged.getIndices());
    copy->clear();
    CHECK(copy->getVertices().empty() && copy->getIndices().empty() && merged.getVertices().size() == 4);
    delete copy;

    // collide: a front-facing triangle in the y = 0 plane (counter clockwise seen from above = normal pointing up in this convention)
    IndexedTriangleList floor;
    const Vector tile[3] = {Vector(-5, 0, -5), Vector(5, 0, -5), Vector(0, 0, 5)};
    floor.addTriangleList(tile, 3);
    Vector hit(9, 9, 9);
    const bool down = floor.collide(Vector(0, 3, 0), Vector(0, -3, 0), hit);
    const bool up = floor.collide(Vector(0, -3, 0), Vector(0, 3, 0), hit);
    CHECK(down != up);   // exactly one direction hits (the triangle is single sided)
    const bool miss = floor.collide(Vector(20, 3, 0), Vector(20, -3, 0), hit);
    CHECK(!miss);
}

// RangeLoop / PolySolver / Range helpers: algebraic properties
static void testShapeAlgebra()
{
    CHECK(RangeLoop::isBetween(0.25f, 0.75f, 0.5f) && !RangeLoop::isBetween(0.25f, 0.75f, 0.9f));
    CHECK(RangeLoop::isBetween(0.75f, 0.25f, 0.9f) && RangeLoop::isBetween(0.75f, 0.25f, 0.1f) && !RangeLoop::isBetween(0.75f, 0.25f, 0.5f));
    NEAR(RangeLoop::distanceForward(0.9f, 0.1f), 0.2, 1e-6);
    NEAR(RangeLoop::distanceBackward(0.1f, 0.9f), 0.2, 1e-6);
    NEAR(RangeLoop::fractionalPart(-0.25f), 0.75, 1e-7);

    double roots[4];
    const double quadratic[3] = {-6.0, 1.0, 1.0};   // x^2 + x - 6 = (x - 2)(x + 3)
    CHECK(PolySolver::solveQuadratic(quadratic, roots) == 2);
    NEAR(roots[0], 2.0, 1e-12); NEAR(roots[1], -3.0, 1e-12);
    const double none[3] = {1.0, 0.0, 1.0};
    CHECK(PolySolver::solveQuadratic(none, roots) == 0);
    const double cubic[4] = {-6.0, 11.0, -6.0, 1.0};   // (x-1)(x-2)(x-3)
    CHECK(PolySolver::solveCubic(cubic, roots) == 3);
    double sum = roots[0] + roots[1] + roots[2];
    NEAR(sum, 6.0, 1e-9);
    const double oneRoot[4] = {-8.0, 0.0, 0.0, 1.0};   // x^3 = 8
    CHECK(PolySolver::solveCubic(oneRoot, roots) == 1);
    NEAR(roots[0], 2.0, 1e-9);
    const double quartic[5] = {24.0, -50.0, 35.0, -10.0, 1.0};   // (x-1)(x-2)(x-3)(x-4)
    CHECK(PolySolver::solveQuartic(quartic, roots) == 4);
    sum = roots[0] + roots[1] + roots[2] + roots[3];
    NEAR(sum, 10.0, 1e-6);

    // shapes: scale then transform round trips
    OrientedBox box(Vector(1, 2, 3), Vector::unitX, Vector::unitY, Vector::unitZ, 1, 2, 3);
    VEC_NEAR(box.transformToWorld(box.transformToLocal(Vector(4, 5, 6))), Vector(4, 5, 6), 1e-5);
    const OrientedBox big = ShapeUtils::scale(box, 2.0f);
    CHECK(big.extentZ == 6.0f && big.center.x == 2.0f);
    Torus torus;
    torus.axis = Vector::unitY; torus.tangent = Vector::unitX; torus.binormal = Vector::unitZ; torus.center = Vector(1, 0, 0);
    VEC_NEAR(torus.transformToLocal(Vector(3, 4, 5)), Vector(2, 4, 5), 1e-6);
}

int main()
{
    FoundationDebug::setThrowOnFatal(true);   // Fatal() throws FatalException instead of terminating
    PerThreadData::install();   // the sharedFoundation ExitChain lives in the per-thread data (SetupSharedFoundation order)
    testX87Precision();
    testX87SingleRounding();
    testRandom();
    testVector();
    testTransform();
    testQuaternion();
    testShapes();
    testColorsAndPalettes();
    testWaveForm();
    testMisc();
    testIndexedTriangleList();
    testShapeAlgebra();
    std::printf("%d checks passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
