// ClientAsteroidManager.h -- the client side of the asteroid fields of a space scene: the static fields (generated from the shared AsteroidGenerationManager data,
// instantiated by distance), and the "radial" rocks that circle the player inside a field and bounce off the ship.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_CLIENTASTEROIDMANAGER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_CLIENTASTEROIDMANAGER_H

#include "AsteroidGenerationManager.h"

#include <string>

class Object;
class Vector;

class ClientAsteroidManager
{
public:
    static void install();
    static void remove();
    static void setupStaticFields(const std::string &sceneName);
    static void update(float elapsedTime);

    // helpers (public for the tests)
    static float getExtentRadius(uint32_t sharedTemplateCrc);
    static float getDistanceToField(const Vector &location, const AsteroidGenerationManager::AsteroidFieldData &fieldData);
    static bool isInField(const Vector &position_w, const AsteroidGenerationManager::AsteroidFieldData &fieldData);

    // test support
    static int getFieldCount();
    static int getInstantiatedAsteroidCount(int fieldId);
    static float getPercentInstantiated(int fieldId);
    static int getRadialAsteroidCount();
    static int getTargetRadialAsteroidCount();
    static bool isInAsteroidField();
    static void doCleanup();
};

#endif
