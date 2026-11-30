// SpaceSceneReceiver.h -- the space branches of GroundScene::receiveMessage: projectiles, nebula lightning, missiles, ship transforms and
// collisions, component and ship destruction, the dogfight taunt and hyperspace.  GroundScene owns one (GroundScene::init creates it next to its
// GroundSceneReceiver; for the one line integration).
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACESCENERECEIVER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACESCENERECEIVER_H

#include "Receiver.h"
#include "Transceiver.h"

#include <cstdint>

class Camera;
class CreateMissileMessage;
class Object;
class Transform;
class Vector;

class SpaceSceneReceiver : public MessageDispatch::Receiver
{
public:
    // the collaborators the branches read; the defaults are the real functions (tests replace them)
    struct Services
    {
        // GameNetwork::computeDeltaTimeInSeconds (the age of a server stamp)
        float (*computeDeltaTimeInSeconds)(uint32_t syncStampLong);
        // the scene's current camera (GroundScene = Game::getCamera) for SpaceDeath
        Camera *(*getCurrentCamera)();
    };
    static Services &services();
    static void resetServices();

    // makes the ten connectToMessage calls
    SpaceSceneReceiver();
    virtual ~SpaceSceneReceiver();

    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    // the process wide transceiver the CreateMissileMessage branch emits through (the space HUD's missile count listens to it)
    typedef MessageDispatch::Transceiver<const CreateMissileMessage &> CreateMissileTransceiver;
    static CreateMissileTransceiver &getCreateMissileTransceiver();

    // the projectile transform: `transform_p` moved along its own K axis by speed * elapsed (the vector rotated by the inline rotate
    // then adds it to the position)
    static void advanceProjectileTransform(Transform &transform_p, float speed, float elapsed);

    // test / diagnostics support: the number of messages each branch handled
    enum Branch
    {
        B_createProjectile, B_createNebulaLightning, B_createMissile, B_updateMissile, B_shipUpdateTransform, B_destroyShipComponent, B_destroyShip,
        B_shipUpdateTransformCollision, B_dogfightTaunt, B_hyperspace, B_count
    };
    int getHandledCount(Branch branch) const { return m_handled[branch]; }
    static const char *getMessageName(Branch branch);

private:
    SpaceSceneReceiver(const SpaceSceneReceiver &);
    SpaceSceneReceiver &operator=(const SpaceSceneReceiver &);

    int m_handled[B_count];
};

#endif
