// ClientEffectManager.h -- plays client effects by name and owns the lifetime of the particle systems / lights they spawn.
//
#ifndef SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTMANAGER_H
#define SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTMANAGER_H

#include "CrcStrings.h"
#include "Vector.h"

#include <string>

class CellProperty;
class Light;
class NetworkId;
class Object;
class Plane;
class Shader;
class Transform;

class ClientEffectManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static void sendHeartbeat(float timeElapsed);

    // only hands the name on to ClientEffectTemplateList::createClientEffect (a CrcString): any CrcString will do.  It is also the PlayEffectHook
    // SetupClientGame::install gives SetupSharedCollision, with which DoorObject::alter plays the door effects.
    static bool playClientEffect(const CrcString &clientEffectName, Object *object, const CrcLowerString &hardpoint);
    static bool playClientEffect(const CrcLowerString &clientEffectName, Object *object, const Transform &transform);
    static bool playClientEffect(const CrcLowerString &clientEffectName, const CellProperty *cell, const Vector &location, const Vector &up);

    static void removeAllClientEffectsForObject(const Object *object);
    static void transferOwnerShipOfAllClientEffects(Object *previousOwner, Object *newOwner, const Plane *partition, bool reparentObjects);

    // Handing a light / particle system object to the manager (called by the ClientEffects)
    static void addManagedLight(Light *light, Object *owner, const CrcLowerString &hardpoint, const Transform &transform, float time);
    static void addManagedParticleSystem(Object *particleSystem, Object *owner, const CrcLowerString &hardpoint, const Transform &transform, float time, bool softParticleTerminate);
    static void addManagerShader(Shader *shader, float time);

    // The work of Listener::receiveMessage after the message body is decoded (CombatEffectBindings decodes the messages)
    //   PlayClientEffectObjectMessage -> playClientEffect(effectName, getObjectById(objectId), hardpoint)
    static bool handlePlayClientEffectObject(const std::string &effectName, const std::string &hardpoint, Object *object);
    //   PlayClientEffectObjectTransformMessage -> playClientEffect(effectName, getObjectById(objectId), transform)
    static bool handlePlayClientEffectObjectTransform(const std::string &effectName, const Transform &transform, Object *object);
    //   PlayClientEffectLocMessage -> (world cell: the position as is in space, else the terrain height + delta; interior: the floor height + delta), then playClientEffect(effectName, cell, location, Vector::unitY).  `cellObject` is the object
    //   the message's cell id resolves to (NULL when the cell id is the world cell's own id: `cellIsWorld`).
    static bool handlePlayClientEffectLoc(const std::string &effectName, const Vector &location, float terrainDelta, bool cellIsWorld, Object *cellObject);

    // test support
    static int getManagedParticleSystemCount();
    static int getManagedLightCount();
    static int getManagedShaderCount();
    static Object *getManagedParticleSystemObject(int index);
    static Light *getManagedLightObject(int index);
    static float getManagedParticleSystemTime(int index);
    static float getManagedLightTime(int index);
    static bool getManagedParticleSystemSoftTerminate(int index);
};

#endif
