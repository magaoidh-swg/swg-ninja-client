// GradientSkyAppearance + GradientSkyAppearance::LocalShaderPrimitive
// GradientSkyAppearance.h -- the sky dome: the position-only geometry of "appearance/gradient_sky.msh" drawn around the camera with "shader/gradient_sky.sht",
// whose 'MAIN' texture is the planet's gradient texture and whose vertex shader gets the normalized time of day as user constant 0.
//
//
// Function map (original -> here):
//   LocalShaderPrimitive(textureName) deleting dtor / dtor alter (slot 2: shader->alter) setAlpha
//   setTime getPosition_w (zero) depth key (0.0) vertex buffer sort key prepareToView prepareToDraw
//   draw (shader capability above 0x100: user constant 0 = time; drawIndexedTriangleList)
//   GradientSkyAppearance(textureName) deleting dtor / dtor alter (slot 8) setAlpha (slot 9)
//   render (slot 23) getDpvsObject (slot 44) setTime
// Layout: Appearance (0x54), +0x54 LocalShaderPrimitive *, +0x58 DPVS::Object *; sizeof 0x5c.
// LocalShaderPrimitive (0x14 bytes): +4 Shader *, +8 StaticVertexBuffer *, +0xc StaticIndexBuffer *, +0x10 float time.
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_GRADIENTSKYAPPEARANCE_H
#define SWG_CLIENT_ENVIRONMENT_SKY_GRADIENTSKYAPPEARANCE_H

#include "Appearance.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShaderPrimitive;
namespace DPVS { class Object; }

class GradientSkyAppearance : public Appearance
{
public:
    explicit GradientSkyAppearance(const char *textureName);
    virtual ~GradientSkyAppearance();

    virtual float alter(float elapsedTime);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;
    void setTime(float time);

    // reconstruction access
    const ShaderPrimitive *getShaderPrimitive() const;
    bool hasShaderPrimitive() const { return m_localShaderPrimitive != nullptr; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    class LocalShaderPrimitive;
    GradientSkyAppearance();
    GradientSkyAppearance(const GradientSkyAppearance &);
    GradientSkyAppearance &operator=(const GradientSkyAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(GradientSkyAppearance) == 0x5c, "GradientSkyAppearance is 0x5c bytes (Appearance 0x54 + 2 members)");

#endif
