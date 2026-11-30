// Direct3d9.cpp -- the graphics plugin DLL recon_s207_r.dll, the counterpart of the original s207_r.dll ("Direct3d9_vsps"): GetApi, the 104-slot
// Gl_api table and the slot wrappers.
//
// Exports the single function GetApi (no arguments) exactly like the original: it only stores slot 0 (verify) and slot 1 (install) and
// returns the static table; install() fills slots 2..103 (all but 67, which the original leaves NULL) and creates the device.
//
// Slots that are not implemented point to a stub that logs
// "UNIMPLEMENTED Gl_api slot <name> (#n)" once and returns 0/false/NULL -- no silent fake success. Recon_GetSlotStats reports the split.
#include "Direct3d9Internal.h"
#include "Direct3d9Engine.h"
#include "Direct3d9Ex.h"
#include "Direct3d9GpuTiming.h"          // measurement (SWG_DV_GPU_TIMING): the frame's bracket
#include "Direct3d9GraphicsData.h"
#include "Direct3d9Hdr.h"
#include "Direct3d9HdrMeasure.h"        // improvement: the HDR measurement, test switches only
#include "Direct3d9LatencyProbe.h"
#include "Direct3d9SceneTarget.h"        // improvement ([ClientImprovements] renderScale): the scene target
#include "Direct3d9SoftShadows.h"        // improvement ([ClientImprovements] shadowSoftness): the marker's armed draw
#include "SceneLayerApi.h"               // improvement: the game's marker between the 3D scene and the UI (Recon_SceneLayer)
#include "SceneTargetTestApi.h"          // improvement: the scene target's test exports
#include "DvTestApi.h"                  // improvement: the visual upgrades' measurement and test exports (Recon_Dv*)
#include "Direct3d9TestSwitches.h"

#include <type_traits>

#include <cstdio>
#include <cstring>

namespace Direct3d9
{
    bool noPixelShadersHook = false;
}

namespace
{
    using namespace Direct3d9;

    Gl_api g_api;                                   // 104 slots
    bool g_implemented[GL_API_SLOT_COUNT];
    bool g_stubLogged[GL_API_SLOT_COUNT];

    template <class T> T stubReturn() { return T(); }
    template <> void stubReturn<void>() {}

    void unimplemented(int slot, const char *name)
    {
        if (g_stubLogged[slot]) return;
        g_stubLogged[slot] = true;
        if (svc.reportPrintf) svc.reportPrintf("UNIMPLEMENTED Gl_api slot %s (#%d)", name, slot);
    }

    // one stub per slot, generated from GlApiSlots.inc (the stubs ignore their arguments)
#pragma warning(push)
#pragma warning(disable : 4100 4459)
#define GL_API_SLOT(index, ret, name, args, evidence) ret __cdecl stub_##name args { unimplemented(index, #name); return stubReturn<ret>(); }
#include "GlApiSlots.inc"
#undef GL_API_SLOT
#pragma warning(pop)

    template <class F> void setSlot(F &member, F impl)
    {
        member = impl;
        g_implemented[reinterpret_cast<void *const *>(&member) - reinterpret_cast<void *const *>(&g_api)] = true;
    }

    // ---- slot implementations ---------------------------------------------------------------------------------------------------
    bool __cdecl api_verify() { return svc.ok; }                                                             // GetApi stores it; the original returns true
    void __cdecl api_remove()
    {
        if (LatencyProbe::active) LatencyProbe::remove();                     // measurement (SWG_FRAME_LATENCY_PROBE; off by default)
        removeDevice();
    }
    void __cdecl api_displayModeChanged() { displayModeChangedFlag = true; }
    int  __cdecl api_getShaderCapability() { return shaderCapability; }
    bool __cdecl api_requiresVertexAndPixelShaders() { return true; }
    int  __cdecl api_getVideoMemoryInMegabytes() { return videoMemoryMegabytes; }
    bool __cdecl api_isGdiVisible() { return windowed; }
    bool __cdecl api_wasDeviceReset() { return deviceWasReset; }
    void __cdecl api_addDeviceLostCallback(GlCallbackFunction f) { addDeviceLostCallback(f); }
    void __cdecl api_removeDeviceLostCallback(GlCallbackFunction f) { removeDeviceLostCallback(f); }
    void __cdecl api_addDeviceRestoredCallback(GlCallbackFunction f) { addDeviceRestoredCallback(f); }
    void __cdecl api_removeDeviceRestoredCallback(GlCallbackFunction f) { removeDeviceRestoredCallback(f); }
    bool __cdecl api_supportsMipmappedCubeMaps() { return (caps.CubeTextureFilterCaps & 0x30000u) != 0; }
    bool __cdecl api_supportsScissorRect() { return ((caps.RasterCaps >> 24) & 1u) != 0; }
    bool __cdecl api_supportsHardwareMouseCursor() { return (caps.CursorCaps & 1u) != 0; }
    bool __cdecl api_supportsTwoSidedStencil() { return ((caps.StencilCaps >> 8) & 1u) != 0; }
    bool __cdecl api_supportsStreamOffsets() { return streamOffsetsSupported; }

    void __cdecl api_flushResources(bool fullReset)
    {
        if (fullReset) setWindowedModeImpl(windowed, true);
        else device->EvictManagedResources();
    }

