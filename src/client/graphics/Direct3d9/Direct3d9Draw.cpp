// transforms, lights, fog, alpha fade and the 25 draw calls of s207_r.dll
// Direct3d9Draw.cpp
//
//   setViewport, setScissorRect, setWorldToCameraTransform, setProjectionMatrix, setFog,
//   setObjectToWorldTransformAndScale (with the scaled rows and the copy for the lights), setAlphaFadeOpacity, setBloomEnabled,
//   setLights, the light colour accessors, the light selection, the light constants (selection changed / unchanged),
//   setIndexBuffer, setVertexBuffer, setVertexBufferVector, the 25 draw functions (common prologue = prepareDraw) and the
//   quad index buffer
//
// Improvement: the device calls are counted (RenderStatisticsApi.h); with [ClientImprovements] fastRendering setVertexBuffer /
// setVertexBufferVector leave out a SetVertexDeclaration of the declaration the device already holds (Direct3d9StateCache.h).
// Improvement: with the scene target active (Direct3d9SceneTarget.h; [ClientImprovements] renderScale) the viewport, the scissor rectangle and c9 reach the
// device scaled for a scene image, and every draw tells the scene target first; inactive, each hook is one false bool.  With msaaAlphaToCoverage the
// scene target sets the vendor alpha to coverage switch there, after prepareDraw (the pass's alpha test and blending are known then).
//
// Floating point: the original evaluates these expressions on the x87 stack and rounds to float only where the code stores a float.
// They are written with double intermediates and explicit float stores, i.e. they reproduce the original under 53-bit precision
// control (the CRT default). OPEN: the real client runs the x87 at 24-bit precision control --
// FloatingPointUnit::install (SwgClient_r.exe, from Os::install) sets cw = (cw & 0xF0FF) | 0x3F and
// FloatingPointUnit::update restores it every frame -- so multi-term x87 chains (the light-space dot products below) can
// differ from these double evaluations in the last bit there. A comparison with the original under that setting was identical for
// every scenario that could be run; the light upload was not among them.
#include "Direct3d9Internal.h"
#include "Direct3d9Engine.h"
#include "Direct3d9StateCache.h"
#include "Direct3d9SceneTarget.h"         // improvement: [ClientImprovements] renderScale, the scene target
#include "Direct3d9SoftShadows.h"         // improvement: [ClientImprovements] shadowSoftness, the marker's armed draw
#include "Direct3d9Timing.h"              // the breakdown timers (measurement only)
#include "Direct3d9HdrMeasure.h"          // improvement: the HDR measurement, test switches only

#include <cmath>
#include <cstring>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace Direct3d9
{
    int viewportX = 0, viewportY = 0, viewportWidth = 0, viewportHeight = 0;
    uint32_t viewportMinZBits = 0, viewportMaxZBits = 0;

    bool alphaFadeBloomDirty = false;
    bool alphaFadeEnabled = false;
    uint8_t passColorWriteMask = 0;
    uint8_t passAlphaTestReference = 0;
    uint8_t passAlphaBlendEnable = 0;
    float alphaFadeConstant[4] = { 0.0f, 0.0f, 0.0f, 1.0f };   // c0 fade enabled, c1 bloom enabled, c3 opacity; static initialiser

    const void *badVertexShaderStaticShader = nullptr;   // set by Gl_api::setBadVertexShaderStaticShader, used by the shader code
    float projectionMatrix[16];
    float viewMatrix[16];
    float viewProjectionMatrix[16];
    float objectToWorldMatrix[16];
    bool matricesDirty = false;
    uint32_t fogColor = 0;

    int drawVertexBase = 0;
    int drawVertexCount = 0;
    int drawIndexStart = 0;
    int drawIndexCount = 0;
    int streamsUsed = 1;
    int quadIndexCapacity = 0;
    void *quadIndexBuffer = nullptr;        // StaticIndexBuffer, exe class
    IDirect3DIndexBuffer9 *drawIndexD3dBuffer = nullptr;
}

namespace
{
    using namespace Direct3d9;

