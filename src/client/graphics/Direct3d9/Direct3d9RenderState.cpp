// device state caches of s207_r.dll (render state, texture stage state, sampler state, streams, shader constants)
// Direct3d9RenderState.cpp
//
// setRenderState (uncached store), initRenderStateLayer, shutdownRenderStateLayer, setTextureStageState, uploadDefaultShaderConstants,
// unbindDeviceResources, restoreRenderStates, setSamplerState, setStreamSourceRaw, setTextureStage, clearTextureReferences,
// setVertexShaderConstantF, setPixelShaderConstantF and the "current shader" resets.
//
// Improvement: every device call here is counted (RenderStatisticsApi.h); with [ClientImprovements] fastRendering the shader constant setters
// leave out a call whose registers already hold its values (Direct3d9StateCache.h), and the state layer's init / unbind / restore forget that shadow.
//
// The original keeps one cache entry per (render state / texture stage state / sampler state); a call only reaches Direct3D when the
// value differs, except the uncached setters used to (re)initialise state. The tables are in
// Direct3d9RenderStateTables.inc.  Improvement: setTextureStage creates a Direct3D 9Ex texture's device copy on its first bind (Direct3d9Ex.h).
// Improvement: with the scene target active (Direct3d9SceneTarget.h) the bloom's scene texture is bound as its proxy, and the proxy goes with the texture.
#include "Direct3d9Internal.h"
#include "Direct3d9Ex.h"
#include "Direct3d9SceneTarget.h"
#include "Direct3d9StateCache.h"
#include "Direct3d9Timing.h"              // the breakdown timers (measurement only)

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "Direct3d9RenderStateTables.inc"

namespace Direct3d9
{
    unsigned renderStateCache[256];
    unsigned textureStageCache[8][33];
    unsigned samplerCache[16][14];
    const void *boundTexture[16];
    int streamCount = 0;
    StreamSource *streamCache = nullptr;
    IDirect3DIndexBuffer9 *currentIndexBuffer = nullptr;
    void *currentVertexDeclaration = nullptr;  // read by setVertexBuffer, never assigned by the original either
    void *currentVertexShader = nullptr;
    void *currentPixelShader = nullptr;
    const void *currentShaderImplementation = nullptr;
    int currentShaderImplementationPass = -1;
    const void *currentStaticShader = nullptr;
    int currentStaticShaderPass = -1;

