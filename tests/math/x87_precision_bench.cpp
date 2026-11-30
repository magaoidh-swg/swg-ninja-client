// x87_precision_bench.cpp -- microbenchmark of the X87::Rounder construction cost.
//
// X87::Rounder used to ask the CRT for the control word on every construction (swgTestControlfp(&cw, 0, 0): a call chain that also reads and merges
// the SSE control register), and Rounder is constructed in hot paths such as Vector::normalize.  The control word is now read with one fnstcw.
// This benchmark times Vector::normalize-shaped code with both constructions and requires the fnstcw one not to be slower (the ratio limit is generous
// so a loaded machine cannot make it flaky; the measured ratio is printed).  It also proves the two agree on what they read.
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86)
#include "X87Precision.h"
#include "Vector.h"

#include <float.h>
#include <algorithm>
#include <chrono>
#include <cstdio>

namespace
{
    // the earlier construction of X87::Rounder
    struct CrtRounder
    {
        CrtRounder()
        {
            unsigned int cw = 0;
            swgTestControlfp(&cw, 0, 0);
            m_pc24 = (cw & _MCW_PC) == _PC_24;
        }
        double operator()(double v) const { return m_pc24 ? static_cast<double>(static_cast<float>(v)) : v; }
        bool m_pc24;
    };

    template <class R>
    __declspec(noinline) bool normalizeWith(Vector &v)
    {
        const R r;
        const double mag = r(std::sqrt(r(r(r(static_cast<double>(v.z) * v.z) + r(static_cast<double>(v.x) * v.x)) + r(static_cast<double>(v.y) * v.y))));
        if (mag < 1.0e-5)
            return false;
        const double inv = r(1.0 / mag);
        v.x = static_cast<float>(r(inv * v.x));
        v.y = static_cast<float>(r(inv * v.y));
        v.z = static_cast<float>(r(inv * v.z));
        return true;
    }

    template <class R>
    double nanosecondsPerCall(int calls)
    {
        double best = 1e30;
        for (int run = 0; run < 9; ++run)
        {
            Vector v(1.0f, 2.0f, 3.0f);
            const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < calls; ++i)
            {
                normalizeWith<R>(v);
                v.x += 1.0f;                 // keep the work data dependent
            }
            const std::chrono::steady_clock::time_point t1 = std::chrono::steady_clock::now();
            best = std::min(best, std::chrono::duration<double, std::nano>(t1 - t0).count() / calls);
        }
        return best;
    }
}

int main()
{
    int failures = 0;

    // both constructions must read the same precision in each setting
    unsigned int old = 0;
    swgTestControlfp(&old, 0, 0);
    const unsigned int modes[2] = { _PC_53, _PC_24 };
    for (int i = 0; i < 2; ++i)
    {
        unsigned int ignored = 0;
        swgTestControlfp(&ignored, modes[i], _MCW_PC);
        const bool fast = X87::precision24();
        const bool crt = CrtRounder().m_pc24;
        std::printf("precision control %s: fnstcw says %s, _controlfp_s says %s\n", i == 0 ? "PC_53" : "PC_24", fast ? "24" : "53", crt ? "24" : "53");
        if (fast != crt || fast != (i == 1))
            ++failures;
    }

    const int calls = 2000000;
    double crtNs = 0.0, fastNs = 0.0;
    for (int i = 0; i < 2; ++i)
    {
        unsigned int ignored = 0;
        swgTestControlfp(&ignored, modes[i], _MCW_PC);
        crtNs = nanosecondsPerCall<CrtRounder>(calls);
        fastNs = nanosecondsPerCall<X87::Rounder>(calls);
        const double ratio = fastNs / crtNs;
        std::printf("%s: _controlfp_s Rounder %.2f ns/call, fnstcw Rounder %.2f ns/call (ratio %.2f)\n", i == 0 ? "PC_53" : "PC_24", crtNs, fastNs, ratio);
#if defined(NDEBUG)
        if (ratio > 1.25)
        {
            std::printf("FAIL: the fnstcw Rounder is slower than the _controlfp_s one\n");
            ++failures;
        }
#else
        // the timing claim is about optimised code; in a Debug build (no inlining, /RTC) the ratio is printed but not required
        std::printf("  (Debug build: the timing ratio is not checked)\n");
#endif
    }
    unsigned int ignored = 0;
    swgTestControlfp(&ignored, old, _MCW_PC);
    std::printf("x87_precision_bench: %d failures\n", failures);
    return failures ? 1 : 0;
}
