// StarAppearance + StarAppearance::LocalShaderPrimitive
// StarAppearance.h -- the night sky's star points: 64 spatial bins of CPU-side vertices; every frame the bins that intersect the camera frustum are copied into one
// shared dynamic vertex buffer and drawn as point sprites.
//
//
// Function map (original -> here):
//   StarAppearance::install (the LocalShaderPrimitive pool, DebugFlags ClientTerrain/noRenderStars + reportStars
//            ExitChain, the shared DynamicVertexBuffer of format 9 = position | color0 = 16 byte vertices)
//   LocalShaderPrimitive(owner, numberOfVertices, maskLow, maskHigh) deleting dtor / dtor
//   getPosition_w (Vector::zero) getDepthSquaredSortKey (0.0) getVertexBufferSortKey (0) prepareToView (owner shader)
//   prepareToDraw (camera positioned transform, the selected bins copied into the dynamic vertex buffer)
//   draw (point size 2.0, point sprites on, fog off, drawPointList, state restored)
//   constructor(colorRampFile, numberOfStars, space) deleting dtor / dtor
//   getDpvsObject (slot 44) setAlpha (slot 9: texture factor 'MAIN' = (alpha * 255) << 24 | white) render (slot 23)
// Layout: Appearance (0x54), +0x54 DPVS::Object *, +0x58 Bin *m_bins[64], +0x158 Shader * (shader/stars.sht), +0x15c std::vector<LocalShaderPrimitive *> *,
//   +0x160 bool m_space, +0x164 uint32 last texture factor; sizeof 0x168.   Bin (0x14 bytes): Sphere (centre xyz, radius), +0x10 SystemVertexBuffer *.
// LocalShaderPrimitive (0x18 bytes, MemoryBlockManager pool in the original): +4 owner, +8 vertex count, +0x10 / +0x14 the 64 bit bin mask.
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_STARAPPEARANCE_H
#define SWG_CLIENT_ENVIRONMENT_SKY_STARAPPEARANCE_H

#include "Appearance.h"

#include <cstdint>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class DynamicVertexBuffer;
class Shader;
class ShaderPrimitive;
class SystemVertexBuffer;
namespace DPVS { class Object; }

class StarAppearance : public Appearance
{
public:
    static const int cms_numberOfBins = 64;

    static void install();
    static void remove();
    static void setNoRenderStars(bool value);                                                    // DebugFlag ClientTerrain/noRenderStars
    static bool getNoRenderStars();
    static DynamicVertexBuffer *getDynamicVertexBuffer();

    StarAppearance(const char *colorRampFileName, int numberOfStars, bool space);
    virtual ~StarAppearance();

    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;

    // reconstruction access (the original keeps all of it private)
    bool isSpace() const { return m_space; }
    int getNumberOfBinVertices(int bin) const;                                                   // SystemVertexBuffer vertex count of a bin (0: empty)
    bool getBinSphere(int bin, float &x, float &y, float &z, float &radius) const;
    const SystemVertexBuffer *getBinVertexBuffer(int bin) const;
    uint32_t getTextureFactor() const { return m_textureFactor; }
    int getNumberOfPrimitives() const;                                                           // the primitives of the last render()
    const ShaderPrimitive *getPrimitive(int index) const;

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    class LocalShaderPrimitive;
    struct Bin
    {
        float x, y, z, radius;            // the bin's bounding sphere
        SystemVertexBuffer *vertexBuffer; // +0x10
    };
    typedef std::vector<LocalShaderPrimitive *> PrimitiveVector;

    StarAppearance();
    StarAppearance(const StarAppearance &);
    StarAppearance &operator=(const StarAppearance &);

    DPVS::Object    *m_dpvsObject;                  // +0x54
    Bin             *m_bins[cms_numberOfBins];      // +0x58
    Shader          *m_shader;                      // +0x158
    PrimitiveVector *m_primitives;                  // +0x15c
    bool             m_space;                       // +0x160
    mutable uint32_t m_textureFactor;               // +0x164
};

SWG_ORIGINAL_LAYOUT(sizeof(StarAppearance) == 0x168, "StarAppearance is 0x168 bytes (operator new in the constructor's caller)");

#endif
