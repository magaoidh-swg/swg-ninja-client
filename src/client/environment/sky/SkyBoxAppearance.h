// SkyBoxAppearance + SkyBoxAppearance::LocalShaderPrimitive
// SkyBoxAppearance.h -- a unit cube drawn around the camera with a cube-mapped sky shader.
//
//
// Function map (original -> here):
//   LocalShaderPrimitive(owner, shaderTemplateName) LocalShaderPrimitive(owner, texture)  (shader "shader/skybox.sht", texture 'MAIN')
//   LocalShaderPrimitive::init  (8 vertices {position, 3d texture coordinates = position}, 36 indices)
//   deleting destructor / destructor (texture release, shader release, index buffer, vertex buffer, ShaderPrimitive)
//   getPosition_w (Vector::zero) getDepthSquaredSortKey (0.0) getVertexBufferSortKey (vertex buffer's)
//   prepareToView (shader->prepareToView) prepareToDraw (owner transform at the camera position, owner scale, buffers) draw
//   SkyBoxAppearance::install (DebugFlags ClientTerrain/noRenderSkyBox, ExitChain) the two constructors
//   deleting destructor / destructor setAlpha (slot 9; stores the 4th argument) render (slot 23) getDpvsObject (slot 44)
// Layout: Appearance (0x54), +0x54 LocalShaderPrimitive *, +0x58 DPVS::Object *, +0x5c float alpha; sizeof 0x60.
// LocalShaderPrimitive (0x4c bytes): +4 owner, +8 Shader *, +0xc const Texture *, +0x10 StaticVertexBuffer (0x24), +0x34 StaticIndexBuffer (0x18).
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_SKYBOXAPPEARANCE_H
#define SWG_CLIENT_ENVIRONMENT_SKY_SKYBOXAPPEARANCE_H

#include "Appearance.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShaderPrimitive;
class Texture;
namespace DPVS { class Object; }

class SkyBoxAppearance : public Appearance
{
public:
    static void install();
    static void remove();
    static void setNoRenderSkyBox(bool value);                                           // the DebugFlag ClientTerrain/noRenderSkyBox
    static bool getNoRenderSkyBox();

    SkyBoxAppearance(const char *shaderTemplateName, float alpha = 0.0f);
    SkyBoxAppearance(const Texture *texture, float alpha = 0.0f);
    virtual ~SkyBoxAppearance();

    const char *getName() const;
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void render() const;

    // the drawable (reconstruction access: the original keeps it private)
    const ShaderPrimitive *getShaderPrimitive() const;
    float getAlpha() const { return m_alpha; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    class LocalShaderPrimitive;
    SkyBoxAppearance();
    SkyBoxAppearance(const SkyBoxAppearance &);
    SkyBoxAppearance &operator=(const SkyBoxAppearance &);

    LocalShaderPrimitive *m_localShaderPrimitive;   // +0x54
    DPVS::Object         *m_dpvsObject;             // +0x58
    float                 m_alpha;                  // +0x5c
};

SWG_ORIGINAL_LAYOUT(sizeof(SkyBoxAppearance) == 0x60, "SkyBoxAppearance is 0x60 bytes (Appearance 0x54 + 3 members)");

#endif
