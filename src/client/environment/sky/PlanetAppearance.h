// PlanetAppearance + PlanetAppearance::LocalShaderPrimitive / LocalShaderPrimitiveHalo
// PlanetAppearance.h -- a planet seen from space: a textured sphere (latitude bands as triangle strips, surface and optional cloud layer rotating at their own
// rates) and a halo billboard that always faces the camera.
//
//
// Function map (original -> here):
//   LocalShaderPrimitive(appearance, transform, shader, vertexBuffer) deleting dtor / dtor getPosition_w (zero)
//   getDepthSquaredSortKey (squared distance of the appearance position to the camera) vertex buffer sort key prepareToView
//   prepareToDraw (appearance transform * band transform, buffer) draw (drawTriangleStrip)
//   LocalShaderPrimitiveHalo(appearance, shader, vertexBuffer) deleting dtor / dtor getPosition_w depth key
//   vertex buffer sort key prepareToView prepareToDraw (billboard towards the camera) draw (drawTriangleFan)
//   setHaloScale setHaloRoll
//   PlanetAppearance(template) deleting dtor / dtor getSphere (slot 2) createVertexBuffers
//   getDpvsObject (slot 44) render (slot 23) alter (slot 8) setHaloScale setHaloRoll
// Layout (0xf0): Appearance (0x54), +0x54 const PlanetAppearanceTemplate *, +0x58 surface Shader *, +0x5c Transform surface, +0x8c surface vertex buffer list,
//   +0x90 surface primitive list, +0x94 cloud Shader *, +0x98 Transform cloud, +0xc8 cloud vertex buffer list, +0xcc cloud primitive list, +0xd0 halo Shader *,
//   +0xd4 halo vertex buffer, +0xd8 halo primitive, +0xdc Sphere, +0xec DPVS::Object *.
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_PLANETAPPEARANCE_H
#define SWG_CLIENT_ENVIRONMENT_SKY_PLANETAPPEARANCE_H

#include "Appearance.h"
#include "Sphere.h"
#include "Transform.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PlanetAppearanceTemplate;
class ShaderPrimitive;
class Shader;
class StaticVertexBuffer;
namespace DPVS { class Object; }

class PlanetAppearance : public Appearance
{
public:
    explicit PlanetAppearance(const PlanetAppearanceTemplate *planetAppearanceTemplate);
    virtual ~PlanetAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float elapsedTime);
    virtual void render() const;

    void setHaloScale(float haloScale);
    void setHaloRoll(float haloRoll);

    // reconstruction access
    int getNumberOfSurfacePrimitives() const;
    const ShaderPrimitive *getSurfacePrimitive(int index) const;
    int getNumberOfCloudPrimitives() const;
    const ShaderPrimitive *getCloudPrimitive(int index) const;
    const ShaderPrimitive *getHaloPrimitive() const;
    const StaticVertexBuffer *getSurfaceVertexBuffer(int index) const;
    const StaticVertexBuffer *getCloudVertexBuffer(int index) const;
    const StaticVertexBuffer *getHaloVertexBuffer() const;
    const Transform &getSurfaceTransform() const { return m_surfaceTransform; }
    const Transform &getCloudTransform() const { return m_cloudTransform; }

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    class LocalShaderPrimitive;
    class LocalShaderPrimitiveHalo;
    typedef std::vector<StaticVertexBuffer *> VertexBufferList;
    typedef std::vector<LocalShaderPrimitive *> LocalShaderPrimitiveList;

    PlanetAppearance();
    PlanetAppearance(const PlanetAppearance &);
    PlanetAppearance &operator=(const PlanetAppearance &);

    void createVertexBuffers(float radius, float uScaleMAIN, float vScaleMAIN, float uScaleDETA, float vScaleDETA, VertexBufferList *vertexBufferList) const;

    const PlanetAppearanceTemplate *m_planetAppearanceTemplate;   // +0x54
    const Shader                   *m_surfaceShader;              // +0x58
    Transform                       m_surfaceTransform;           // +0x5c
    VertexBufferList               *m_surfaceVertexBufferList;    // +0x8c
    LocalShaderPrimitiveList       *m_surfaceLocalShaderPrimitiveList;   // +0x90
    const Shader                   *m_cloudShader;                // +0x94
    Transform                       m_cloudTransform;             // +0x98
    VertexBufferList               *m_cloudVertexBufferList;      // +0xc8
    LocalShaderPrimitiveList       *m_cloudLocalShaderPrimitiveList;   // +0xcc
    const Shader                   *m_haloShader;                 // +0xd0
    StaticVertexBuffer             *m_haloVertexBuffer;           // +0xd4
    LocalShaderPrimitiveHalo       *m_localShaderPrimitiveHalo;   // +0xd8
    Sphere                          m_sphere;                     // +0xdc
    DPVS::Object                   *m_dpvsObject;                 // +0xec
};

SWG_ORIGINAL_LAYOUT(sizeof(PlanetAppearance) == 0xf0, "PlanetAppearance is 0xf0 bytes (PlanetAppearanceTemplate::createAppearance allocates 0xf0)");

#endif
