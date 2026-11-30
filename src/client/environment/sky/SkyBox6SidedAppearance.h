// SkyBox6SidedAppearance + SkyBox6SidedAppearance::LocalShaderPrimitive
// SkyBox6SidedAppearance.h -- a sky box made of six camera centred quads, one texture each ("texture/<name>_<face>.dds", faces front / right / back / left / top /
// bottom), drawn with "shader/skybox_6sided.sht" as triangle fans.
//
//
// Function map (original -> here):
//   vertex buffer format (0x1101: position | one 2d texture set) LocalShaderPrimitive(owner, texture, corners) deleting dtor / dtor
//   getPosition_w (zero) depth key (0.0) vertex buffer sort key prepareToView prepareToDraw (owner transform at the
//   camera position) draw (drawTriangleFan) fill the four vertices {corner, uv (0,0) (1,0) (1,1) (0,1)}
//   SkyBox6SidedAppearance(name) deleting dtor / dtor render (slot 23: every face) getDpvsObject (slot 44)
// Layout: Appearance (0x54), +0x54 std::vector<LocalShaderPrimitive *> *, +0x58 DPVS::Object *; sizeof 0x5c.
// LocalShaderPrimitive (0x34 bytes): +4 owner, +8 Shader *, +0xc const Texture *, +0x10 StaticVertexBuffer (0x24).
// the polygon area / ear tests that follow in the binary, belong to another class and are not part of this package.
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_SKYBOX6SIDEDAPPEARANCE_H
#define SWG_CLIENT_ENVIRONMENT_SKY_SKYBOX6SIDEDAPPEARANCE_H

#include "Appearance.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShaderPrimitive;
namespace DPVS { class Object; }

class SkyBox6SidedAppearance : public Appearance
{
public:
    static const int cms_numberOfFaces = 6;

    explicit SkyBox6SidedAppearance(const char *skyBoxName);
    virtual ~SkyBox6SidedAppearance();

    virtual void render() const;

    int getNumberOfPrimitives() const;
    const ShaderPrimitive *getPrimitive(int index) const;

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    class LocalShaderPrimitive;
    typedef std::vector<LocalShaderPrimitive *> LocalShaderPrimitiveList;

    SkyBox6SidedAppearance();
    SkyBox6SidedAppearance(const SkyBox6SidedAppearance &);
    SkyBox6SidedAppearance &operator=(const SkyBox6SidedAppearance &);

    LocalShaderPrimitiveList *m_localShaderPrimitiveList;   // +0x54
    DPVS::Object             *m_dpvsObject;                 // +0x58
};

SWG_ORIGINAL_LAYOUT(sizeof(SkyBox6SidedAppearance) == 0x5c, "SkyBox6SidedAppearance is 0x5c bytes (Appearance 0x54 + 2 members)");

#endif