    // rectangles of all monitors but the one the game runs on
    void __cdecl api_getOtherAdapterRects(StlportRectVector &rects)
    {
        rects.finish = rects.start;
        const UINT count = d3d->GetAdapterCount();
        for (UINT adapter = 0; adapter < count; ++adapter)
        {
            if (adapter == adapterOrdinal) continue;
            HMONITOR monitor = d3d->GetAdapterMonitor(adapter);
            MONITORINFO mi;
            memset(&mi, 0, sizeof(mi));
            mi.cbSize = sizeof(mi);
            GetMonitorInfoA(monitor, &mi);
            if (rects.finish == rects.endOfStorage)
            {
                // grow like STLport: used + max(used, 1) elements. The original takes blocks of <= 0x80 bytes from its own STLport node
                // pool and larger ones from operator new / delete.
                // There is no plugin node pool here: every new block comes from the engine allocator, and an old block is returned to it
                // only when it is larger than 0x80 bytes -- a smaller one may come from the exe's own node pool and cannot be freed
                // through MemoryManager (it is kept, which is what returning it to a node pool amounts to for the heap).
                const size_t used = static_cast<size_t>(rects.finish - rects.start);
                const size_t oldCapacity = static_cast<size_t>(rects.endOfStorage - rects.start);
                const size_t newCapacity = used ? used * 2 : 1;
                RECT *storage = static_cast<RECT *>(engineAllocate(static_cast<unsigned>(newCapacity * sizeof(RECT))));
                if (used) memcpy(storage, rects.start, used * sizeof(RECT));
                if (rects.start && oldCapacity * sizeof(RECT) > 128) engineFree(rects.start);
                rects.start = storage;
                rects.finish = storage + used;
                rects.endOfStorage = storage + newCapacity;
            }
            *rects.finish++ = mi.rcMonitor;
        }
    }

    void __cdecl api_setBrightnessContrastGamma(float brightness, float contrast, float gamma) { applyGamma(brightness, contrast, gamma); }
    void __cdecl api_resize(int width, int height) { resizeDevice(width, height); }
    void __cdecl api_setWindowedMode(bool wantWindowed) { setWindowedModeImpl(wantWindowed, false); }

    // enum -> D3D value, state cache in front of SetRenderState
    void __cdecl api_setFillMode(GlFillMode mode)
    {
        unsigned value;
        if (mode == GFM_wire) value = D3DFILL_WIREFRAME;
        else if (mode == GFM_solid) value = D3DFILL_SOLID;
        else return;
        setRenderStateCached(D3DRS_FILLMODE, value);
    }
    void __cdecl api_setCullMode(GlCullMode mode)
    {
        unsigned value;
        if (mode == GCM_none) value = D3DCULL_NONE;
        else if (mode == GCM_clockwise) value = D3DCULL_CW;
        else if (mode == GCM_counterClockwise) value = D3DCULL_CCW;
        else return;
        setRenderStateCached(D3DRS_CULLMODE, value);
    }
    unsigned floatBits(float f) { unsigned u; memcpy(&u, &f, 4); return u; }
    // improvement: with the scene target active the cache keeps the game's size and the device gets it scaled for a scene image (Direct3d9SceneTarget.h)
    void setPointSizeState(unsigned state, float size)
    {
        if (Scene::active()) Scene::setPointSize(state, floatBits(size));
        else setRenderStateCached(state, floatBits(size));
    }
    void __cdecl api_setPointSize(float size) { setPointSizeState(D3DRS_POINTSIZE, size); }
    void __cdecl api_setPointSizeMin(float size) { setPointSizeState(D3DRS_POINTSIZE_MIN, size); }
    void __cdecl api_setPointSizeMax(float size) { setPointSizeState(D3DRS_POINTSIZE_MAX, size); }
    void __cdecl api_setPointScaleEnable(bool enable) { setRenderStateCached(D3DRS_POINTSCALEENABLE, enable ? 1u : 0u); }
    void __cdecl api_setPointScaleFactor(float a, float b, float c)
    {
        setRenderStateCached(D3DRS_POINTSCALE_A, floatBits(a));
        setRenderStateCached(D3DRS_POINTSCALE_B, floatBits(b));
        setRenderStateCached(D3DRS_POINTSCALE_C, floatBits(c));
    }
    void __cdecl api_setPointSpriteEnable(bool enable) { setRenderStateCached(D3DRS_POINTSPRITEENABLE, enable ? 1u : 0u); }

    void __cdecl api_clearViewport(bool clearColor, uint32_t colorValue, bool clearDepth, float depthValue, bool clearStencil, uint32_t stencilValue)
    {
        if (!depthBufferPresent) clearDepth = false;
        if (!stencilBufferPresent) clearStencil = false;
        const unsigned flags = (clearColor ? 1u : 0u) | (clearDepth ? 2u : 0u) | (clearStencil ? 4u : 0u);
        if (Scene::active()) Scene::beforeClear(flags);   // improvement: a Clear of a scene image marks the scene drawn (Direct3d9SceneTarget.h)
        if (HdrMeasure::active()) HdrMeasure::beforeWrite();   // improvement (test switches only): the HDR measurement (Direct3d9HdrMeasure.h)
        const HRESULT hr = device->Clear(0, nullptr, flags, colorValue, depthValue, stencilValue);
        if (HdrMeasure::active()) HdrMeasure::afterWrite(1, 0, flags);
        if (FAILED(hr)) svc.fatal("Clear failed %d: %08x %08x %5.2f %08x", (unsigned)hr & 0xffffu, flags, colorValue, static_cast<double>(depthValue), stencilValue);
    }

