// NebulaVisualQuadShaderGroup.h -- the quads of one nebula (or of several nebulas) that are drawn with the same shader, with their bounding sphere.
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_NEBULAVISUALQUADSHADERGROUP_H
#define SWG_CLIENT_GAME_SPACEVISUALS_NEBULAVISUALQUADSHADERGROUP_H

#include "Sphere.h"
#include "Vector.h"

#include <vector>

class NebulaVisualQuad;
class Shader;

class NebulaVisualQuadShaderGroup
{
public:
    typedef std::vector<const NebulaVisualQuad *> NebulaVisualQuadVector;

    NebulaVisualQuadShaderGroup(const Shader &shader, int reserveNumQuads, bool ownsQuads);
    ~NebulaVisualQuadShaderGroup();

    const Shader &getShader() const { return *m_shader; }
    const Sphere &getSphere() const                                                           // the dirty test is inline in the callers
    {
        if (m_sphereDirty)
            computeSphere();
        return m_sphere;
    }

    void addDataFromShaderGroup(const NebulaVisualQuadShaderGroup &rhs);
    const NebulaVisualQuadVector &getNebulaVisualQuads() const { return m_nebulaVisualQuadVector; }
    void addQuad(const NebulaVisualQuad *quad);
    void sortQuads(const Vector &cameraPosition_w);
    bool hasQuadWithinRangeSquared(const Vector &point, float rangeSquared) const;

    // public here so the unit test and the differential test can call it without going through getSphere
    void computeSphere() const;

private:
    NebulaVisualQuadShaderGroup(const NebulaVisualQuadShaderGroup &);
    NebulaVisualQuadShaderGroup &operator=(const NebulaVisualQuadShaderGroup &);

    const Shader *m_shader;                               // +0
    NebulaVisualQuadVector m_nebulaVisualQuadVector;      // +4
    bool m_ownsQuads;                                     // +0x10
    mutable Sphere m_sphere;                              // +0x14
    mutable bool m_sphereDirty;                           // +0x24
};

#endif
