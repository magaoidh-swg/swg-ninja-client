// CloudLayerAppearance + CloudLayerAppearance::LocalShaderPrimitive
// CloudLayerAppearance.h -- a 10 x 10 vertex grid (cells of 50 m, 10 m above the camera, the border fades out through the vertex colour) drawn around the camera with the
// cloud shader template; the texture scroll of the shader follows the wind (WeatherManager).
//
//
// Function map (original -> here):
//   getVertexBufferFormat (position | normal | color0 | 1 texture set of 2d; with the DOT3 option a second 4d set: 0x110d / 0xd20d) getSubdivisions (10)
//   LocalShaderPrimitive(shaderName, size, velocity) deleting dtor / dtor alter (slot 2) getPosition_w depth key
//   vertex buffer sort key prepareToView prepareToDraw draw setAlpha
//   CloudLayerAppearance(shaderName, size, velocity) deleting dtor / dtor render (slot 23: not when ConfigClientTerrain disableClouds)
//   alter (slot 8) setAlpha (slot 9) getDpvsObject (slot 44) setDay
// Layout: Appearance (0x54), +0x54 LocalShaderPrimitive *, +0x58 DPVS::Object *; sizeof 0x5c.
// LocalShaderPrimitive (0x54 bytes): +4 StaticVertexBuffer (0x24), +0x28 StaticIndexBuffer (0x18), +0x40 Shader *, +0x44 float velocity, +0x48 Vector last wind.
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_CLOUDLAYERAPPEARANCE_H
#define SWG_CLIENT_ENVIRONMENT_SKY_CLOUDLAYERAPPEARANCE_H

#include "Appearance.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShaderPrimitive;
namespace DPVS { class Object; }

class CloudLayerAppearance : public Appearance
{
public:
    static void setDay(bool day);
    static bool getDay();
    static void setEnableCloudLightScaling(bool value);                                         // DebugFlag ClientTerrain/enableCloudLightScaling
    static int getSubdivisions();

    CloudLayerAppearance(const char *shaderTemplateName, float shaderSize, float velocity);
    virtual ~CloudLayerAppearance();

    virtual float alter(float elapsedTime);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;

    const ShaderPrimitive *getShaderPrimitive() const;

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    class LocalShaderPrimitive;
    CloudLayerAppearance();
    CloudLayerAppearance(const CloudLayerAppearance &);
    CloudLayerAppearance &operator=(const CloudLayerAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(CloudLayerAppearance) == 0x5c, "CloudLayerAppearance is 0x5c bytes (the size its creator passes to operator new)");

#endif