    // ---- lights ------------------------------------------------------------------------------------------------------------------
    bool s_lightsDirty = false;             // set by many entry points, never cleared by the original
    bool s_lightStyle = false;              // selects which of the two colour blocks of a Light is read
    float s_ambientBase[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    float s_cameraPosition[3] = {};
    float s_objectPosition[3] = {};
    float s_objectRotation[12] = { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0 };   // 3x4 object->world used for light space; identity from the static initialiser
    std::vector<const void *> s_lightList;

    // current selection: the "signature" compared with the previous one
    struct LightSelection
    {
        uint8_t byte0;                      // +0x00 (never written by the original)
        uint8_t style;                      // +0x01
        float ambient[4];                   // +0x04..+0x10
        const void *parallelMain;           // +0x14
        const void *parallelExtra[2];       // +0x18, +0x1c
        const void *pointMain;              // +0x20
        const void *pointExtra[4];          // +0x24..+0x30
    };
    SWG_ORIGINAL_LAYOUT(sizeof(LightSelection) == 0x34, "LightSelection mirrors the original's 0x34 byte block");
    // static initialisers: both ambient colours start as (0, 0, 0, 1)
    LightSelection s_current = { 0, 0, { 0.0f, 0.0f, 0.0f, 1.0f }, nullptr, { nullptr, nullptr }, nullptr, { nullptr, nullptr, nullptr, nullptr } };
    LightSelection s_previous = { 0, 0, { 0.0f, 0.0f, 0.0f, 1.0f }, nullptr, { nullptr, nullptr }, nullptr, { nullptr, nullptr, nullptr, nullptr } };

    // Light object (exe class): type at +0xa0; two colour blocks selected by the lighting style.  (The offsets are EngineObjectLayout.h's --
    // the original's on x86: type +0xa0, colours A +0xa4 / +0xbc, intensities B +0xb4 / +0xcc, colours B +0xd0 / +0xe8, intensities A +0xe0 / +0xf8,
    // attenuation +0x100)
    namespace LightLayout = EngineObjectLayout::Light;
    inline int lightType(const void *l) { return *reinterpret_cast<const int *>(reinterpret_cast<const char *>(l) + LightLayout::type); }
    inline const float *lightColorA(const void *l) { return reinterpret_cast<const float *>(reinterpret_cast<const char *>(l) + (s_lightStyle ? LightLayout::colorA1 : LightLayout::colorA0)); }
    inline float lightIntensityB(const void *l) { return *reinterpret_cast<const float *>(reinterpret_cast<const char *>(l) + (s_lightStyle ? LightLayout::intensityB1 : LightLayout::intensityB0)); }
    inline const float *lightColorB(const void *l) { return reinterpret_cast<const float *>(reinterpret_cast<const char *>(l) + (s_lightStyle ? LightLayout::colorB1 : LightLayout::colorB0)); }
    inline float lightIntensityA(const void *l) { return *reinterpret_cast<const float *>(reinterpret_cast<const char *>(l) + (s_lightStyle ? LightLayout::intensityA1 : LightLayout::intensityA0)); }
    inline const float *lightAttenuation(const void *l) { return reinterpret_cast<const float *>(reinterpret_cast<const char *>(l) + LightLayout::attenuation); }
    inline const float *lightTransform(const void *l) { return svc.getTransformObjectToWorld(SWG_THIS_ARG(l)); }

    // insertion into a descending-intensity slot list: the new light replaces the first weaker one and the displaced light moves on
    // (the original returns the leftover to the caller's loop; a light that fits nowhere is dropped)
    void insertLight(const void **slots, int count, const void *light, float (*intensity)(const void *))
    {
        for (int i = 0; i < count && light; ++i)
        {
            if (slots[i] == nullptr || intensity(slots[i]) < intensity(light))
            {
                const void *displaced = slots[i];
                slots[i] = light;
                light = displaced;
            }
        }
    }
    float intensityA(const void *l) { return lightIntensityA(l); }
    float intensityB(const void *l) { return lightIntensityB(l); }

    // the light selection is unchanged: only the object dependent constants (camera and main light in object space)
    void uploadLightConstantsUnchanged()
    {
        if (!s_current.parallelMain) return;
        const double dx = static_cast<double>(s_cameraPosition[0]) - static_cast<double>(s_objectPosition[0]);
        const float dy = static_cast<float>(static_cast<double>(s_cameraPosition[1]) - static_cast<double>(s_objectPosition[1]));
        const float dz = static_cast<float>(static_cast<double>(s_cameraPosition[2]) - static_cast<double>(s_objectPosition[2]));
        const float *m = s_objectRotation;       // m00 m01 m02 tx / m10 m11 m12 ty / m20 m21 m22 tz
        float block[8];
        block[0] = static_cast<float>((static_cast<double>(dy) * m[4] + static_cast<double>(dz) * m[8]) + dx * m[0]);
        block[1] = static_cast<float>((dx * m[1] + static_cast<double>(dy) * m[5]) + static_cast<double>(dz) * m[9]);
        block[2] = static_cast<float>((m[2] * dx + static_cast<double>(dy) * m[6]) + static_cast<double>(dz) * m[10]);
        block[3] = 1.0f;
        const float *t = lightTransform(s_current.parallelMain);
        const double lx = t[2], ly = t[6], lz = t[10];
        const float d = static_cast<float>((m[8] * lz + ly * m[4]) + lx * m[0]);
        const float e = static_cast<float>((lx * m[1] + lz * m[9]) + ly * m[5]);
        const float f = static_cast<float>((lx * m[2] + lz * m[10]) + ly * m[6]);
        block[4] = -d;
        block[5] = -e;
        block[6] = -f;
        block[7] = 1.0f;
        setVertexShaderConstantF(40, block, 2);
        setPixelShaderConstantF(0, block + 4, 1);
    }

    // the selection changed: upload ambient + all selected lights (28 vertex shader constant registers from c16)
    void uploadLightConstants()
    {
        float buf[112];
        memset(buf, 0, sizeof(buf));
        buf[0] = s_current.ambient[0];
        buf[1] = s_current.ambient[1];
        buf[2] = s_current.ambient[2];
        buf[3] = s_current.ambient[3];

        // main parallel light: registers 1..3 (direction, colour A, colour B) and the pixel shader constants 0..2
        if (const void *light = s_current.parallelMain)
        {
            const float *t = lightTransform(light);
            const float lx = t[2], ly = t[6], lz = t[10];
            float *r = buf + 4;
            r[0] = -lx;
            r[1] = -ly;
            r[2] = -lz;
            const float *ca = lightColorA(light);
            r[4] = ca[1]; r[5] = ca[2]; r[6] = ca[3]; r[7] = ca[0];
            const float *cb = lightColorB(light);
            r[8] = cb[1]; r[9] = cb[2]; r[10] = cb[3]; r[11] = cb[0];
            const float *m = s_objectRotation;
            float pixel[12];
            pixel[0] = -static_cast<float>((static_cast<double>(m[8]) * lz + static_cast<double>(m[4]) * ly) + static_cast<double>(lx) * m[0]);
            pixel[1] = -static_cast<float>((static_cast<double>(m[9]) * lz + static_cast<double>(m[5]) * ly) + static_cast<double>(m[1]) * lx);
            pixel[2] = -static_cast<float>((static_cast<double>(m[10]) * lz + static_cast<double>(m[6]) * ly) + static_cast<double>(m[2]) * lx);
            pixel[3] = 1.0f;
            memcpy(pixel + 4, r + 4, 4 * sizeof(float));
            memcpy(pixel + 8, r + 8, 4 * sizeof(float));
            setPixelShaderConstantF(0, pixel, 3);

            // the DOT3 light (lightData.dot3[0], c40 .. c43) is the main parallel light too: the original builds it in the same block (in stack locals that
            // overlap the last four registers of the 28 register upload): c40 the camera in object space, c41 the pixel shader's -direction, c42 / c43 the two colours.  Without
            // them the DOT3 terrain shaders (vertex_program/terrain_dot3_*.vsh: "diffuse" without the main light, "dot3Color" = c42 * vertex colour) get no sunlight at all.
            // x87 evaluation order: dx stays on the x87 stack (not rounded to float), dy and dz are stored as floats; x = (m20 * dz + m10 * dy) + dx * m00, y = (m21 * dz + m11 * dy)
            // m01 * dx, z = (m22 * dz + m12 * dy) + m02 * dx
            const double cdx = static_cast<double>(s_cameraPosition[0]) - static_cast<double>(s_objectPosition[0]);
            const float cdy = static_cast<float>(static_cast<double>(s_cameraPosition[1]) - static_cast<double>(s_objectPosition[1]));
            const float cdz = static_cast<float>(static_cast<double>(s_cameraPosition[2]) - static_cast<double>(s_objectPosition[2]));
            float *dot3 = buf + 96;                                             // register 40 of the block that starts at c16
            dot3[0] = static_cast<float>((static_cast<double>(m[8]) * cdz + static_cast<double>(m[4]) * cdy) + cdx * m[0]);
            dot3[1] = static_cast<float>((static_cast<double>(m[9]) * cdz + static_cast<double>(m[5]) * cdy) + static_cast<double>(m[1]) * cdx);
            dot3[2] = static_cast<float>((static_cast<double>(m[10]) * cdz + static_cast<double>(m[6]) * cdy) + static_cast<double>(m[2]) * cdx);
            dot3[3] = 1.0f;
            memcpy(dot3 + 4, pixel, 4 * sizeof(float));                         // c41 = (-direction in object space, 1)
            memcpy(dot3 + 8, pixel + 4, 4 * sizeof(float));                     // c42 = colour A
            memcpy(dot3 + 12, pixel + 8, 4 * sizeof(float));                    // c43 = colour B
        }
        else
        {
            static const float s_noLight[12] = {};
            setPixelShaderConstantF(0, s_noLight, 3);
        }
        // extra parallel lights: registers 4..7 (direction, colour A)
        for (int i = 0; i < 2; ++i)
        {
            const void *light = s_current.parallelExtra[i];
            if (!light) continue;
            const float *t = lightTransform(light);
            float *r = buf + 16 + i * 8;
            r[0] = -t[2];
            r[1] = -t[6];
            r[2] = -t[10];
            const float *ca = lightColorA(light);
            r[4] = ca[1]; r[5] = ca[2]; r[6] = ca[3]; r[7] = ca[0];
        }
        // main point light: registers 8..11 (position, colour A, attenuation, colour B)
        float *p = buf + 32;
        if (const void *light = s_current.pointMain)
        {
            const float *t = lightTransform(light);
            p[0] = t[3]; p[1] = t[7]; p[2] = t[11]; p[3] = 1.0f;
            const float *ca = lightColorA(light);
            p[4] = ca[1]; p[5] = ca[2]; p[6] = ca[3]; p[7] = ca[0];
            const float *att = lightAttenuation(light);
            p[8] = att[0]; p[9] = att[1]; p[10] = att[2]; p[11] = 0.0f;
            const float *cb = lightColorB(light);
            p[12] = cb[1]; p[13] = cb[2]; p[14] = cb[3]; p[15] = cb[0];
        }
        else
            p[8] = 1.0f;
        // extra point lights: 3 registers each (position, colour A, attenuation) from register 12
        for (int i = 0; i < 4; ++i)
        {
            float *r = buf + 48 + i * 12;
            if (const void *light = s_current.pointExtra[i])
            {
                const float *t = lightTransform(light);
                r[0] = t[3]; r[1] = t[7]; r[2] = t[11]; r[3] = 1.0f;
                const float *ca = lightColorA(light);
                r[4] = ca[1]; r[5] = ca[2]; r[6] = ca[3]; r[7] = ca[0];
                const float *att = lightAttenuation(light);
                r[8] = att[0]; r[9] = att[1]; r[10] = att[2]; r[11] = 0.0f;
            }
            else
                r[8] = 1.0f;
        }
        setVertexShaderConstantF(16, buf, 28);
    }

    // field by field (floats compare as floats: NaN differs, +0 equals -0)
    bool selectionChanged(const LightSelection &a, const LightSelection &b)
    {
        return a.byte0 != b.byte0 || a.style != b.style || !(a.ambient[0] == b.ambient[0]) || !(a.ambient[1] == b.ambient[1]) ||
               !(a.ambient[2] == b.ambient[2]) || !(a.ambient[3] == b.ambient[3]) || a.parallelMain != b.parallelMain ||
               a.parallelExtra[0] != b.parallelExtra[0] || a.parallelExtra[1] != b.parallelExtra[1] || a.pointMain != b.pointMain ||
               a.pointExtra[0] != b.pointExtra[0] || a.pointExtra[1] != b.pointExtra[1] || a.pointExtra[2] != b.pointExtra[2] ||
               a.pointExtra[3] != b.pointExtra[3];
    }

    // pick the lights that matter for the next draw and upload their constants when the selection changed
    void updateLights()
    {
        if (!s_lightsDirty) return;
        const Timing::Scope timing(RenderTimingApi::P_updateLights);   // measurement only
        s_current.style = s_lightStyle ? 1 : 0;
        s_current.parallelExtra[0] = s_current.parallelExtra[1] = nullptr;
        s_current.pointMain = nullptr;
        s_current.pointExtra[0] = s_current.pointExtra[1] = s_current.pointExtra[2] = s_current.pointExtra[3] = nullptr;
        s_current.parallelMain = nullptr;
        s_current.ambient[0] = s_ambientBase[0];
        s_current.ambient[1] = s_ambientBase[1];
        s_current.ambient[2] = s_ambientBase[2];
        s_current.ambient[3] = s_ambientBase[3];
        // slot groups: parallel {main, extra[2]}, point {main, extra[4]}
        const void *parallel[3] = {};
        const void *point[5] = {};
        for (const void *light : s_lightList)
        {
            const int type = lightType(light);
            if (type == 0)                                 // ambient: accumulate the colour (x87 float adds)
            {
                const float *c = lightColorA(light);
                s_current.ambient[0] = static_cast<float>(static_cast<double>(s_current.ambient[0]) + c[1]);
                s_current.ambient[1] = static_cast<float>(static_cast<double>(s_current.ambient[1]) + c[2]);
                s_current.ambient[2] = static_cast<float>(static_cast<double>(s_current.ambient[2]) + c[3]);
            }
            else if (type == 1)
            {
                // main slot sorted by intensity A, overflow into the two extra slots sorted by intensity B
                const void *carry = light;
                if (parallel[0] == nullptr || intensityA(parallel[0]) < intensityA(carry))
                {
                    const void *displaced = parallel[0];
                    parallel[0] = carry;
                    carry = displaced;
                }
                if (carry) insertLight(parallel + 1, 2, carry, intensityB);
            }
            else if (type == 3)
            {
                const void *carry = light;
                if (point[0] == nullptr || intensityA(point[0]) < intensityA(carry))
                {
                    const void *displaced = point[0];
                    point[0] = carry;
                    carry = displaced;
                }
                if (carry) insertLight(point + 1, 4, carry, intensityB);
            }
        }
        s_current.parallelMain = parallel[0];
        s_current.parallelExtra[0] = parallel[1];
        s_current.parallelExtra[1] = parallel[2];
        s_current.pointMain = point[0];
        for (int i = 0; i < 4; ++i) s_current.pointExtra[i] = point[1 + i];

        if (selectionChanged(s_current, s_previous))
        {
            uploadLightConstants();
            s_previous = s_current;
            return;
        }
        uploadLightConstantsUnchanged();
        s_previous = s_current;
    }

    // ---- common draw prologue (the first ~0x100 bytes of every draw function) ---------------------------------------------------
    void prepareDraw()
    {
        const Timing::Scope timing(RenderTimingApi::P_prepareDraw);   // measurement only
        updateLights();
        if (renderStateCache[D3DRS_FOGVERTEXMODE] != 0) setRenderState(D3DRS_FOGVERTEXMODE, 0);
        if (matricesDirty)
        {
            float m[32];
            multiplyMatrices(m, viewProjectionMatrix, objectToWorldMatrix);
            memcpy(m + 16, objectToWorldMatrix, 16 * sizeof(float));
            setVertexShaderConstantF(0, m, 8);
            matricesDirty = false;
        }
        unsigned alphaReference;
        if (!alphaFadeEnabled)
        {
            setRenderStateCached(D3DRS_COLORWRITEENABLE, passColorWriteMask);
            setRenderStateCached(D3DRS_ALPHABLENDENABLE, passAlphaBlendEnable);
            alphaReference = passAlphaTestReference;
        }
        else
        {
            unsigned writeMask = passColorWriteMask;
            if (passAlphaBlendEnable == 0) writeMask &= 0xfffffff7u;
            if (renderStateCache[D3DRS_COLORWRITEENABLE] != writeMask) setRenderState(D3DRS_COLORWRITEENABLE, writeMask);
            setRenderStateCached(D3DRS_ALPHABLENDENABLE, 1);
            alphaReference = static_cast<unsigned>(static_cast<int>(static_cast<double>(passAlphaTestReference) * static_cast<double>(alphaFadeConstant[3])));
        }
        setRenderStateCached(D3DRS_ALPHAREF, alphaReference);
        if (alphaFadeBloomDirty) setPixelShaderConstantF(7, alphaFadeConstant, 1);
    }

    void drawPrimitive(D3DPRIMITIVETYPE type, int startVertex, int primitiveCount)
    {
        prepareDraw();
        StateCache::count(RenderStatisticsApi::C_draws);
        StateCache::count(RenderStatisticsApi::C_primitives, static_cast<uint32_t>(primitiveCount));
        // improvement ([ClientImprovements] renderScale, Direct3d9SceneTarget.h): the c9 bias of the draw, the scene's dirty flag; a draw hook may take it;
        // msaaAlphaToCoverage: the vendor switch for this draw (prepareDraw's rule: off for the blended shadow quad below)
        if (Scene::active() && Scene::beforeDraw(type, startVertex, primitiveCount, false))
            return;
        // improvement ([ClientImprovements] shadowSoftness, Direct3d9SoftShadows.h): the draw the game's shadow marker armed goes to the soft passes; with
        // the key at 0 (or refused) one false bool
        if (SoftShadows::active && SoftShadows::drawPrimitive(type, startVertex, primitiveCount))
            return;
        const Timing::Scope timing(RenderTimingApi::P_deviceDraw);   // measurement only
        if (Hdr::g_variants) Hdr::beforeDraw();                     // improvement (hdrHighlights, Direct3d9Hdr.h): this draw's saturated variant or not
        if (HdrMeasure::active()) HdrMeasure::beforeWrite();        // improvement (test switches only): the HDR measurement (Direct3d9HdrMeasure.h)
        device->DrawPrimitive(type, static_cast<UINT>(startVertex), static_cast<UINT>(primitiveCount));
        if (HdrMeasure::active()) HdrMeasure::afterWrite(0, static_cast<unsigned>(type), static_cast<unsigned>(primitiveCount));
    }

    void drawIndexedPrimitive(D3DPRIMITIVETYPE type, int baseVertex, unsigned minVertex, unsigned vertexCount, unsigned startIndex, unsigned primitiveCount)
    {
        prepareDraw();
        StateCache::count(RenderStatisticsApi::C_draws);
        StateCache::count(RenderStatisticsApi::C_primitives, primitiveCount);
        SoftShadows::otherDraw();                                   // improvement (shadowSoftness): a marker never lasts past another draw (a store)
        if (Scene::active() && Scene::beforeDraw(type, baseVertex, static_cast<int>(primitiveCount), true))   // improvement (Direct3d9SceneTarget.h)
            return;
        const Timing::Scope timing(RenderTimingApi::P_deviceDraw);   // measurement only
        if (Hdr::g_variants) Hdr::beforeDraw();                     // improvement (hdrHighlights, Direct3d9Hdr.h): this draw's saturated variant or not
        if (HdrMeasure::active()) HdrMeasure::beforeWrite();        // improvement (test switches only)
        device->DrawIndexedPrimitive(type, baseVertex, minVertex, vertexCount, startIndex, primitiveCount);
        if (HdrMeasure::active()) HdrMeasure::afterWrite(0, static_cast<unsigned>(type), primitiveCount);
    }
}

// --------------------------------------------------------------------------------------------------- state entry points
namespace Direct3d9
{
    // called from beginScene: forget the previous light selection so the first draw of a frame uploads the lights again
    void resetLightSelection() { s_previous.byte0 = 1; }