    void __cdecl api_update(float elapsed)
    {
        if (LatencyProbe::active) LatencyProbe::frameStart();                 // measurement (SWG_FRAME_LATENCY_PROBE; off by default)
        elapsedTimeSum = static_cast<float>(static_cast<double>(elapsedTimeSum) + static_cast<double>(elapsed));
        ++updateCounter;
        const float c48[4] = { elapsedTimeSum, 0.0f, 0.0f, 0.0f };
        setVertexShaderConstantF(48, c48, 1);
    }

    void __cdecl api_beginScene()
    {
        if (displayModeChangedFlag && !desktopCompatible())
            setWindowedModeImpl(false, false);
        if (Hdr::active()) Hdr::beginScene();       // improvement (Direct3d9Hdr.h): the UI phase ends; a route change of the HDR output (a Reset)
        const HRESULT hr = device->BeginScene();
        if (FAILED(hr)) fatalHr("BeginScene failed %d", hr);
        if (Ex::active) Ex::beginScene();           // improvement: the back buffer holds the new frame from here on (screenShot)
        if (GpuTiming::on) GpuTiming::beginScene(); // measurement (SWG_DV_GPU_TIMING): the first BeginScene of a frame opens its bracket
        if (Scene::active()) Scene::beginScene();   // improvement ([ClientImprovements] renderScale): the scene phase, the scene's targets bound
        SoftShadows::beginScene();                  // improvement ([ClientImprovements] shadowSoftness): no marker lasts into a new frame (a bool store)
        endSkinning();                             // improvement: no skinned draw lasts into a new frame (nothing happens without one)
        resetCurrentStaticShader();
        beginFrameDynamicVertexBuffer();
        beginFrameDynamicIndexBuffer();
        resetLightSelection();
        drawIndexD3dBuffer = nullptr;
    }
    void __cdecl api_endScene()
    {
        if (Scene::active()) Scene::endScene();     // improvement: a frame without the marker is composited here, before EndScene
        const HRESULT hr = device->EndScene();
        if (FAILED(hr)) fatalHr("EndScene failed %d", hr);
    }
    // measurement (SWG_FRAME_LATENCY_PROBE; off by default): the probe's event query after the present
    bool probedPresent(bool windowedPresent, HWND hwnd, int width, int height)
    {
        LatencyProbe::beforePresent();
        const bool presented = presentImpl(windowedPresent, hwnd, width, height);
        LatencyProbe::afterPresent(presented);
        return presented;
    }
    // improvement (Direct3d9Hdr.h): the HDR output's convert pass before the Present, its display poll after it (one bool test each otherwise)
    bool hdrPresent(bool windowedPresent, HWND hwnd, int width, int height)
    {
        if (Hdr::presenting())
        {
            const GpuTiming::Scope gpuTime(GpuTiming::P_hdrConvert);       // measurement (SWG_DV_GPU_TIMING): the convert pass, inside the frame's bracket
            Hdr::beforePresent();
        }
        if (GpuTiming::on) GpuTiming::beforePresent();                  // (the frame's bracket closed after the convert pass)
        const bool presented = LatencyProbe::active ? probedPresent(windowedPresent, hwnd, width, height) : presentImpl(windowedPresent, hwnd, width, height);
        Hdr::afterPresent();
        return presented;
    }
    bool __cdecl api_present()
    {
        // measurement (SWG_DV_GPU_TIMING): the frame's bracket closed -- with the HDR output after its convert pass (hdrPresent)
        if (GpuTiming::on && !Hdr::active()) GpuTiming::beforePresent();
        if (ShaderBuild::timing()) ShaderBuild::frameBoundary();        // measurement (nothing on the v1.0 path)
        if (HdrMeasure::active()) HdrMeasure::presented();              // improvement (test switches only): the frame's number
        if (Scene::active()) Scene::presented();                        // improvement (SWG_D3D9_SCENE_TRACE only): the census's frame ends
        if (Hdr::active()) return hdrPresent(windowed, window, screenWidth, screenHeight);
        if (LatencyProbe::active) return probedPresent(windowed, window, screenWidth, screenHeight);
        return presentImpl(windowed, window, screenWidth, screenHeight);
    }
    bool __cdecl api_presentToWindow(HWND hwnd, int width, int height)
    {
        if (GpuTiming::on && !Hdr::active()) GpuTiming::beforePresent();
        if (ShaderBuild::timing()) ShaderBuild::frameBoundary();
        if (HdrMeasure::active()) HdrMeasure::presented();
        if (Scene::active()) Scene::presented();                        // improvement (SWG_D3D9_SCENE_TRACE only)
        if (Hdr::active()) return hdrPresent(true, hwnd, width, height);
        if (LatencyProbe::active) return probedPresent(true, hwnd, width, height);
        return presentImpl(true, hwnd, width, height);
    }
    void __cdecl api_setRenderTarget(Texture *texture, int cubeFace, int mipmapLevel) { setRenderTargetImpl(texture, cubeFace, mipmapLevel); }
    bool __cdecl api_copyRenderTargetToNonRenderTargetTexture() { return copyRenderTargetToNonRenderTargetTextureImpl(); }
    bool __cdecl api_screenShot(GlScreenShotFormat format, int quality, const char *fileName) { return screenShotImpl(static_cast<int>(format), quality, fileName); }

