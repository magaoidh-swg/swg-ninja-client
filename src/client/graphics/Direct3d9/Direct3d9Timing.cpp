// measurement only: see Direct3d9Timing.h and RenderTimingApi.h.
// Direct3d9Timing.cpp
//
#include "Direct3d9Timing.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdlib>

namespace Direct3d9
{
    namespace Timing
    {
        bool on = false;

        namespace
        {
            long long s_ticks[RenderTimingApi::P_count] = {};
            unsigned s_calls[RenderTimingApi::P_count] = {};
        }

        void readEnvironment()
        {
            const char *const breakdown = std::getenv("SWG_W34_02_BREAKDOWN");
            const char *const statistics = std::getenv("SWG_W33_01_STATS");
            on = breakdown && breakdown[0] == '1' && breakdown[1] == 0 && statistics && std::atof(statistics) > 0.0;
        }

        long long now()
        {
            LARGE_INTEGER counter;
            QueryPerformanceCounter(&counter);
            return counter.QuadPart != 0 ? counter.QuadPart : 1;
        }

        void add(RenderTimingApi::Part part, long long started)
        {
            s_ticks[part] += now() - started;
            ++s_calls[part];
        }

        int copy(long long *ticks, unsigned *calls, int count)
        {
            if (!ticks || !calls)
                return -1;
            for (int i = 0; i < count && i < RenderTimingApi::P_count; ++i)
            {
                ticks[i] = s_ticks[i];
                calls[i] = s_calls[i];
            }
            return RenderTimingApi::P_count;
        }
    }
}

// Diagnostic export, not in the original: the plugin's part timers (RenderTimingApi.h), all zero unless the breakdown is on.
extern "C" __declspec(dllexport) int __cdecl Recon_GetRenderTimings(long long *ticks, unsigned *calls, int count)
{
    return Direct3d9::Timing::copy(ticks, calls, count);
}
