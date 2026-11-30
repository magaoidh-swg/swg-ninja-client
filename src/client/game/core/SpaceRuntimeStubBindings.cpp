// SpaceRuntimeStubBindings.cpp -- see SpaceRuntimeStubBindings.h.
#include "SpaceRuntimeStubBindings.h"

#include "Game.h"
#include "GroundScene.h"
#include "Object.h"
#include "ShipObjectExternals.h"
#include "ShipWeaponBarrelDynamics.h"
#include "SpaceAvoidanceManager.h"
#include "SpaceCombatExternals.h"
#include "SpaceControlExternals.h"
#include "Vector.h"

namespace
{
    // the collision world sweep as the autopilot calls it (with flag 1: the dynamic colliders count as well)
    bool autopilotSweepBlocked(Object &ship, const Vector &velocity, const Vector &end_w, Vector &blockedAt)
    {
        return SpaceAvoidanceManager::getAvoidancePositionForObject(ship, velocity, end_w, blockedAt, true);
    }
}

// GroundScene::setCurrentCamera(index) on the current scene: the original's ShipObject::conditionModified reads Game::ms_scene directly, tests it for null and calls
// GroundScene::setCurrentCamera on it without a type check.  The scene of the game is always a GroundScene; the dynamic_cast only keeps a foreign scene from being
// called as one (the original would call it anyway).  This is the one body of the three seams (ShipObjectExternals::setCurrentCamera,
// SpaceControlExternals::setCurrentCamera, CreatureMountExternals::setGroundSceneCamera).
void SpaceRuntimeStubBindings::setGroundSceneCamera(int cameraId)
{
    if (GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene()))
        scene->setCurrentCamera(cameraId);
}

void SpaceRuntimeStubBindings::fireBarrelDynamics(Object &object)
{
    if (ShipWeaponBarrelDynamics *const barrel = dynamic_cast<ShipWeaponBarrelDynamics *>(object.getDynamics()))   // the dynamics of the Object (+0x30)
        barrel->onFired();
    for (int i = 0; i < object.getNumberOfChildObjects(); ++i)   // the child count is re-evaluated every step
    {
        if (Object *const child = object.getChildObject(i))
            fireBarrelDynamics(*child);
    }
}

void SpaceRuntimeStubBindings::install()
{
    SpaceCombatExternals::hooks().sweepSphere = &SpaceAvoidanceManager::getAvoidancePosition;
    SpaceControlExternals::hooks().collisionSweepBlocked = &autopilotSweepBlocked;
    ShipObjectExternals::hooks().shipWeaponBarrelFired = &SpaceRuntimeStubBindings::fireBarrelDynamics;
    ShipObjectExternals::hooks().setCurrentCamera = &SpaceRuntimeStubBindings::setGroundSceneCamera;
}