    void __cdecl api_setBadVertexShaderStaticShader(const StaticShader *shader) { badVertexShaderStaticShader = shader; }
    bool __cdecl api_setMouseCursor(const Texture &texture, int hotSpotX, int hotSpotY) { return setMouseCursorImpl(&texture, hotSpotX, hotSpotY); }
    bool __cdecl api_showMouseCursor(bool visible) { return showMouseCursorImpl(visible); }

    void __cdecl api_setViewport(int x, int y, int width, int height, float minZ, float maxZ)
    {
        uint32_t minBits, maxBits;
        memcpy(&minBits, &minZ, 4);
        memcpy(&maxBits, &maxZ, 4);
        setViewportImpl(x, y, width, height, minBits, maxBits);
    }
    void __cdecl api_setScissorRect(bool enabled, int x, int y, int width, int height) { setScissorRectImpl(enabled, x, y, width, height); }
    void __cdecl api_setWorldToCameraTransform(const Transform &transform, const Vector &cameraPosition)
    { setWorldToCameraTransformImpl(reinterpret_cast<const float *>(&transform), reinterpret_cast<const float *>(&cameraPosition)); }
    void __cdecl api_setProjectionMatrix(const GlMatrix4x4 &matrix) { setProjectionMatrixImpl(&matrix.matrix[0][0]); }
    void __cdecl api_setFog(bool enabled, float density, const PackedArgb &color) { setFogImpl(enabled, density, reinterpret_cast<const uint32_t *>(&color)); }
    void __cdecl api_setObjectToWorldTransformAndScale(const Transform &objectToWorld, const Vector &scale)
    { setObjectToWorldTransformAndScaleImpl(reinterpret_cast<const float *>(&objectToWorld), reinterpret_cast<const float *>(&scale)); }
    void __cdecl api_setTextureTransform(int, bool, int, bool, const float *) {}                              // an empty function in the original
    void __cdecl api_setVertexShaderUserConstants(int index, float c0, float c1, float c2, float c3) { setVertexShaderUserConstantsImpl(index, c0, c1, c2, c3); }
    void __cdecl api_setPixelShaderUserConstants(const VectorRgba *constants, int count) { setPixelShaderUserConstantsImpl(reinterpret_cast<const float *>(constants), count); }
    void __cdecl api_setAlphaFadeOpacity(bool enabled, float opacity) { setAlphaFadeOpacityImpl(enabled, opacity); }
    void __cdecl api_setAlphaFadeOpacityNoPixelShaders(bool, float) {}                                        // installed when shaderCapability < 1.1
    void __cdecl api_setLights(const StlportLightVector &lightList) { setLightsImpl(lightList); }

    StaticVertexBufferGraphicsData *__cdecl api_createStaticVertexBufferData(const StaticVertexBuffer &b)
    { return createStaticVertexBufferData(&b); }
    DynamicVertexBufferGraphicsData *__cdecl api_createDynamicVertexBufferData(const DynamicVertexBuffer &b)
    { return createDynamicVertexBufferData(&b); }
    VertexBufferVectorGraphicsData *__cdecl api_createVertexBufferVectorData(const VertexBufferVector &v)
    { return createVertexBufferVectorData(&v); }
    void __cdecl api_setVertexBuffer(const HardwareVertexBuffer &b) { setVertexBufferImpl(&b); }
    void __cdecl api_setVertexBufferVector(const VertexBufferVector &v) { setVertexBufferVectorImpl(&v); }
    StaticIndexBufferGraphicsData *__cdecl api_createStaticIndexBufferData(const StaticIndexBuffer &b)
    { return createStaticIndexBufferData(&b); }
    DynamicIndexBufferGraphicsData *__cdecl api_createDynamicIndexBufferData()
    { return createDynamicIndexBufferData(); }
    void __cdecl api_setIndexBuffer(const HardwareIndexBuffer &b) { setIndexBufferImpl(&b); }
    TextureGraphicsData *__cdecl api_createTextureData(const Texture &texture, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats)
    { return createTextureData(&texture, reinterpret_cast<const int *>(runtimeFormats), numberOfRuntimeFormats); }
    void __cdecl api_setGlobalTexture(Tag tag, const Texture &texture) { setGlobalTextureImpl(tag, &texture); }
    void __cdecl api_releaseAllGlobalTextures() { releaseAllGlobalTextures(); }
    ShaderImplementationPassPixelShaderProgramGraphicsData *__cdecl api_createPixelShaderProgramData(const ShaderImplementationPassPixelShaderProgram &p)
    { return createPixelShaderProgramData(&p); }

    ShaderImplementationGraphicsData *__cdecl api_createShaderImplementationGraphicsData(const ShaderImplementation &i)
    { return createShaderImplementationData(&i); }
    StaticShaderGraphicsData *__cdecl api_createStaticShaderGraphicsData(const StaticShader &s) { return createStaticShaderData(&s); }
    void __cdecl api_setStaticShader(const StaticShader &s, int pass) { setStaticShaderImpl(&s, pass); }
    ShaderImplementationPassVertexShaderGraphicsData *__cdecl api_createVertexShaderData(const ShaderImplementationPassVertexShader &v)
    { return createVertexShaderData(&v); }

