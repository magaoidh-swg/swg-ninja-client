// BatchShadowStatistics.h -- new code, no counterpart in the original: the CPU time of the skeletal batch renderer and of the shadow volumes per frame, for the measurement
// of [ClientImprovements] gpuBatchSkinning and cachedShadowVolumes.
//
#ifndef SWG_CLIENT_GRAPHICS_BATCHSHADOWSTATISTICS_H
#define SWG_CLIENT_GRAPHICS_BATCHSHADOWSTATISTICS_H

#include <cstdint>

namespace BatchShadowStatistics
{
    enum Timer
    {
        T_batchQueue,
        T_batchDraw,
        T_shadowExtrude,
        T_shadowAdd,
        T_count
    };

    enum Counter
    {
        C_batchAppearances,          // appearances that queued anything (both paths)
        C_batchGpuAppearances,       //   of those: drawn on the GPU path
        C_batchGpuDraws,             //   GPU draw calls (an appearance needs more than one when its primitives use more bones than one palette holds)
        C_batchGpuPrimitives,
        C_batchGpuVertices,
        C_batchCpuPrimitives,        // primitives filled and drawn by the CPU path (the original code)
        C_batchCpuVertices,
        C_batchGroupBuilds,          // GPU vertex / index buffers of an appearance (re)built
        C_batchFallbacks,            // appearances the GPU path handed to the CPU path this frame (the reasons are in the at-exit line)
        C_shadowPrimitives,          // primitive extrusions
        C_shadowSameDirection,       //   the direction of the last frame: no face test computed
        C_shadowNearFaces,           //   only the faces near the light's terminator tested
        C_shadowAllFaces,            //   every face tested (first use, the geometry changed or the light moved too far)
        C_shadowEdgesRebuilt,        //   the cap lists and silhouette edges rebuilt (some face changed sides)
        C_shadowUncached,            //   the original path (the cache off, or a primitive whose edges could overflow an edge buffer)
        C_shadowFaceTests,           // face dot products computed (the original computes one per face and frame)
        C_shadowAnimatingKept,       // animating addPrimitive calls with the positions of the last call: the face normals kept
        C_count
    };

    // SWG_W34_03_STATS=<seconds> (> 0) was in the environment at the first call
    bool isEnabled();

    // QueryPerformanceCounter now (only call it when isEnabled())
    int64_t now();
    void addTime(Timer timer, int64_t started);
    void add(Counter counter, unsigned n = 1);

    // the A/B measurement (SWG_W34_03_ALTERNATE=1 with the statistics): 0 = the improvements are switched off for this window, 1 = on; -1 = no alternation
    int alternatePhase();

    // the switches the line reports (-1 = not configured yet): the batch renderer and the shadow volumes set them at install
    void setConfigured(int gpuBatchSkinning, int cachedShadowVolumes);

    // one frame was presented (Graphics::present): adds it, writes the line when the interval is over
    void endFrame();

    class Scope
    {
    public:
        explicit Scope(Timer timer) : m_timer(timer), m_started(isEnabled() ? now() : 0) {}
        ~Scope()
        {
            if (m_started != 0)
                addTime(m_timer, m_started);
        }
        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;
    private:
        Timer   m_timer;
        int64_t m_started;
    };
}

#endif