    void setLightsImpl(const StlportLightVector &lights)
    {
        const Timing::Scope timing(RenderTimingApi::P_setLights);   // measurement only
        s_lightList.assign(lights.start, lights.finish);
        s_lightsDirty = true;
    }

    void setLightingStyle(bool style) { s_lightStyle = style; s_lightsDirty = true; }
    // the ambient light base the static shader pass code sets (r, g, b = 1 when the vertex colours carry precalculated lighting)
    void setAmbientBase(float r, float g, float b, float a) { s_ambientBase[0] = r; s_ambientBase[1] = g; s_ambientBase[2] = b; s_ambientBase[3] = a; }

    void setViewportImpl(int x, int y, int w, int h, uint32_t minZBits, uint32_t maxZBits)
    {
        viewportMinZBits = minZBits;
        viewportY = y;
        viewportX = x;
        viewportMaxZBits = maxZBits;
        viewportWidth = w;
        viewportHeight = h;
        StateCache::count(RenderStatisticsApi::C_viewport);
        Hdr::noteViewport();                     // improvement: a bool store (the convert pass puts the device's viewport back)
        if (Scene::active())
        {
            Scene::setViewport();                // improvement: the device's viewport and c9 for the bound target's scale (the game's values stay above)
            return;
        }
        D3DVIEWPORT9 vp;
        vp.X = static_cast<DWORD>(x);
        vp.Y = static_cast<DWORD>(y);
        vp.Width = static_cast<DWORD>(w);
        vp.Height = static_cast<DWORD>(h);
        memcpy(&vp.MinZ, &minZBits, sizeof(float));
        memcpy(&vp.MaxZ, &maxZBits, sizeof(float));
        const HRESULT hr = device->SetViewport(&vp);
        if (FAILED(hr)) fatalHr("SetViewport failed %d", hr);
        // screen space -> clip space scale/bias for the vertex shaders (c9)
        float c9[4];
        c9[0] = static_cast<float>(2.0 / static_cast<double>(w));
        c9[1] = static_cast<float>(-2.0 / static_cast<double>(h));
        c9[2] = static_cast<float>(-1.0 - static_cast<double>(x + x) / static_cast<double>(w));
        c9[3] = static_cast<float>(static_cast<double>(y + y) / static_cast<double>(h) + 1.0);
        setVertexShaderConstantF(9, c9, 1);
    }