    void setRenderState(unsigned state, unsigned value)
    {
        renderStateCache[state] = value;
        StateCache::count(RenderStatisticsApi::C_renderState);
        const Timing::Scope timing(RenderTimingApi::P_deviceSetRenderState);   // measurement only
        const HRESULT hr = renderDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(state), value);
        if (FAILED(hr)) fatalHr("Failed to set renderstate %d", hr);
    }

    void setTextureStageState(int stage, int type, unsigned value)
    {
        textureStageCache[stage][type] = value;
        StateCache::count(RenderStatisticsApi::C_textureStageState);
        const HRESULT hr = renderDevice->SetTextureStageState(static_cast<DWORD>(stage), static_cast<D3DTEXTURESTAGESTATETYPE>(type), value);
        if (FAILED(hr)) fatalHr("Failed to set texturestagestate %d", hr);
    }

    void setSamplerState(int sampler, int type, unsigned value)
    {
        samplerCache[sampler][type] = value;
        StateCache::count(RenderStatisticsApi::C_samplerState);
        const Timing::Scope timing(RenderTimingApi::P_deviceSetSamplerState);   // measurement only
        const HRESULT hr = renderDevice->SetSamplerState(static_cast<DWORD>(sampler), static_cast<D3DSAMPLERSTATETYPE>(type), value);
        if (FAILED(hr)) fatalHr("SetSamplerState faile %d", hr);
    }

    // the capability test is a constant `true` in the vsps plugin
    void setVertexShaderConstantF(unsigned reg, const float *data, unsigned count4)
    {
        if (!StateCache::vertexConstantsChange(reg, data, count4))          // the registers already hold these values (always made with the key off)
            return;
        const Timing::Scope timing(RenderTimingApi::P_deviceSetVertexShaderConstant);   // measurement only
        const HRESULT hr = renderDevice->SetVertexShaderConstantF(reg, data, count4);
        if (FAILED(hr)) fatalHr("SetVertexShaderConstantF failed %d", hr);
    }

    void setPixelShaderConstantF(unsigned reg, const float *data, unsigned count4)
    {
        if (!StateCache::pixelConstantsChange(reg, data, count4))
            return;
        const Timing::Scope timing(RenderTimingApi::P_deviceSetPixelShaderConstant);   // measurement only
        const HRESULT hr = renderDevice->SetPixelShaderConstantF(reg, data, count4);
        if (FAILED(hr)) fatalHr("SetPixelShaderConstant failed %d", hr);
    }

    void setStreamSourceRaw(int stream, void *vb, unsigned offset, unsigned stride)
    {
        streamCache[stream].vertexBuffer = vb;
        streamCache[stream].offset = static_cast<int>(offset);
        streamCache[stream].stride = static_cast<int>(stride);
        StateCache::count(RenderStatisticsApi::C_streamSource);
        const HRESULT hr = renderDevice->SetStreamSource(static_cast<UINT>(stream), static_cast<IDirect3DVertexBuffer9 *>(vb), offset, stride);
        if (FAILED(hr)) fatalHr("Failed to set stream source %d", hr);
    }

    // bind a Direct3d9_TextureData (d3dTexture at +8) to a stage
    void setTextureStage(int stage, const void *textureData, IDirect3DBaseTexture9 *d3dTexture)
    {
        if (textureData != boundTexture[stage])
        {
            if (Ex::active && textureData && !d3dTexture)
            {
                const Timing::Scope materializeTiming(RenderTimingApi::P_materializeTexture);   // measurement only
                d3dTexture = Ex::materializeTexture(textureData);              // a 9Ex texture gets its D3DPOOL_DEFAULT copy on its first bind
            }
            if (Scene::active()) d3dTexture = Scene::textureForStage(textureData, d3dTexture);   // improvement: the bloom texture's proxy
            StateCache::count(RenderStatisticsApi::C_texture);
            const Timing::Scope timing(RenderTimingApi::P_deviceSetTexture);   // measurement only
            const HRESULT hr = renderDevice->SetTexture(static_cast<DWORD>(stage), textureData ? d3dTexture : nullptr);
            if (FAILED(hr)) fatalHr("SetTexture failed %d", hr);
            boundTexture[stage] = textureData;
        }
    }

    // a texture is going away: unbind it from every stage that still shows it
    void clearTextureReferences(const void *textureData)
    {
        if (Scene::active()) Scene::textureReleased(textureData);           // improvement: the scene target's proxy goes with its texture
        for (int stage = 0; stage < 16; ++stage)
        {
            if (boundTexture[stage] == textureData)
            {
                renderDevice->SetTexture(static_cast<DWORD>(stage), nullptr);
                boundTexture[stage] = nullptr;
            }
        }
    }

    // constants the vertex shaders expect to find in registers c95 and c49..c51
    void uploadDefaultShaderConstants()
    {
        // x87: 1 / (ln 2 * log2(2.0)), stored as float
        const double log2of2 = log2(2.0);
        const float c95[4] = { 0.0f, 0.5f, 1.0f, static_cast<float>(1.0 / (0.6931471805599453 * log2of2)) };
        setVertexShaderConstantF(95, c95, 1);
        const float c49[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
        setVertexShaderConstantF(49, c49, 1);
        const float c50[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
        setVertexShaderConstantF(50, c50, 1);
        const float c51[4] = { 0.0f, 0.0f, 1.0f, 0.0f };
        setVertexShaderConstantF(51, c51, 1);
    }

    // put the device into the state the engine assumes and fill the caches accordingly
    void initRenderStateLayer(int maxStreams)
    {
        renderDevice = device;
        StateCache::invalidate();                                           // a new device holds none of the shadow's values
        for (size_t i = 0; i < sizeof(kInitialRenderStates) / sizeof(kInitialRenderStates[0]); ++i)
            setRenderState(kInitialRenderStates[i][0], kInitialRenderStates[i][1]);
        // texture stage states: stages 0..7 -- {type, value}; type 11 (TEXCOORDINDEX) is the stage number
        static const unsigned s_stageDefaults[18][2] = {
            { 1, 1 }, { 2, 2 }, { 3, 2 }, { 4, 1 }, { 5, 2 }, { 6, 2 }, { 7, 0 }, { 8, 0 }, { 9, 0 }, { 10, 0 },
            { 11, 0xffffffffu }, { 0x16, 0 }, { 0x17, 0 }, { 0x18, 0 }, { 0x1a, 5 }, { 0x1b, 5 }, { 0x1c, 1 }, { 0x20, 0 } };
        for (int stage = 0; stage < 8; ++stage)
            for (int k = 0; k < 18; ++k)
                setTextureStageState(stage, static_cast<int>(s_stageDefaults[k][0]), s_stageDefaults[k][1] == 0xffffffffu ? static_cast<unsigned>(stage) : s_stageDefaults[k][1]);
        // sampler states: samplers 0..15, types 1..13
        static const unsigned s_samplerDefaults[13] = { 1, 1, 1, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0x100 };
        for (int sampler = 0; sampler < 16; ++sampler)
            for (int type = 1; type <= 13; ++type)
                setSamplerState(sampler, type, s_samplerDefaults[type - 1]);
        streamCount = maxStreams;
        streamCache = static_cast<StreamSource *>(calloc(static_cast<size_t>(maxStreams), sizeof(StreamSource)));
        uploadDefaultShaderConstants();
    }

    void shutdownRenderStateLayer()
    {
        if (renderDevice) unbindDeviceResources();
        StateCache::invalidate();
        free(streamCache);
        streamCache = nullptr;
        streamCount = 0;
        renderDevice = nullptr;
    }

    // before a Reset(): let go of everything the device holds
    void unbindDeviceResources()
    {
        currentIndexBuffer = nullptr;
        HRESULT hr = renderDevice->SetIndices(nullptr);
        if (FAILED(hr)) fatalHr("SetIndices failed %d", hr);
        hr = renderDevice->SetVertexDeclaration(nullptr);
        if (FAILED(hr)) fatalHr("SetVertexDeclaration failed%d", hr);
        for (int stage = 0; stage < 16; ++stage)
            setTextureStage(stage, nullptr, nullptr);
        for (int stream = 0; stream < streamCount; ++stream)
        {
            streamCache[stream].vertexBuffer = nullptr;
            streamCache[stream].offset = 0;
            streamCache[stream].stride = 0;
            hr = renderDevice->SetStreamSource(static_cast<UINT>(stream), nullptr, 0, 0);
            if (FAILED(hr)) fatalHr("Failed to set stream source %d", hr);
        }
        currentVertexShader = nullptr;
        hr = renderDevice->SetVertexShader(nullptr);
        if (FAILED(hr)) svc.fatal("SetVertexShader failed");
        currentPixelShader = nullptr;
        hr = renderDevice->SetPixelShader(nullptr);
        if (FAILED(hr)) svc.fatal("SetPixelShader failed");
        StateCache::invalidate();                                           // a Reset / ResetEx follows, which sets every state back to its default
    }

    // after a Reset(): re-apply every cached value
    void restoreRenderStates()
    {
        StateCache::invalidate();                                           // after a Reset / ResetEx the device holds the defaults again
        for (size_t i = 0; i < sizeof(kRestoreRenderStates); ++i)
            setRenderState(kRestoreRenderStates[i], renderStateCache[kRestoreRenderStates[i]]);
        static const unsigned char s_stageTypes[18] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0xb, 0x16, 0x17, 0x18, 0x1a, 0x1b, 0x1c, 0x20 };
        for (int stage = 0; stage < 8; ++stage)
            for (int k = 0; k < 18; ++k)
                setTextureStageState(stage, s_stageTypes[k], textureStageCache[stage][s_stageTypes[k]]);
        for (int sampler = 0; sampler < 16; ++sampler)
            for (int type = 1; type <= 13; ++type)
                setSamplerState(sampler, type, samplerCache[sampler][type]);
        // The original clears the bound-texture table with `SetTexture(0, 0)` sixteen times (it never uses the loop index) -- reproduced.
        for (int i = 0; i < 16; ++i)
        {
            renderDevice->SetTexture(0, nullptr);
            boundTexture[i] = nullptr;
        }
        for (int stream = 0; stream < streamCount; ++stream)
            setStreamSourceRaw(stream, nullptr, 0, 0);
        currentVertexShader = nullptr;
        currentPixelShader = nullptr;
        uploadDefaultShaderConstants();
    }

    void resetCurrentShaderImplementation() { currentShaderImplementation = nullptr; currentShaderImplementationPass = -1; }
    void resetCurrentStaticShader() { currentStaticShader = nullptr; currentStaticShaderPass = -1; }
}
