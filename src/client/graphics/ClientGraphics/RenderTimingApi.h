// RenderTimingApi.h -- measurement only: where the graphics plugin's time goes, for the breakdown of
// RenderCpuStatistics (SWG_W34_02_BREAKDOWN=1).
#ifndef SWG_CLIENT_GRAPHICS_RENDERTIMINGAPI_H
#define SWG_CLIENT_GRAPHICS_RENDERTIMINGAPI_H

namespace RenderTimingApi
{
    // inclusive QueryPerformanceCounter ticks and calls of the plugin's parts since it was loaded
    enum Part
    {
        P_setStaticShader,           // Gl_api slot 43: the whole call
        P_implementationPass,        // ShaderImplementationData::applyPass: the pass' render states and pixel shader
        P_staticShaderPass,          // StaticShaderData::applyPass: vertex shader, material / texture factor constants, stages
        P_stages,                    // its texture stages
        P_prepareDraw,               // the draw prologue of every draw (lights, matrices, alpha fade states)
        P_updateLights,              // its light selection and upload
        P_setObjectToWorld,          // Gl_api setObjectToWorldTransformAndScale
        P_setLights,                 // Gl_api setLights
        P_skinning,                  // beginSkinnedDraw / resumeSkinnedDraw / endSkinnedDraw
        P_deviceSetRenderState,      // the Direct3D calls themselves (the runtime and the driver)
        P_deviceSetSamplerState,
        P_deviceSetTexture,
        P_deviceSetVertexShader,
        P_deviceSetPixelShader,
        P_deviceSetVertexShaderConstant,
        P_deviceSetPixelShaderConstant,
        P_deviceSetVertexDeclaration,
        P_deviceSetStreamSource,
        P_deviceSetIndices,
        P_deviceDraw,
        P_materializeTexture,        // the first bind of a 9Ex texture creates and fills its D3DPOOL_DEFAULT copy (Ex::materializeTexture)
        P_sceneComposite,            // the scene target's composite, the post pass inside it included
        P_softShadowPasses,          // the soft shadows' passes of a marked quad
        P_postPass,                  // the scene target's post pass (SMAA)
        P_count
    };

    inline const char *partName(int part)
    {
        static const char *const s_names[P_count] = {
            "plugin.setStaticShader", "plugin.implementationPass", "plugin.staticShaderPass", "plugin.stages", "plugin.prepareDraw", "plugin.updateLights",
            "plugin.setObjectToWorld", "plugin.setLights", "plugin.skinning",
            "device.SetRenderState", "device.SetSamplerState", "device.SetTexture", "device.SetVertexShader", "device.SetPixelShader",
            "device.SetVertexShaderConstantF", "device.SetPixelShaderConstantF", "device.SetVertexDeclaration", "device.SetStreamSource", "device.SetIndices",
            "device.Draw", "plugin.materializeTexture", "plugin.sceneComposite", "plugin.softShadowPasses", "plugin.postPass" };
        return part >= 0 && part < P_count ? s_names[part] : "?";
    }

    // copies min(count, P_count) totals into ticks / calls and returns P_count (-1 for null arrays); 0 parts are timed unless the breakdown is on.
    // The engine accepts any answer above 0 and prints min(answer, its P_count) parts (a plugin of another build may time fewer).
    typedef int (__cdecl *GetRenderTimingsFunction)(long long *ticks, unsigned *calls, int count);
}

#define SWG_RENDER_TIMINGS_EXPORT "Recon_GetRenderTimings"

#endif