    void setScissorRectImpl(bool enabled, int x, int y, int w, int h)
    {
        setRenderStateCached(D3DRS_SCISSORTESTENABLE, enabled ? 1u : 0u);
        if (Scene::active())
        {
            // improvement: the game's rectangle is kept and reaches the device scaled for a scene image (Direct3d9SceneTarget.h)
            scissorEnabled = enabled;
            if (enabled)
            {
                scissorX = x;
                scissorY = y;
                scissorWidth = w;
                scissorHeight = h;
                StateCache::count(RenderStatisticsApi::C_scissor);
                Scene::setScissor();
            }
            return;
        }
        if (enabled)
        {
            RECT rect = { x, y, x + w, y + h };
            Hdr::noteScissor(rect.left, rect.top, rect.right, rect.bottom);   // improvement: kept for the convert pass (no Direct3D call)
            StateCache::count(RenderStatisticsApi::C_scissor);
            const HRESULT hr = device->SetScissorRect(&rect);
            if (FAILED(hr)) fatalHr("SetSissorRect failed %d", hr);
        }
    }

    void setWorldToCameraTransformImpl(const float *transform12, const float *cameraPosition)
    {
        s_cameraPosition[0] = cameraPosition[0];
        s_cameraPosition[1] = cameraPosition[1];
        s_cameraPosition[2] = cameraPosition[2];
        s_lightsDirty = true;
        memcpy(viewMatrix, transform12, 12 * sizeof(float));
        const float c8[4] = { cameraPosition[0], cameraPosition[1], cameraPosition[2], 0.0f };
        setVertexShaderConstantF(8, c8, 1);
        multiplyMatrices(viewProjectionMatrix, projectionMatrix, viewMatrix);
    }

