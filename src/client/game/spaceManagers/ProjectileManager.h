// ProjectileManager.h -- the projectile type table (datatables/projectile/projectile.iff) and the creation of ship projectiles on the client: the ones the
// local player fires (createClientProjectile, which also tells the server) and the ones the server reports (createServerProjectile).
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_PROJECTILEMANAGER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_PROJECTILEMANAGER_H

#include "Transform.h"

#include <string>

class Object;

class ProjectileManager
{
public:
    static void install();

    // Creates the projectiles at the muzzles of a ship the local player fires and sends a CreateProjectileMessage to the server.
    static void createClientProjectile(Object *object, int weaponIndex, int projectileIndex, float speed, float expireTime);

    // Receives a request from the server to create a projectile on the client.
    static void createServerProjectile(Object *object, int weaponIndex, int projectileIndex, const Transform &transform_p, float speed, float expireTime);

    // test support
    static int getProjectileDataCount();
    static bool hasProjectileData(int projectileIndex);
    static bool getProjectileDataNames(int projectileIndex, std::string names[12], bool &preloaded);
    static bool isDefaultProjectileDataSet();
    static void remove();    // the exit chain callback

private:
    ProjectileManager();
};

#endif