    // texel centre mapping so a texture covers exactly its pixels
    void __cdecl api_getOneToOneUVMapping(int textureWidth, int textureHeight, float &u0, float &v0, float &u1, float &v1)
    {
        u0 = static_cast<float>(0.5 / static_cast<double>(textureWidth));
        v0 = static_cast<float>(0.5 / static_cast<double>(textureHeight));
        u1 = static_cast<float>((static_cast<double>(textureWidth - 1) + 0.5) / static_cast<double>(textureWidth));
        v1 = static_cast<float>((static_cast<double>(textureHeight - 1) + 0.5) / static_cast<double>(textureHeight));
    }

    // draw calls -------------------------------------------------------------------------------------------------------------------
    void __cdecl api_drawPointList() { drawPointList(); }
    void __cdecl api_drawLineList() { drawLineList(); }
    void __cdecl api_drawLineStrip() { drawLineStrip(); }
    void __cdecl api_drawTriangleList() { drawTriangleList(); }
    void __cdecl api_drawTriangleStrip() { drawTriangleStrip(); }
    void __cdecl api_drawTriangleFan() { drawTriangleFan(); }
    void __cdecl api_drawQuadList() { drawQuadList(); }
    void __cdecl api_drawIndexedPointList() { drawIndexedPointList(); }
    void __cdecl api_drawIndexedLineList() { drawIndexedLineList(); }
    void __cdecl api_drawIndexedLineStrip() { drawIndexedLineStrip(); }
    void __cdecl api_drawIndexedTriangleList() { drawIndexedTriangleList(); }
    void __cdecl api_drawIndexedTriangleStrip() { drawIndexedTriangleStrip(); }
    void __cdecl api_drawIndexedTriangleFan() { drawIndexedTriangleFan(); }
    void __cdecl api_drawPartialPointList(int s, int n) { drawPartial(D3DPT_POINTLIST, s, n); }
    void __cdecl api_drawPartialLineList(int s, int n) { drawPartial(D3DPT_LINELIST, s, n); }
    void __cdecl api_drawPartialLineStrip(int s, int n) { drawPartial(D3DPT_LINESTRIP, s, n); }
    void __cdecl api_drawPartialTriangleList(int s, int n) { drawPartial(D3DPT_TRIANGLELIST, s, n); }
    void __cdecl api_drawPartialTriangleStrip(int s, int n) { drawPartial(D3DPT_TRIANGLESTRIP, s, n); }
    void __cdecl api_drawPartialTriangleFan(int s, int n) { drawPartial(D3DPT_TRIANGLEFAN, s, n); }
    void __cdecl api_drawPartialIndexedPointList(int b, int m, int v, int s, int n) { drawPartialIndexed(D3DPT_POINTLIST, b, m, v, s, n); }
    void __cdecl api_drawPartialIndexedLineList(int b, int m, int v, int s, int n) { drawPartialIndexed(D3DPT_LINELIST, b, m, v, s, n); }
    void __cdecl api_drawPartialIndexedLineStrip(int b, int m, int v, int s, int n) { drawPartialIndexed(D3DPT_LINESTRIP, b, m, v, s, n); }
    void __cdecl api_drawPartialIndexedTriangleList(int b, int m, int v, int s, int n) { drawPartialIndexed(D3DPT_TRIANGLELIST, b, m, v, s, n); }
    void __cdecl api_drawPartialIndexedTriangleStrip(int b, int m, int v, int s, int n) { drawPartialIndexed(D3DPT_TRIANGLESTRIP, b, m, v, s, n); }
    void __cdecl api_drawPartialIndexedTriangleFan(int b, int m, int v, int s, int n) { drawPartialIndexed(D3DPT_TRIANGLEFAN, b, m, v, s, n); }

    int  __cdecl api_getMaximumVertexBufferStreamCount() { return getMaximumStreamCount(); }
    void __cdecl api_setBloomEnabled(bool enabled) { setBloomEnabledImpl(enabled); }
    void __cdecl api_pixSetMarker(const wchar_t *name) { D3DPERF_SetMarker(0xffff00ff, name); }
    void __cdecl api_pixBeginEvent(const wchar_t *name) { D3DPERF_BeginEvent(0xffffffff, name); }
    void __cdecl api_pixEndEvent(const wchar_t *) { D3DPERF_EndEvent(); }