    void setProjectionMatrixImpl(const float *matrix16)
    {
        memcpy(projectionMatrix, matrix16, 16 * sizeof(float));
        multiplyMatrices(viewProjectionMatrix, projectionMatrix, viewMatrix);
    }

    // object->world with the scale applied to the rows; the unscaled rotation/translation is kept for lighting
    void setObjectToWorldTransformAndScaleImpl(const float *t, const float *scale)
    {
        const Timing::Scope timing(RenderTimingApi::P_setObjectToWorld);   // measurement only
        matricesDirty = true;
        float *o = objectToWorldMatrix;
        o[0] = scale[0] * t[0];  o[1] = t[1] * scale[0];  o[2] = t[2] * scale[0];  o[3] = t[3];
        o[4] = t[4] * scale[1];  o[5] = t[5] * scale[1];  o[6] = t[6] * scale[1];  o[7] = t[7];
        o[8] = t[8] * scale[2];  o[9] = t[9] * scale[2];  o[10] = t[10] * scale[2]; o[11] = t[11];
        memcpy(s_objectRotation, t, 12 * sizeof(float));
        s_objectPosition[0] = s_objectRotation[3];
        s_objectPosition[1] = s_objectRotation[7];
        s_objectPosition[2] = s_objectRotation[11];
        s_lightsDirty = true;
    }

    void setFogImpl(bool enabled, float density, const uint32_t *color)
    {
        if (!enabled)
        {
            setRenderStateCached(D3DRS_FOGENABLE, 0);
            return;
        }
        fogColor = *color;
        setRenderStateCached(D3DRS_FOGENABLE, 1);
        setRenderStateCached(D3DRS_FOGCOLOR, fogColor);
        setRenderStateCached(D3DRS_FOGVERTEXMODE, 2);
        const float c10[4] = { 0.0f, 0.0f, density, density * density };
        setVertexShaderConstantF(10, c10, 1);
    }

    void setAlphaFadeOpacityImpl(bool enabled, float opacity)
    {
        if (alphaFadeEnabled != enabled)
        {
            alphaFadeEnabled = enabled;
            alphaFadeConstant[0] = enabled ? 1.0f : 0.0f;
            alphaFadeBloomDirty = true;
        }
        if (opacity != alphaFadeConstant[3])
        {
            alphaFadeConstant[3] = opacity;
            alphaFadeBloomDirty = true;
        }
    }

    void setBloomEnabledImpl(bool enabled)
    {
        alphaFadeBloomDirty = true;
        alphaFadeConstant[1] = enabled ? 1.0f : 0.0f;
    }

