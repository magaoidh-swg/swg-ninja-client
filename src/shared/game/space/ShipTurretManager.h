// ShipTurretManager.h -- which weapon slots of which ship chassis are turrets and the yaw / pitch arc each one can traverse.
//
#ifndef SWG_SHARED_GAME_SPACE_SHIPTURRETMANAGER_H
#define SWG_SHARED_GAME_SPACE_SHIPTURRETMANAGER_H

#include <cstdint>

class ShipTurretManager
{
public:
    static void install();
    static bool isTurret(uint32_t chassisCrc, int weaponIndex);
    static float getTurretMinYaw(uint32_t chassisCrc, int weaponIndex);
    static float getTurretMaxYaw(uint32_t chassisCrc, int weaponIndex);
    static float getTurretMinPitch(uint32_t chassisCrc, int weaponIndex);
    static float getTurretMaxPitch(uint32_t chassisCrc, int weaponIndex);

    // test support (not in the original): forget the loaded data so that install() can be run again
    static void clearForTest();
};

#endif
