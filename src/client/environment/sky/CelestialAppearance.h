// CelestialAppearance + CelestialAppearance::LocalShaderPrimitive
// CelestialAppearance.h -- the billboard quad of a sun / moon / planet glow: a camera facing rectangle three metres in front of the camera, drawn as a triangle fan
// with a dynamic vertex buffer (position | color0 | one 2d texture set, format 0x1109).
//
//
// Function map (original -> here):
//   vertex buffer format (0x1109) LocalShaderPrimitive(owner, width, height, roll, shaderName, color) deleting dtor / dtor
//   alter getPosition_w depth key (0.0) vertex buffer sort key (0) prepareToView prepareToDraw
//   draw (drawTriangleFan) setColor setAlpha
//   CelestialAppearance(width, height, roll, shaderName, color) deleting dtor / dtor alter (slot 8) setAlpha (slot 9)
//   render (slot 23) getDpvsObject (slot 44) setColor
// Layout: Appearance (0x54), +0x54 LocalShaderPrimitive *, +0x58 DPVS::Object *; sizeof 0x5c.
// LocalShaderPrimitive (0x48 bytes): +4 owner, +8 const Shader *, +0xc DynamicVertexBuffer (0x20), +0x2c width, +0x30 height, +0x34 roll (unused), +0x38 VectorArgb color.
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_CELESTIALAPPEARANCE_H
#define SWG_CLIENT_ENVIRONMENT_SKY_CELESTIALAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShaderPrimitive;
namespace DPVS { class Object; }

class CelestialAppearance : public Appearance
{
public:
    CelestialAppearance(float width, float height, float roll, const char *shaderTemplateName, const VectorArgb &color);
    virtual ~CelestialAppearance();

    virtual float alter(float elapsedTime);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;
    void setColor(const VectorArgb &color);

    const ShaderPrimitive *getShaderPrimitive() const;
    const VectorArgb &getColor() const;

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    class LocalShaderPrimitive;
    CelestialAppearance();
    CelestialAppearance(const CelestialAppearance &);
    CelestialAppearance &operator=(const CelestialAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(CelestialAppearance) == 0x5c, "CelestialAppearance is 0x5c bytes (Appearance 0x54 + 2 members)");

#endif