    // user constant uploads through setVertexShaderConstantF (Gl_api slots 55 / 56)
    void setVertexShaderUserConstantsImpl(int index, float c0, float c1, float c2, float c3)
    {
        const float v[4] = { c0, c1, c2, c3 };
        setVertexShaderConstantF(static_cast<unsigned>(index + 52), v, 1);
    }
    void setPixelShaderUserConstantsImpl(const float *constants, int count)
    {
        setPixelShaderConstantF(8, constants, static_cast<unsigned>(count));
    }

    // D3DXMatrixMultiply(out, a, b) = a * b (row vector convention), the statically linked D3DX code.
    // The products are rounded to float; the association order of the four-term sums matches the original code (random
    // inputs): rows 0 and 3 add (t0 + t1) + (t2 + t3), rows 1 and 2 add ((t0 + t1) + t2) + t3.
    // (Only products with a right hand side whose last row is (0, 0, 0, 1) -- every use in this plugin -- were probed.)
    void multiplyMatrices(float *out, const float *a, const float *b)
    {
        float r[16];
        for (int i = 0; i < 4; ++i)
        {
            for (int j = 0; j < 4; ++j)
            {
                const float t0 = a[i * 4 + 0] * b[0 * 4 + j];
                const float t1 = a[i * 4 + 1] * b[1 * 4 + j];
                const float t2 = a[i * 4 + 2] * b[2 * 4 + j];
                const float t3 = a[i * 4 + 3] * b[3 * 4 + j];
                const float s01 = t0 + t1;
                r[i * 4 + j] = (i == 0 || i == 3) ? s01 + (t2 + t3) : (s01 + t2) + t3;
            }
        }
        memcpy(out, r, sizeof(r));
    }
}

// ------------------------------------------------------------------------------------------------- index / quad buffers
namespace Direct3d9
{
    // the shared index buffer {0,1,2, 0,2,3} + 4k that turns quad lists into triangle lists
    void createQuadIndexBuffer(int quadCount)
    {
        int capacity = quadCount;
        if (quadIndexCapacity != 0)
        {
            if (quadIndexBuffer)
            {
                typedef void (__thiscall *DeletingDtor)(void *, unsigned);
                (*static_cast<DeletingDtor **>(quadIndexBuffer))[0](quadIndexBuffer, 1);
            }
            quadIndexBuffer = nullptr;
            for (capacity = quadIndexCapacity; capacity < quadCount; capacity *= 2) {}
        }
        quadIndexCapacity = capacity;
        // (the StaticIndexBuffer's size and fields are EngineObjectLayout.h's -- the original's 0x18 bytes, +0x14 / +0xc / +0x10 on x86)
        namespace IndexLayout = EngineObjectLayout::StaticIndexBuffer;
        void *memory = engineAllocate(static_cast<unsigned>(IndexLayout::size));      // operator new
        svc.constructStaticIndexBuffer(SWG_THIS_ARG(memory), capacity * 6);
        quadIndexBuffer = memory;
        unsigned char *bytes = static_cast<unsigned char *>(memory);
        bytes[IndexLayout::readOnly] = 0;
        void *graphicsData = *reinterpret_cast<void **>(bytes + IndexLayout::graphicsData);
        typedef void *(__thiscall *LockFn)(void *, bool);
        typedef void (__thiscall *UnlockFn)(void *);
        void **vtable = *static_cast<void ***>(graphicsData);
        uint16_t *indices = static_cast<uint16_t *>(reinterpret_cast<LockFn>(vtable[1])(graphicsData, false));
        *reinterpret_cast<void **>(bytes + IndexLayout::indexData) = indices;
        uint16_t base = 0;
        for (int i = 0; i < quadIndexCapacity; ++i)
        {
            indices[0] = base;
            indices[1] = static_cast<uint16_t>(base + 1);
            indices[2] = static_cast<uint16_t>(base + 2);
            indices[3] = base;
            indices[4] = static_cast<uint16_t>(base + 2);
            indices[5] = static_cast<uint16_t>(base + 3);
            indices += 6;
            base = static_cast<uint16_t>(base + 4);
        }
        reinterpret_cast<UnlockFn>(vtable[2])(graphicsData);
        *reinterpret_cast<void **>(bytes + IndexLayout::indexData) = nullptr;
    }

    void destroyQuadIndexBuffer()
    {
        if (quadIndexBuffer)
        {
            typedef void (__thiscall *DeletingDtor)(void *, unsigned);
            (*static_cast<DeletingDtor **>(quadIndexBuffer))[0](quadIndexBuffer, 1);
        }
        quadIndexBuffer = nullptr;
    }

    // HardwareIndexBuffer: +4 kind (0 static / 1 dynamic), static: +8 count, +0xc Direct3d9_StaticIndexBufferData
    // dynamic: +8 Direct3d9_DynamicIndexBufferData (startIndex +4, count +8)
    void setIndexBufferImpl(const void *hardwareIndexBuffer)
    {
        const char *b = static_cast<const char *>(hardwareIndexBuffer);
        if (*reinterpret_cast<const int *>(b + EngineObjectLayout::HardwareIndexBuffer::type) == 0)
        {
            drawIndexCount = *reinterpret_cast<const int *>(b + EngineObjectLayout::StaticIndexBuffer::numberOfIndices);
            drawIndexStart = 0;
            const char *data = *reinterpret_cast<const char *const *>(b + EngineObjectLayout::StaticIndexBuffer::graphicsData);
            drawIndexD3dBuffer = *reinterpret_cast<IDirect3DIndexBuffer9 *const *>(data + DataLayout::staticIndexBuffer);
        }
        else
        {
            const char *dyn = *reinterpret_cast<const char *const *>(b + EngineObjectLayout::DynamicIndexBuffer::graphicsData);
            drawIndexCount = *reinterpret_cast<const int *>(dyn + DataLayout::dynamicIndexCount);
            drawIndexStart = *reinterpret_cast<const int *>(dyn + DataLayout::dynamicIndexStart);
            drawIndexD3dBuffer = dynamicIndexD3dBuffer();
        }
        if (currentIndexBuffer != drawIndexD3dBuffer)
        {
            currentIndexBuffer = drawIndexD3dBuffer;
            StateCache::count(RenderStatisticsApi::C_indices);
            const Timing::Scope timing(RenderTimingApi::P_deviceSetIndices);   // measurement only
            const HRESULT hr = device->SetIndices(drawIndexD3dBuffer);
            if (FAILED(hr)) fatalHr("SetIndices failed %d", hr);
        }
    }

