// SpaceEnvironment (no RTTI: a plain class of 0x18 bytes owned by ClientSpaceTerrainAppearance +0x58)
// SpaceEnvironment.h -- the lights, the fog, the environment cube map and the sky objects (sky box, stars, suns, planets) of a space zone.
//
#ifndef SWG_CLIENT_TERRAIN_SPACE_SPACEENVIRONMENT_H
#define SWG_CLIENT_TERRAIN_SPACE_SPACEENVIRONMENT_H

#include "ChunkData.h"

#include <vector>

class ClientSpaceTerrainAppearance;
class Light;
class Object;
class Vector;

class SpaceEnvironment
{
public:
    typedef std::vector<Light *> LightVector;
    typedef std::vector<Object *> ObjectVector;

    explicit SpaceEnvironment(const ClientSpaceTerrainAppearance &clientSpaceTerrainAppearance);
    ~SpaceEnvironment();

    void alter(float elapsedTime);
    void render() const;

    const swg::terrain::PackedRgb &getClearColor() const { return m_clearColor; }
    const LightVector &getLightVector() const { return *m_lightVector; }
    const LightVector &getParallelLights() const { return *m_parallelLightVector; }
    void addEnvironmentObject(Object &object);
    void disableEnvironmentForHyperspace();

    const ObjectVector &getObjectVector() const { return *m_objectVector; }
    const ObjectVector &getObjectsToDisableForHyperspace() const { return *m_objectsToDisableForHyperspace; }

    // the time the last alter kept (shared by every space environment)
    static float getLastAlterTime();

    // the yaw (atan2(x, z)) and pitch (atan2(-y, sqrt(x x + z z))) of a direction as the constructor computes them: fpatan executed by the FPU, the products,
    // the sum and the square root rounded to the precision control, each result stored as a float
    static float computeYaw(const Vector &direction);
    static float computePitch(const Vector &direction);

private:
    SpaceEnvironment();
    SpaceEnvironment(const SpaceEnvironment &);
    SpaceEnvironment &operator=(const SpaceEnvironment &);

    const ClientSpaceTerrainAppearance &m_clientSpaceTerrainAppearance;     // +0x00
    swg::terrain::PackedRgb m_clearColor;                                   // +0x04
    LightVector *const m_lightVector;                                       // +0x08
    LightVector *m_parallelLightVector;                                     // +0x0c (deleted and cleared by the destructor)
    ObjectVector *const m_objectVector;                                     // +0x10
    ObjectVector *const m_objectsToDisableForHyperspace;                    // +0x14
};

#if defined(_M_IX86)
static_assert(sizeof(SpaceEnvironment) == 0x18, "SpaceEnvironment is 0x18 bytes (operator new)");
#endif

#endif
