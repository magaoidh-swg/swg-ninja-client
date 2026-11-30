// NebulaShellShaderPrimitive.h -- the ShaderPrimitive that draws a run of nebula quads (one shell, one shader) as a single indexed triangle list.
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_NEBULASHELLSHADERPRIMITIVE_H
#define SWG_CLIENT_GAME_SPACEVISUALS_NEBULASHELLSHADERPRIMITIVE_H

#include "NebulaVisualQuadShaderGroup.h"
#include "ShaderPrimitive.h"
#include "Sphere.h"
#include "VertexBufferFormat.h"

#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class NebulaVisualQuad;
class Shader;
class StaticShader;

class NebulaShellShaderPrimitive : public ShaderPrimitive
{
public:
    static VertexBufferFormat getVertexBufferFormat();
    static void install();
    static void remove();                                                   // removeMemoryBlockManager
    static void installMemoryBlockManager();
    static void removeMemoryBlockManager();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    // debug switches (DebugFlags ClientGame/NebulaManagerClient)
    static void setShowNebulaQuadFrames(bool value);                        // the frame debug primitives are not drawn in the retail build
    static void setNebulaQuadSolid(bool value);
    static bool getNebulaQuadSolid();
    static int getFarShaderTemplateCount();                                 // size of the near -> far shader template map (test support)

    // shaderGroup must be pre-sorted and have a valid sphere; the vector of the group is referenced, not copied
    NebulaShellShaderPrimitive(const NebulaVisualQuadShaderGroup &shaderGroup, int quadBegin, int quadEnd, float depthSquaredSortKey, bool isOutsideFarPlane);
    virtual ~NebulaShellShaderPrimitive();

    virtual const StaticShader &prepareToView() const;
    virtual const Vector getPosition_w() const;
    virtual float getDepthSquaredSortKey() const;
    virtual int getVertexBufferSortKey() const;
    virtual void prepareToDraw() const;
    virtual void draw() const;

    bool isOutsideFarPlane() const { return m_isOutsideFarPlane; }
    const Shader *getShader() const { return m_shader; }
    int getQuadBegin() const { return m_quadBegin; }
    int getQuadEnd() const { return m_quadEnd; }
    bool canDraw() const { return m_canDraw; }

private:
    NebulaShellShaderPrimitive();
    NebulaShellShaderPrimitive(const NebulaShellShaderPrimitive &);
    NebulaShellShaderPrimitive &operator=(const NebulaShellShaderPrimitive &);

    const Shader *m_shader;                                                  // +4
    Sphere m_sphere;                                                         // +8
    float m_depthSquaredSortKey;                                             // +0x18
    const NebulaVisualQuadShaderGroup::NebulaVisualQuadVector &m_nebulaVisualQuadVector;   // +0x1c
    const int m_quadBegin;                                                   // +0x20
    const int m_quadEnd;                                                     // +0x24
    bool m_isOutsideFarPlane;                                                // +0x28
    mutable bool m_canDraw;                                                  // +0x29
};

SWG_ORIGINAL_LAYOUT(sizeof(NebulaShellShaderPrimitive) == 0x2c, "NebulaShellShaderPrimitive is 0x2c bytes (MemoryBlockManager element size)");

#endif
