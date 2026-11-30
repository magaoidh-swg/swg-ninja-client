// ClientTerrainCollaborators.h -- the owner of the objects that the shipped ClientProceduralTerrainAppearance constructor builds with `this`: TerrainShaderManager
// (+0x1d4), the three radial flora managers (+0x1bc / +0x1c0 / +0x1c4 in the list +0x1b8), the global and local water managers (list +0x1c8, local +0x1cc) with the water
// objects of the generator's boundaries, and the GroundEnvironment (+0x1d0: time of day, sky, sun / moons, stars, clouds, four lights, fog).
//
// Construction order of the original (appearanceCreated here): shader manager (createShaderManager, called by the appearance before the quad tree), the far dynamic flora
// manager (only when [ClientTerrain] enableFlora, the radial group has families and the tier's minimum distance is below its maximum), the static non collidable manager,
// the near dynamic manager, the quad tree, the water managers (the DX9 option tag 'DX9 ' = 0x44583920 gates both), the water boundary scan, the environment
// and the DOT3 cloud shader key.
#ifndef SWG_CLIENT_TERRAIN_WIRING_CLIENTTERRAINCOLLABORATORS_H
#define SWG_CLIENT_TERRAIN_WIRING_CLIENTTERRAINCOLLABORATORS_H

#include "ClientProceduralTerrainAppearance.h"

#include <vector>

class ClientRadialFloraManager;
class GroundEnvironment;
class WaterManager;

class ClientTerrainCollaborators : public ClientProceduralTerrainAppearance::Collaborators
{
public:
    // the process wide instance (the default collaborators of every appearance after TerrainWiring::install)
    static ClientTerrainCollaborators &getInstance();

    virtual void appearanceCreated(ClientProceduralTerrainAppearance &appearance);                 // the manager part
    virtual void appearanceDestroying(ClientProceduralTerrainAppearance &appearance);              // the manager part

    virtual ClientTerrainBlend::Resolver *createShaderManager(const ProceduralTerrainAppearanceTemplate &appearanceTemplate);
    virtual void destroyShaderManager(ClientTerrainBlend::Resolver *shaderManager);
    virtual const Shader *getEnvironmentDot3ShaderKey() const;

    virtual void alterFlora(float time);
    virtual void preRenderFlora(const Camera *camera);
    virtual void renderFlora();
    virtual void invalidateFloraRectangle(const float rectangle[4], unsigned managerMask);
    virtual bool collideStaticFlora(const Vector &start_o, const Vector &end_o, void *collisionInfo);
    virtual bool approximateCollideStaticFlora(const Vector &start_o, const Vector &end_o, void *collisionInfo);
    virtual void addClearNonCollidableFloraObject(const Object *object, const ClientProceduralTerrainAppearance::ClearFloraEntryList &entries);
    virtual void removeClearNonCollidableFloraObject(const Object *object);

    virtual void alterWater(float time);                                                           // over the list +0x1c8
    virtual void renderWater();                                                                    // over the list +0x1c8

    virtual bool hasEnvironment() const;
    virtual void alterEnvironment(float time);
    virtual void renderEnvironment();
    virtual bool getPauseEnvironment() const;
    virtual void setPauseEnvironment(bool pause);
    virtual swg::terrain::PackedRgb getClearColor() const;
    virtual swg::terrain::PackedRgb getFogColor() const;
    virtual float getFogDensity() const;
    virtual float getTime() const;
    virtual void getTime(int &hour, int &minute) const;
    virtual void setTime(float time, bool force);
    virtual bool isDay() const;

    // ---- access for the scene, the tests and the replay report ----
    GroundEnvironment *getEnvironment() const;
    ClientRadialFloraManager *getStaticNonCollidableFloraManager() const;                          // +0x1c4
    ClientRadialFloraManager *getDynamicFarFloraManager() const;                                   // +0x1c0
    ClientRadialFloraManager *getDynamicNearFloraManager() const;                                  // +0x1bc
    int getNumberOfFloraManagers() const;                                                          // the list +0x1b8
    int getNumberOfWaterManagers() const;                                                          // the list +0x1c8
    int getNumberOfWaterObjects() const;                                                           // primitives added by the water boundary scan

private:
    ClientTerrainCollaborators();
    ~ClientTerrainCollaborators();
    struct State;
    State *m_state;
};

#endif
