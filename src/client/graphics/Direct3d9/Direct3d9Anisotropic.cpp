// no original counterpart: anisotropic minification for the textures of 3D world surfaces in recon_s207_r.dll
//         ([ClientImprovements] anisotropicFiltering).
// Direct3d9Anisotropic.cpp
//
// The plugin side of AnisotropicFiltering.h: the key (read at install through the exe's ConfigFile exports, as Direct3d9Ex.cpp reads its keys), the level the
// device allows (after GetDeviceCaps), the hook of the stage builder of Direct3d9_StaticShaderData (Direct3d9Shader.cpp) and the log lines.
//
// With the key off ([ClientImprovements] anisotropicFiltering=0 or 1, or enabled=0), and on a device without anisotropic minification, `level` stays 0: the
// stage builder does not call adjustStage, nothing is counted and nothing is reported -- the v1.0 path, call for call (tests/w33_07: the shader population against the ORIGINAL s207_r.dll on a device that has
// anisotropic filtering).  With the key on, a stage that qualifies gets D3DSAMP_MINFILTER = D3DTEXF_ANISOTROPIC and D3DSAMP_MAXANISOTROPY = level in its sampler
// state list; applyStage and the sampler cache of the render state layer then work on those final values as on any other.
#include "Direct3d9Internal.h"
#include "AnisotropicFiltering.h"

#include <cstdio>
#include <cstring>

namespace Direct3d9
{
    namespace Anisotropic
    {
        unsigned level = 0;
    }
}

namespace
{
    using namespace Direct3d9;

    bool s_enabled = true;                                      // [ClientImprovements] enabled
    int s_requested = AnisotropicFiltering::cms_defaultLevel;   // [ClientImprovements] anisotropicFiltering
    unsigned s_counts[AnisotropicFiltering::V_count] = {};

    void report(const char *format, ...)
    {
        va_list ap;
        va_start(ap, format);
        improvementReportV("anisotropicFiltering", format, ap);  // the plugin's one improvement log line (Direct3d9Support.cpp)
        va_end(ap);
    }
}

namespace Direct3d9
{
    namespace Anisotropic
    {
        void readConfig()
        {
            s_enabled = svc.getKeyBool ? svc.getKeyBool("ClientImprovements", "enabled", true) : true;
            s_requested = svc.getKeyInt ? svc.getKeyInt("ClientImprovements", "anisotropicFiltering", AnisotropicFiltering::cms_defaultLevel)
                                        : AnisotropicFiltering::cms_defaultLevel;
            level = 0;
            std::memset(s_counts, 0, sizeof(s_counts));
        }

        void deviceCreated()
        {
            const bool minifies = (caps.TextureFilterCaps & AnisotropicFiltering::cms_capsMinifyAnisotropic) != 0;
            level = AnisotropicFiltering::levelFor(s_enabled, s_requested, static_cast<unsigned>(caps.MaxAnisotropy), minifies);
            // Only an active improvement reports: with the key off, and on a device without anisotropic minification (the key asked for it, the device
            // cannot: Recon_GetAnisotropicFiltering answers level 0), the plugin's service calls are the original's (tests/w31_03 d3d9ex mock: a plain
            // device's trace has no improvement line).  The exe's start-up line names the requested level in every case.
            if (level == 0)
                return;
            report("%ux (asked %d, the device allows %lu): mipmapped 2D textures of depth tested passes; lookup, cube, global and UI textures keep their filters",
                   level, s_requested, static_cast<unsigned long>(caps.MaxAnisotropy));
        }

        void adjustStage(std::vector<std::pair<unsigned, unsigned>> &samplerStates, const AnisotropicFiltering::Stage &facts)
        {
            const AnisotropicFiltering::Verdict verdict = AnisotropicFiltering::classify(facts);
            ++s_counts[verdict];
            if (verdict != AnisotropicFiltering::V_anisotropic)
                return;
            for (size_t i = 0; i < samplerStates.size(); ++i)
            {
                if (samplerStates[i].first == AnisotropicFiltering::cms_samplerMinFilter)
                    samplerStates[i].second = AnisotropicFiltering::cms_filterAnisotropic;
                else if (samplerStates[i].first == AnisotropicFiltering::cms_samplerMaxAnisotropy)
                    samplerStates[i].second = level;
            }
        }

        void removeDevice()
        {
            if (level == 0)
                return;
            char text[400];
            int used = _snprintf(text, sizeof(text) - 1, "stages anisotropic %u; original filters:", s_counts[AnisotropicFiltering::V_anisotropic]);
            for (int v = 1; v < AnisotropicFiltering::V_count && used > 0 && used < static_cast<int>(sizeof(text)) - 40; ++v)
            {
                const int n = _snprintf(text + used, sizeof(text) - 1 - static_cast<size_t>(used), "%s %s %u", v == 1 ? "" : ",",
                                        AnisotropicFiltering::verdictName(static_cast<AnisotropicFiltering::Verdict>(v)), s_counts[v]);
                if (n < 0) break;
                used += n;
            }
            text[sizeof(text) - 1] = 0;
            report("%s", text);
        }

        unsigned statistics(unsigned *counts, int count)
        {
            for (int i = 0; counts && i < count; ++i)
                counts[i] = i < AnisotropicFiltering::V_count ? s_counts[i] : 0u;
            return level;
        }
    }
}