    // HardwareVertexBuffer: +0xc kind (0 static / 1 dynamic), +0x10 data, +0x18 vertex count (static)
    void setVertexBufferImpl(const void *hardwareVertexBuffer)
    {
        if (skinningActive)
            endSkinning();                                                              // a new vertex buffer ends a skinned draw
        const char *b = static_cast<const char *>(hardwareVertexBuffer);
        IDirect3DVertexBuffer9 *vb = nullptr;
        int stride = 0;
        void *declaration = nullptr;
        const int kind = *reinterpret_cast<const int *>(b + EngineObjectLayout::HardwareVertexBuffer::type);
        if (kind == 0)
        {
            const char *data = *reinterpret_cast<const char *const *>(b + EngineObjectLayout::StaticVertexBuffer::graphicsData);
            vb = *reinterpret_cast<IDirect3DVertexBuffer9 *const *>(data + DataLayout::staticVertexBuffer);
            drawVertexCount = *reinterpret_cast<const int *>(b + EngineObjectLayout::StaticVertexBuffer::numberOfVertices);
            stride = static_cast<int>(**reinterpret_cast<const signed char *const *>(data + DataLayout::staticVertexDescriptor));
            declaration = *reinterpret_cast<void *const *>(data + DataLayout::staticVertexDeclaration);
            drawVertexBase = 0;
        }
        else if (kind == 1)
        {
            const char *data = *reinterpret_cast<const char *const *>(b + EngineObjectLayout::DynamicVertexBuffer::graphicsData);
            vb = dynamicVertexD3dBuffer();
            stride = static_cast<int>(**reinterpret_cast<const signed char *const *>(data + DataLayout::dynamicVertexDescriptor));
            drawVertexCount = *reinterpret_cast<const int *>(data + DataLayout::dynamicVertexCount);
            declaration = *reinterpret_cast<void *const *>(data + DataLayout::dynamicVertexDeclaration);
            drawVertexBase = *reinterpret_cast<const int *>(data + DataLayout::dynamicVertexFirst);
        }
        // the original never assigns currentVertexDeclaration, so it sets every declaration but a null one again; with [ClientImprovements] fastRendering the one the device holds is left out
        if (currentVertexDeclaration != declaration && StateCache::vertexDeclarationChanges(declaration))
        {
            const Timing::Scope timing(RenderTimingApi::P_deviceSetVertexDeclaration);   // measurement only
            const HRESULT hr = device->SetVertexDeclaration(static_cast<IDirect3DVertexDeclaration9 *>(declaration));
            if (FAILED(hr)) fatalHr("SetVertexDeclaration failed%d", hr);
        }
        if (streamCache[0].vertexBuffer != vb || streamCache[0].offset != 0 || streamCache[0].stride != stride)
        {
            streamCache[0].vertexBuffer = vb;
            streamCache[0].offset = 0;
            streamCache[0].stride = stride;
            StateCache::count(RenderStatisticsApi::C_streamSource);
            const Timing::Scope timing(RenderTimingApi::P_deviceSetStreamSource);   // measurement only
            const HRESULT hr = device->SetStreamSource(0, vb, 0, static_cast<UINT>(stride));
            if (FAILED(hr)) fatalHr("Failed to set stream source %d", hr);
        }
        for (int stream = 1; stream < streamsUsed; ++stream)
        {
            StreamSource &s = streamCache[stream];
            if (s.vertexBuffer || s.offset || s.stride)
            {
                s.vertexBuffer = nullptr;
                s.offset = 0;
                s.stride = 0;
                StateCache::count(RenderStatisticsApi::C_streamSource);
                const HRESULT hr = device->SetStreamSource(static_cast<UINT>(stream), nullptr, 0, 0);
                if (FAILED(hr)) fatalHr("Failed to set stream source %d", hr);
            }
        }
        streamsUsed = 1;
    }