    // fills slots 2..103, then creates the device
    bool __cdecl api_install(Gl_install *glInstall)
    {
        memset(g_stubLogged, 0, sizeof(g_stubLogged));
        // every slot but 0/1 first points at its UNIMPLEMENTED stub ...
#define GL_API_SLOT(index, ret, name, args, evidence) if (index >= 2 && index != 67) g_api.name = stub_##name;
#include "GlApiSlots.inc"
#undef GL_API_SLOT
        for (int i = 2; i < GL_API_SLOT_COUNT; ++i) g_implemented[i] = false;
        // ... then the reconstructed ones override them
#define SLOT(name) setSlot(g_api.name, api_##name)
        SLOT(remove); SLOT(displayModeChanged); SLOT(getShaderCapability); SLOT(requiresVertexAndPixelShaders); SLOT(getOtherAdapterRects);
        SLOT(getVideoMemoryInMegabytes); SLOT(flushResources); SLOT(isGdiVisible); SLOT(wasDeviceReset);
        SLOT(addDeviceLostCallback); SLOT(removeDeviceLostCallback); SLOT(addDeviceRestoredCallback); SLOT(removeDeviceRestoredCallback);
        SLOT(supportsMipmappedCubeMaps); SLOT(supportsScissorRect); SLOT(supportsHardwareMouseCursor); SLOT(supportsTwoSidedStencil);
        SLOT(supportsStreamOffsets); SLOT(setBrightnessContrastGamma); SLOT(resize); SLOT(setWindowedMode);
        SLOT(setFillMode); SLOT(setCullMode); SLOT(setPointSize); SLOT(setPointSizeMax); SLOT(setPointSizeMin);
        SLOT(setPointScaleEnable); SLOT(setPointScaleFactor); SLOT(setPointSpriteEnable);
        SLOT(clearViewport); SLOT(update); SLOT(beginScene); SLOT(endScene); SLOT(present); SLOT(presentToWindow);
        SLOT(setRenderTarget); SLOT(copyRenderTargetToNonRenderTargetTexture); SLOT(screenShot);
        SLOT(setBadVertexShaderStaticShader); SLOT(setMouseCursor); SLOT(showMouseCursor);
        SLOT(setViewport); SLOT(setScissorRect); SLOT(setWorldToCameraTransform); SLOT(setProjectionMatrix); SLOT(setFog);
        SLOT(setObjectToWorldTransformAndScale); SLOT(setTextureTransform); SLOT(setVertexShaderUserConstants); SLOT(setPixelShaderUserConstants);
        SLOT(setAlphaFadeOpacity); SLOT(setLights);
        SLOT(createStaticVertexBufferData); SLOT(createDynamicVertexBufferData); SLOT(createVertexBufferVectorData);
        SLOT(setVertexBuffer); SLOT(setVertexBufferVector); SLOT(createStaticIndexBufferData); SLOT(createDynamicIndexBufferData);
        SLOT(setIndexBuffer); SLOT(getOneToOneUVMapping); SLOT(createTextureData); SLOT(setGlobalTexture); SLOT(releaseAllGlobalTextures);
        SLOT(createPixelShaderProgramData); SLOT(createShaderImplementationGraphicsData); SLOT(createStaticShaderGraphicsData);
        SLOT(setStaticShader); SLOT(createVertexShaderData);
        SLOT(drawPointList); SLOT(drawLineList); SLOT(drawLineStrip); SLOT(drawTriangleList); SLOT(drawTriangleStrip); SLOT(drawTriangleFan);
        SLOT(drawQuadList); SLOT(drawIndexedPointList); SLOT(drawIndexedLineList); SLOT(drawIndexedLineStrip); SLOT(drawIndexedTriangleList);
        SLOT(drawIndexedTriangleStrip); SLOT(drawIndexedTriangleFan);
        SLOT(drawPartialPointList); SLOT(drawPartialLineList); SLOT(drawPartialLineStrip); SLOT(drawPartialTriangleList);
        SLOT(drawPartialTriangleStrip); SLOT(drawPartialTriangleFan);
        SLOT(drawPartialIndexedPointList); SLOT(drawPartialIndexedLineList); SLOT(drawPartialIndexedLineStrip);
        SLOT(drawPartialIndexedTriangleList); SLOT(drawPartialIndexedTriangleStrip); SLOT(drawPartialIndexedTriangleFan);
        SLOT(getMaximumVertexBufferStreamCount); SLOT(setBloomEnabled); SLOT(pixSetMarker); SLOT(pixBeginEvent); SLOT(pixEndEvent);
#undef SLOT
        noPixelShadersHook = false;
        const bool ok = installDevice(glInstall);
        if (noPixelShadersHook)                       // shader capability < 1.1: the alpha fade slot becomes an empty function
            g_api.setAlphaFadeOpacity = api_setAlphaFadeOpacityNoPixelShaders;
        LatencyProbe::active = false;
        if (ok) LatencyProbe::install();              // measurement: only when SWG_FRAME_LATENCY_PROBE is set
        return ok;
    }
}

// The plugin's only original export. No arguments; returns the (static) table with slots 0 and 1 set.
extern "C" __declspec(dllexport) const Gl_api *__cdecl GetApi(void)
{
    resolveServices();
    memset(&g_api, 0, sizeof(g_api));
    g_api.verify = api_verify;
    g_api.install = api_install;
    g_implemented[0] = g_implemented[1] = true;
    return &g_api;
}

// Diagnostic export, not in the original: which device install created ("Direct3D 9Ex device, flip model presentation ..." or
// "plain Direct3D 9 (<why>)"); bit 0 = Direct3D 9Ex device, bit 1 = flip model swap chain, bit 2 = [ClientImprovements] asked for Direct3D 9Ex.
extern "C" __declspec(dllexport) int __cdecl Recon_GetDeviceInfo(char *text, int size)
{
    return Direct3d9::Ex::deviceInfo(text, size);
}

// Test hook, not in the original: binds an engine Texture's graphics data to a stage the way the shader code does (applyStage ->
// setTextureStage), for the tests that have no shader system (tests/w31_03).
extern "C" __declspec(dllexport) void __cdecl Recon_TestSetTexture(int stage, const void *engineTexture)
{
    const void *data = engineTexture ? Direct3d9::textureGraphicsData(engineTexture) : nullptr;
    Direct3d9::setTextureStage(stage, data, data ? *reinterpret_cast<IDirect3DBaseTexture9 *const *>(static_cast<const char *>(data) + Direct3d9::DataLayout::textureD3dTexture) : nullptr);
}

// Diagnostic export, not in the original: the anisotropic level the stage builder uses (0 = off: the v1.0 sampler states) and, in
// verdictCounts[0 .. count), the stage builds since the last install by AnisotropicFiltering::Verdict (V_anisotropic first).  For the tests.
extern "C" __declspec(dllexport) unsigned __cdecl Recon_GetAnisotropicFiltering(unsigned *verdictCounts, int count)
{
    return Direct3d9::Anisotropic::statistics(verdictCounts, count);
}

