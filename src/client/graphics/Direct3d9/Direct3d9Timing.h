// measurement only: the plugin's part timers (RenderTimingApi.h).
// Direct3d9Timing.h
//
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_TIMING_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_TIMING_H

#include "RenderTimingApi.h"

namespace Direct3d9
{
    namespace Timing
    {
        extern bool on;
        void readEnvironment();
        long long now();
        void add(RenderTimingApi::Part part, long long started);

        class Scope
        {
        public:
            explicit Scope(RenderTimingApi::Part part, bool when = true) : m_part(part), m_started(on && when ? now() : 0) {}
            ~Scope()
            {
                if (m_started != 0)
                    add(m_part, m_started);
            }
            Scope(const Scope &) = delete;
            Scope &operator=(const Scope &) = delete;
        private:
            RenderTimingApi::Part m_part;
            long long m_started;
        };
    }
}

#endif
