// SpaceCombatExternals.h -- the seams of the space network / combat library to code that lives in libraries this one does not link (the sphere sweep of
// the collision world, the user interface).
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACECOMBATEXTERNALS_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACECOMBATEXTERNALS_H

#include "NetworkId.h"
#include "Transform.h"
#include "Unicode.h"
#include "Vector.h"

#include <string>

class Object;

namespace SpaceCombatExternals
{
    struct Hooks
    {
        // SpaceAvoidanceManager::getAvoidancePosition of sharedCollision; SpaceRuntimeStubBindings in src/client/game/core binds it: the swept
        // sphere test of the collision world.  The sphere of radius `radius` at the
        // position of `start_o2w` moves along `velocity`; `end_w` is where the caller wants it to arrive.  Returns true and the point where the sweep was
        // blocked in `hit_w`; `ignore` is not tested.  Missile::avoidObstacles is the caller here (the autopilot's wrapper, is the
        // other one).  Default: false (nothing blocks), logs UNIMPLEMENTED once.
        bool (*sweepSphere)(const Transform &start_o2w, float radius, const Vector &velocity, const Vector &end_w, Vector &hit_w, const Object *ignore, bool includeDynamic);

        // CuiActionManager::performAction(id, parameters) (cuiGame: the action registry of the user interface).  The DogfightTauntPlayerMessage branch
        // of the scene receiver calls it with "dogfightTauntPlayer".  Default: false, logs UNIMPLEMENTED once.
        bool (*performAction)(const std::string &actionId, const Unicode::String &parameters);

        // CuiDamageManager::handleShipDamage(ShipDamageMessage) (cuiGame): the damage direction indicator of the player's ship that ShipProjectile
        // feeds (attacker id, the projectile's world position, damage 0, the "projectile" flag 1 of ShipDamageMessage).  Default: logs
        // UNIMPLEMENTED once.
        void (*shipDamage)(const NetworkId &attacker, const Vector &position_w, float damage, bool projectile);
    };

    Hooks &hooks();
    void resetHooks();
    void unimplemented(const char *what);
}

#endif
