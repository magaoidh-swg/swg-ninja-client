// less CPU work per frame for drawing: the device calls of recon_s207_r.dll that would
// hand Direct3D exactly the value the device already holds are not made.
// Direct3d9StateCache.h
//
//
// The counters (RenderStatisticsApi.h) run on both paths (an increment each); Recon_GetRenderStatistics (Direct3d9StateCache.cpp) hands them to the engine's
// statistics line (RenderCpuStatistics.h, SWG_W33_01_STATS).  With the key off the plugin makes exactly the v1.0 calls.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_STATECACHE_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_STATECACHE_H

#include "RenderStatisticsApi.h"

#include <cstdint>

namespace Direct3d9
{
    namespace StateCache
    {
        // [ClientImprovements] enabled && fastRendering, read by installDevice before the render state layer is initialised
        extern bool active;
        void readConfig();
        // the device's state is unknown from here on (install, before / after a Reset or ResetEx, remove): the next call of every kind reaches the device
        void invalidate();

        // true when the call must reach the device (always on the v1.0 path); updates the shadow on the improved path
        bool vertexConstantsChange(unsigned reg, const float *data, unsigned count4);
        bool pixelConstantsChange(unsigned reg, const float *data, unsigned count4);
        bool vertexDeclarationChanges(const void *declaration);
        // a pass of the plugin's own set another declaration (the scene target's hand-back, Direct3d9SceneTarget.h): the next one reaches the device
        void forgetDeclaration();
        // the declaration the device holds, when known (every SetVertexDeclaration of the plugin goes through vertexDeclarationChanges, on both paths)
        bool knownDeclaration(const void *&declaration);

        using RenderStatisticsApi::Counter;
        extern uint32_t counters[RenderStatisticsApi::C_count];
        inline void count(Counter counter) { ++counters[counter]; }
        inline void count(Counter counter, uint32_t amount) { counters[counter] += amount; }
    }
}

#endif