// Diagnostic export, not in the original: the Present results of the 9Ex device since it was created -- how many presents, how many
// returned S_PRESENT_MODE_CHANGED, how many of those reset the swap chain and how many kept presenting ([ClientImprovements] d3d9ExKeepSwapChain).  Zeros on the
// plain Direct3D 9 device.
extern "C" __declspec(dllexport) void __cdecl Recon_GetPresentStatistics(unsigned *presents, unsigned *modeChanged, unsigned *resets, unsigned *kept)
{
    Direct3d9::Ex::presentStatistics(modeChanged, resets, kept, presents);
}

// Diagnostic export, not in the original: the maximum frame latency of the device ([ClientImprovements] maxFrameLatency).  Returns the
// latency in effect (0: none set -- the plain device, maxFrameLatency=0, or a refused call); see Direct3d9Ex.h frameLatency.
extern "C" __declspec(dllexport) int __cdecl Recon_GetFrameLatency(int *configured, int *driverDefault, unsigned *restoredAfterReset)
{
    return Direct3d9::Ex::frameLatency(configured, driverDefault, restoredAfterReset);
}

// Diagnostic export, not in the original: install's retried device search ([ClientImprovements] d3d9ExRetryCreate) -- the new Direct3D 9Ex
// objects it made, the milliseconds from the first failed search to the end, the outcome (0 = no retry, 1 = a 9Ex device, 2 = the plain device); returns the searches.
extern "C" __declspec(dllexport) int __cdecl Recon_GetCreateRetry(unsigned *objects, unsigned *waitedMs, unsigned *outcome)
{
    return Direct3d9::Ex::createRetry(objects, waitedMs, outcome);
}

// Diagnostic export, not in the original: the flip model's screen shot copy of the presented frame -- 1 while it exists (its size), how often
// it was made and freed since the device was made.
extern "C" __declspec(dllexport) int __cdecl Recon_GetScreenShotCopy(unsigned *width, unsigned *height, unsigned *created, unsigned *released)
{
    return Direct3d9::Ex::screenShotCopy(width, height, created, released);
}

// Diagnostic export, not in the original: the HDR output's state (Direct3d9Hdr.h) -- the request, the display state, DXVK's answers and the route
// chosen at the last device creation.  state->size must be sizeof(ReconHdrState) (HdrDisplay.h); returns 1, or 0 for a wrong size.
extern "C" __declspec(dllexport) int __cdecl Recon_GetHdrState(Direct3d9Hdr::ReconHdrState *state)
{
    if (!state || state->size != static_cast<int>(sizeof(Direct3d9Hdr::ReconHdrState))) return 0;
    Direct3d9::Hdr::state(*state);
    return 1;
}

// Test hook, not in the original: the HDR request of the next device creation (on, paper white, peak, highlights), for the plugin hosts of the tests,
// which have no settings of their own for it.  Called before install; forgotten at remove.  The product never calls it.
extern "C" __declspec(dllexport) void __cdecl Recon_TestHdrRequest(int on, int paperWhite, int peak, int highlights)
{
    Direct3d9Hdr::HdrRequest request;
    request.on = on != 0;
    request.paperWhite = paperWhite;
    request.peak = peak;
    request.highlights = highlights != 0;
    Direct3d9::Hdr::setTestRequest(request);
}

// Test hooks, not in the original (Direct3d9Hdr.h); the product never calls them.
//   Recon_TestHdrTraceMarker   a function the HDR code calls around every Direct3D call it makes ("hdr-begin <what>" ... "hdr-end"), so a test's trace
//                              can tell the HDR output's calls from the game's; null: none (the default)
//   Recon_TestHdrDisplayChanged  the next Present reads the display again (the poll's trigger, for the tests that change SWG_HDR_DISPLAY)
//   Recon_TestHdrReadback      with SWG_HDR_TEST_READBACK=1: the converted scRGB back buffer of the last pass, before its Present (RGBA halves; returns the
//                              number of halves, written only when `capacity` holds them all)
//   Recon_TestHdrFillFrameBase the frame base's texels (RGBA halves of the frame base's size; codes for an 8 bit frame base): 1 when written
extern "C" __declspec(dllexport) void __cdecl Recon_TestHdrTraceMarker(void (__cdecl *marker)(const char *text))
{
    Direct3d9::Hdr::setTraceMarker(marker);
}
extern "C" __declspec(dllexport) void __cdecl Recon_TestHdrDisplayChanged()
{
    Direct3d9::Hdr::testDisplayChanged();
}
extern "C" __declspec(dllexport) int __cdecl Recon_TestHdrReadback(uint16_t *rgba, int capacity, int *width, int *height)
{
    return Direct3d9::Hdr::testReadback(rgba, capacity, width, height);
}
extern "C" __declspec(dllexport) int __cdecl Recon_TestHdrFillFrameBase(const uint16_t *rgba, int width, int height)
{
    return Direct3d9::Hdr::testFillFrameBase(rgba, width, height);
}