    // VertexBufferVector: +0 pointer to the vector<HardwareVertexBuffer *> (begin, end); +4 Direct3d9_VertexBufferVectorData (declaration at +4)
    void setVertexBufferVectorImpl(const void *vertexBufferVector)
    {
        if (skinningActive)
            endSkinning();                                                              // a new vertex buffer ends a skinned draw
        drawVertexBase = 0;
        const char *v = static_cast<const char *>(vertexBufferVector);
        const uintptr_t *header = *reinterpret_cast<const uintptr_t *const *>(v);          // -> vector object {begin, end}
        const uintptr_t *begin = reinterpret_cast<const uintptr_t *>(header[0]);
        const uintptr_t *end = reinterpret_cast<const uintptr_t *>(header[1]);
        int stream = 0;
        for (const uintptr_t *it = begin; it != end; ++it, ++stream)
        {
            const char *b = reinterpret_cast<const char *>(*it);
            IDirect3DVertexBuffer9 *vb = nullptr;
            int stride = 0;
            int offset = 0;
            const int kind = *reinterpret_cast<const int *>(b + EngineObjectLayout::HardwareVertexBuffer::type);
            if (kind == 0)
            {
                const char *data = *reinterpret_cast<const char *const *>(b + EngineObjectLayout::StaticVertexBuffer::graphicsData);
                vb = *reinterpret_cast<IDirect3DVertexBuffer9 *const *>(data + DataLayout::staticVertexBuffer);
                drawVertexCount = *reinterpret_cast<const int *>(b + EngineObjectLayout::StaticVertexBuffer::numberOfVertices);
                stride = static_cast<int>(**reinterpret_cast<const signed char *const *>(data + DataLayout::staticVertexDescriptor));
            }
            else if (kind == 1)
            {
                const char *data = *reinterpret_cast<const char *const *>(b + EngineObjectLayout::DynamicVertexBuffer::graphicsData);
                vb = dynamicVertexD3dBuffer();
                stride = static_cast<int>(**reinterpret_cast<const signed char *const *>(data + DataLayout::dynamicVertexDescriptor));
                drawVertexCount = *reinterpret_cast<const int *>(data + DataLayout::dynamicVertexCount);
                if (!streamOffsetsSupported) drawVertexBase = *reinterpret_cast<const int *>(data + DataLayout::dynamicVertexFirst);
                else offset = *reinterpret_cast<const int *>(data + DataLayout::dynamicVertexFirst) * stride;
            }
            StreamSource &s = streamCache[stream];
            if (s.vertexBuffer != vb || s.offset != offset || s.stride != stride)
            {
                s.vertexBuffer = vb;
                s.offset = offset;
                s.stride = stride;
                StateCache::count(RenderStatisticsApi::C_streamSource);
                const Timing::Scope timing(RenderTimingApi::P_deviceSetStreamSource);   // measurement only
                const HRESULT hr = device->SetStreamSource(static_cast<UINT>(stream), vb, static_cast<UINT>(offset), static_cast<UINT>(stride));
                if (FAILED(hr)) fatalHr("Failed to set stream source %d", hr);
            }
        }
        const char *data = *reinterpret_cast<const char *const *>(v + EngineObjectLayout::VertexBufferVector::graphicsData);
        IDirect3DVertexDeclaration9 *const vectorDeclaration = *reinterpret_cast<IDirect3DVertexDeclaration9 *const *>(data + DataLayout::vertexBufferVectorDeclaration);
        if (StateCache::vertexDeclarationChanges(vectorDeclaration))       // always true with the key off
        {
            const Timing::Scope timing(RenderTimingApi::P_deviceSetVertexDeclaration);   // measurement only
            const HRESULT hr = device->SetVertexDeclaration(vectorDeclaration);
            if (FAILED(hr)) fatalHr("SetVertexDeclaration failed %d", hr);
        }
        for (int clear = stream; clear < streamsUsed; ++clear)
        {
            StreamSource &s = streamCache[clear];
            if (s.vertexBuffer || s.offset || s.stride)
            {
                s.vertexBuffer = nullptr;
                s.offset = 0;
                s.stride = 0;
                StateCache::count(RenderStatisticsApi::C_streamSource);
                const HRESULT hr2 = device->SetStreamSource(static_cast<UINT>(clear), nullptr, 0, 0);
                if (FAILED(hr2)) fatalHr("Failed to set stream source %d", hr2);
            }
        }
        streamsUsed = stream;
    }
}

// ------------------------------------------------------------------------------------------------------------ draw calls
namespace Direct3d9
{
    // non-indexed: whole current vertex buffer
    void drawPointList()     { drawPrimitive(D3DPT_POINTLIST, drawVertexBase, drawVertexCount); }
    void drawLineList()      { drawPrimitive(D3DPT_LINELIST, drawVertexBase, drawVertexCount / 2); }
    void drawLineStrip()     { drawPrimitive(D3DPT_LINESTRIP, drawVertexBase, drawVertexCount - 1); }
    void drawTriangleList()  { drawPrimitive(D3DPT_TRIANGLELIST, drawVertexBase, drawVertexCount / 3); }
    void drawTriangleStrip() { drawPrimitive(D3DPT_TRIANGLESTRIP, drawVertexBase, drawVertexCount - 2); }
    void drawTriangleFan()   { drawPrimitive(D3DPT_TRIANGLEFAN, drawVertexBase, drawVertexCount - 2); }

    // quads: two triangles each through the shared quad index buffer
    void drawQuadList()
    {
        const int n = drawVertexCount;
        const int quads = (n + ((n >> 31) & 3)) >> 2;
        const int triangles = quads * 2;
        if (quadIndexCapacity < quads) createQuadIndexBuffer(quads);
        setIndexBufferImpl(quadIndexBuffer);
        drawIndexedPrimitive(D3DPT_TRIANGLELIST, drawVertexBase, 0, static_cast<unsigned>(drawVertexCount), static_cast<unsigned>(drawIndexStart), static_cast<unsigned>(triangles));
    }

    // indexed: whole current index buffer
    void drawIndexedPointList()     { drawIndexedPrimitive(D3DPT_POINTLIST, drawVertexBase, 0, static_cast<unsigned>(drawVertexCount), static_cast<unsigned>(drawIndexStart), static_cast<unsigned>(drawIndexCount)); }
    void drawIndexedLineList()      { drawIndexedPrimitive(D3DPT_LINELIST, drawVertexBase, 0, static_cast<unsigned>(drawVertexCount), static_cast<unsigned>(drawIndexStart), static_cast<unsigned>(drawIndexCount / 2)); }
    void drawIndexedLineStrip()     { drawIndexedPrimitive(D3DPT_LINESTRIP, drawVertexBase, 0, static_cast<unsigned>(drawVertexCount), static_cast<unsigned>(drawIndexStart), static_cast<unsigned>(drawIndexCount - 1)); }
    void drawIndexedTriangleList()  { drawIndexedPrimitive(D3DPT_TRIANGLELIST, drawVertexBase, 0, static_cast<unsigned>(drawVertexCount), static_cast<unsigned>(drawIndexStart), static_cast<unsigned>(drawIndexCount / 3)); }
    void drawIndexedTriangleStrip() { drawIndexedPrimitive(D3DPT_TRIANGLESTRIP, drawVertexBase, 0, static_cast<unsigned>(drawVertexCount), static_cast<unsigned>(drawIndexStart), static_cast<unsigned>(drawIndexCount - 2)); }
    void drawIndexedTriangleFan()   { drawIndexedPrimitive(D3DPT_TRIANGLEFAN, drawVertexBase, 0, static_cast<unsigned>(drawVertexCount), static_cast<unsigned>(drawIndexStart), static_cast<unsigned>(drawIndexCount - 2)); }

    // partial, non-indexed
    void drawPartial(D3DPRIMITIVETYPE type, int startVertex, int primitiveCount) { drawPrimitive(type, drawVertexBase + startVertex, primitiveCount); }
    // partial, indexed
    void drawPartialIndexed(D3DPRIMITIVETYPE type, int baseIndex, int minimumVertexIndex, int numberOfVertices, int startIndex, int primitiveCount)
    {
        drawIndexedPrimitive(type, drawVertexBase + baseIndex, static_cast<unsigned>(minimumVertexIndex), static_cast<unsigned>(numberOfVertices),
                             static_cast<unsigned>(drawIndexStart + startIndex), static_cast<unsigned>(primitiveCount));
    }
}
