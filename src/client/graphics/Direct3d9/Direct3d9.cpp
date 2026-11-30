// Direct3d9.cpp -- the graphics plugin DLL recon_s207_r.dll, which takes the place of the original s207_r.dll ("Direct3d9_vsps"): GetApi, the
// 104-slot Gl_api table and the slot wrappers.
//
// Exports the single function GetApi (no arguments) exactly like the original: it only stores slot 0 (verify) and slot 1 (install) and
// returns the static table; install() fills slots 2..103 (all but 67, which the original leaves NULL) and creates the device.
//
// Slots that are not implemented yet (shaders, static shader state, textures) point to a stub that logs
// "UNIMPLEMENTED Gl_api slot <name> (#n)" once and returns 0/false/NULL -- no silent fake success. Recon_GetSlotStats reports the split.
#include "Direct3d9Internal.h"
#include "Direct3d9Engine.h"
#include "Direct3d9GraphicsData.h"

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
    void __cdecl api_remove() { removeDevice(); }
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
                if (rects.start && oldCapacity * sizeof(RECT) > 0x80) engineFree(rects.start);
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
    void __cdecl api_setPointSize(float size) { setRenderStateCached(D3DRS_POINTSIZE, floatBits(size)); }
    void __cdecl api_setPointSizeMin(float size) { setRenderStateCached(D3DRS_POINTSIZE_MIN, floatBits(size)); }
    void __cdecl api_setPointSizeMax(float size) { setRenderStateCached(D3DRS_POINTSIZE_MAX, floatBits(size)); }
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
        const HRESULT hr = device->Clear(0, nullptr, flags, colorValue, depthValue, stencilValue);
        if (FAILED(hr)) svc.fatal("Clear failed %d: %08x %08x %5.2f %08x", (unsigned)hr & 0xffffu, flags, colorValue, static_cast<double>(depthValue), stencilValue);
    }

    void __cdecl api_update(float elapsed)
    {
        elapsedTimeSum = static_cast<float>(static_cast<double>(elapsedTimeSum) + static_cast<double>(elapsed));
        ++updateCounter;
        const float c48[4] = { elapsedTimeSum, 0.0f, 0.0f, 0.0f };
        setVertexShaderConstantF(0x30, c48, 1);
    }

    void __cdecl api_beginScene()
    {
        if (displayModeChangedFlag && !desktopCompatible())
            setWindowedModeImpl(false, false);
        const HRESULT hr = device->BeginScene();
        if (FAILED(hr)) fatalHr("BeginScene failed %d", hr);
        resetCurrentStaticShader();
        beginFrameDynamicVertexBuffer();
        beginFrameDynamicIndexBuffer();
        resetLightSelection();
        drawIndexD3dBuffer = nullptr;
    }
    void __cdecl api_endScene()
    {
        const HRESULT hr = device->EndScene();
        if (FAILED(hr)) fatalHr("EndScene failed %d", hr);
    }
    bool __cdecl api_present() { return presentImpl(windowed, window, screenWidth, screenHeight); }
    bool __cdecl api_presentToWindow(HWND hwnd, int width, int height) { return presentImpl(true, hwnd, width, height); }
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
    void __cdecl api_setTextureTransform(int, bool, int, bool, const float *) {}                              // bare ret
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
    void __cdecl api_pixEndEvent(const wchar_t *) { D3DPERF_EndEvent(); }                                     // jmp thunk

    // fills slots 2..103, then creates the device
    bool __cdecl api_install(Gl_install *glInstall)
    {
        memset(g_stubLogged, 0, sizeof(g_stubLogged));
        // every slot but 0/1 first points at its UNIMPLEMENTED stub ...
#define GL_API_SLOT(index, ret, name, args, evidence) if (index >= 2 && index != 67) g_api.name = stub_##name;
#include "GlApiSlots.inc"
#undef GL_API_SLOT
        for (int i = 2; i < GL_API_SLOT_COUNT; ++i) g_implemented[i] = false;
        // ... then the implemented ones override them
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
        if (noPixelShadersHook)                       // shader capability < 1.1: the alpha fade slot becomes a bare `ret`
            g_api.setAlphaFadeOpacity = api_setAlphaFadeOpacityNoPixelShaders;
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

// Diagnostic export that the original does not have: how many slots are real vs UNIMPLEMENTED stubs (counted over the 103 filled slots).
extern "C" __declspec(dllexport) void __cdecl Recon_GetSlotStats(unsigned *implemented, unsigned *unimplemented)
{
    unsigned n = 0;
    for (int i = 0; i < GL_API_SLOT_COUNT; ++i) if (g_implemented[i]) ++n;
    if (implemented) *implemented = n;
    if (unimplemented) *unimplemented = (GL_API_SLOT_COUNT - 1) - n;       // slot 67 is NULL in the original
}
