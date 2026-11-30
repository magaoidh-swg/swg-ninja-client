// see Direct3d9StateCache.h.
// Direct3d9StateCache.cpp
//
#include "Direct3d9Internal.h"
#include "Direct3d9StateCache.h"

#include <cstring>

namespace Direct3d9
{
    namespace StateCache
    {
        using namespace RenderStatisticsApi;

        bool active = false;
        uint32_t counters[C_count];

        namespace
        {
            // Direct3D 9: 256 vertex shader constants on every device the engine runs its vertex programs on (the GPU skinning palette ends at c254); the
            // pixel shader constants of ps_3_0 go up to 224.  A call beyond the shadow reaches the device and forgets the registers it covers.
            const unsigned kVertexRegisters = 256;
            const unsigned kPixelRegisters = 224;

            struct ConstantShadow
            {
                uint32_t bits[kVertexRegisters][4];
                uint32_t generation[kVertexRegisters];       // a register is known when its generation is the current one
            };
            ConstantShadow s_vertex;
            ConstantShadow s_pixel;
            uint32_t s_generation = 1;                       // 0 = never known

            const void *s_declaration = nullptr;
            bool s_declarationKnown = false;

            // false (leave the call out) when every register of the range is known and holds these bits; otherwise the shadow takes the new bits
            bool constantsChange(ConstantShadow &shadow, unsigned registers, unsigned reg, const float *data, unsigned count4)
            {
                if (count4 == 0 || !data || reg >= registers || count4 > registers - reg)
                {
                    for (unsigned i = reg; i < registers && i - reg < count4; ++i)
                        shadow.generation[i] = 0;
                    return true;
                }
                const uint32_t *source = reinterpret_cast<const uint32_t *>(data);
                bool same = true;
                for (unsigned i = 0; i < count4; ++i)
                {
                    if (shadow.generation[reg + i] != s_generation || std::memcmp(shadow.bits[reg + i], source + 4 * i, 16) != 0)
                    {
                        same = false;
                        break;
                    }
                }
                if (same)
                    return false;
                std::memcpy(shadow.bits[reg], source, 16u * count4);
                for (unsigned i = 0; i < count4; ++i)
                    shadow.generation[reg + i] = s_generation;
                return true;
            }
        }

        void readConfig()
        {
            // enabled && fastRendering, both default 1 (the plugin's one reader, improvementOn in Direct3d9Support.cpp)
            active = improvementOn("fastRendering");
            invalidate();
        }

        void invalidate()
        {
            if (++s_generation == 0)                         // (never in practice) a wrapped generation would make stale registers look known
            {
                std::memset(s_vertex.generation, 0, sizeof(s_vertex.generation));
                std::memset(s_pixel.generation, 0, sizeof(s_pixel.generation));
                s_generation = 1;
            }
            s_declaration = nullptr;
            s_declarationKnown = false;
        }

        // improvement ([ClientImprovements] shadowSoftness, Direct3d9SoftShadows.cpp): the soft passes set a declaration of their own behind this shadow
        // and put the one it names back afterwards
        bool knownDeclaration(const void *&declaration)
        {
            declaration = s_declaration;
            return s_declarationKnown;
        }

        bool vertexConstantsChange(unsigned reg, const float *data, unsigned count4)
        {
            if (active && !constantsChange(s_vertex, kVertexRegisters, reg, data, count4))
            {
                count(C_skippedVertexConstantCalls);
                count(C_skippedVertexConstantRegisters, count4);
                return false;
            }
            count(C_vertexConstantCalls);
            count(C_vertexConstantRegisters, count4);
            return true;
        }

        bool pixelConstantsChange(unsigned reg, const float *data, unsigned count4)
        {
            if (active && !constantsChange(s_pixel, kPixelRegisters, reg, data, count4))
            {
                count(C_skippedPixelConstantCalls);
                count(C_skippedPixelConstantRegisters, count4);
                return false;
            }
            count(C_pixelConstantCalls);
            count(C_pixelConstantRegisters, count4);
            return true;
        }

        void forgetDeclaration()
        {
            s_declaration = nullptr;
            s_declarationKnown = false;
        }

        bool vertexDeclarationChanges(const void *declaration)
        {
            if (active && s_declarationKnown && s_declaration == declaration)
            {
                count(C_skippedVertexDeclaration);
                return false;
            }
            count(C_vertexDeclaration);
            s_declaration = declaration;
            s_declarationKnown = true;
            return true;
        }
    }
}

// Diagnostic export, not in the original: the plugin's device calls since it was loaded (RenderStatisticsApi.h) and whether
// [ClientImprovements] fastRendering is active.
extern "C" __declspec(dllexport) int __cdecl Recon_GetRenderStatistics(unsigned *values, int count, int *fastRendering)
{
    using namespace Direct3d9::StateCache;
    if (fastRendering)
        *fastRendering = active ? 1 : 0;
    if (!values)
        return -1;
    for (int i = 0; i < count && i < RenderStatisticsApi::C_count; ++i)
        values[i] = counters[i];
    return RenderStatisticsApi::C_count;
}

// Measurement export, not in the original: switches the improvement for the next frames (the A/B measurement of SWG_W33_01_ALTERNATE,
// RenderCpuStatistics.h, which flips it between two statistics windows of the same run, so both settings see the same scene and the same load of the machine).
// The shadow is forgotten, so the first calls after the switch reach the device.  Nothing else calls it.
extern "C" __declspec(dllexport) void __cdecl Recon_SetFastRenderingForMeasurement(int on)
{
    Direct3d9::StateCache::active = on != 0;
    Direct3d9::StateCache::invalidate();
}