// Diagnostic export, not in the original: what the frame latency probe measured so far (SWG_FRAME_LATENCY_PROBE, Direct3d9LatencyProbe.h).
// Returns 0 (and zeros) when the probe is off.
extern "C" __declspec(dllexport) int __cdecl Recon_GetFrameLatencyStatistics(ReconFrameLatencyStatistics *statistics)
{
    if (!statistics) return 0;
    return Direct3d9::LatencyProbe::statistics(*statistics) ? 1 : 0;
}

// Test hook, not in the original -- x64 only (the x86 plugin keeps its exports): 1 when every exe service the plugin binds was found
// by resolveServices (the names of DllExportNames.h), 0 when one is missing; *exeWord = 1 when the exe exports its x87 control word, *hostWord = the x87
// control word the plugin computes with (hostX87ControlWord: the exe's word of the calling thread, the plugin's own without the export).  tests/graphicsAbi.
extern "C" __declspec(dllexport) int __cdecl Recon_TestAbiState(int *exeWord, unsigned *hostWord)
{
    if (exeWord) *exeWord = Direct3d9::svc.x87ControlWord ? 1 : 0;
    if (hostWord) *hostWord = Direct3d9::hostX87ControlWord();
    return Direct3d9::svc.ok ? 1 : 0;
}

// Improvement, not in the original: the game side's marker between the 3D scene and the UI (SceneLayerApi.h).  Graphics::sceneLayer sends E_uiBegins
// once a frame from CuiIoWin::draw, after the bloom's composite and before the overlays and the UI.  With the scene target active
// (Direct3d9SceneTarget.h, [ClientImprovements] renderScale) the scene is composited into the back buffer here and the UI phase starts: 1 when it composited.
// Inactive (every key at its default): 0, and no Direct3D call.
extern "C" __declspec(dllexport) int __cdecl Recon_SceneLayer(int event)
{
    if (Direct3d9::Hdr::active()) Direct3d9::Hdr::marker(event);   // the UI phase: its draws saturated with hdrHighlights
    if (!Direct3d9::Scene::active())
        return 0;
    return Direct3d9::Scene::marker(event);
}
static_assert(std::is_same<decltype(&Recon_SceneLayer), SceneLayerApi::SceneLayerFunction>::value, "Recon_SceneLayer is a SceneLayerApi::SceneLayerFunction");

// Improvement, tests only (SceneTargetTestApi.h): the scene target's sizes and counters, and its colour read back
extern "C" __declspec(dllexport) int __cdecl Recon_TestSceneTarget(ReconSceneTargetInfo *info)
{
    return Direct3d9::Scene::testInfo(info);
}
static_assert(std::is_same<decltype(&Recon_TestSceneTarget), ReconTestSceneTargetFunction>::value, "Recon_TestSceneTarget is a ReconTestSceneTargetFunction");
extern "C" __declspec(dllexport) int __cdecl Recon_TestReadScene(uint32_t *argb, int capacity, int *width, int *height)
{
    return Direct3d9::Scene::testReadScene(argb, capacity, width, height);
}
static_assert(std::is_same<decltype(&Recon_TestReadScene), ReconTestReadSceneFunction>::value, "Recon_TestReadScene is a ReconTestReadSceneFunction");
// Improvement, tests only (SceneTargetTestApi.h): where the device and the plugin's state caches disagree (the hand-back after the composite's passes)
extern "C" __declspec(dllexport) int __cdecl Recon_TestSceneStateMismatches(ReconStateMismatch *entries, int capacity)
{
    return Direct3d9::Scene::testStateMismatches(entries, capacity);
}
static_assert(std::is_same<decltype(&Recon_TestSceneStateMismatches), ReconTestSceneStateMismatchesFunction>::value,
              "Recon_TestSceneStateMismatches is a ReconTestSceneStateMismatchesFunction");

// Test exports, not in the original (DvTestApi.h): the visual upgrades' test switches that applied at the last install, and the scene dumps
// of SWG_DV_SCENE_DUMP written since.  Recon_DvGetGpuTiming is in Direct3d9GpuTiming.cpp.
extern "C" __declspec(dllexport) int __cdecl Recon_DvGetTestSwitches(char *text, int size)
{
    if (text && size > 0)
    {
        const std::string &applied = Direct3d9::TestSwitches::applied();
        std::snprintf(text, static_cast<size_t>(size), "%s", applied.c_str());
    }
    return Direct3d9::TestSwitches::allowed() ? 1 : 0;
}
static_assert(std::is_same<decltype(&Recon_DvGetTestSwitches), ReconDvGetTestSwitchesFunction>::value, "Recon_DvGetTestSwitches is a ReconDvGetTestSwitchesFunction");
extern "C" __declspec(dllexport) int __cdecl Recon_DvGetSceneDumps()
{
    return Direct3d9::Scene::testDumps();
}
static_assert(std::is_same<decltype(&Recon_DvGetSceneDumps), ReconDvGetSceneDumpsFunction>::value, "Recon_DvGetSceneDumps is a ReconDvGetSceneDumpsFunction");

// Reconstruction-only diagnostic export: how many slots are real vs UNIMPLEMENTED stubs (counted over the 103 filled slots).
extern "C" __declspec(dllexport) void __cdecl Recon_GetSlotStats(unsigned *implemented, unsigned *unimplemented)
{
    unsigned n = 0;
    for (int i = 0; i < GL_API_SLOT_COUNT; ++i) if (g_implemented[i]) ++n;
    if (implemented) *implemented = n;
    if (unimplemented) *unimplemented = (GL_API_SLOT_COUNT - 1) - n;       // slot 67 is NULL in the original
}
