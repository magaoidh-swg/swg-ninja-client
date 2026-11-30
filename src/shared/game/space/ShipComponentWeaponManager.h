// ShipComponentWeaponManager.h -- per weapon component data (projectile index, kind flags, range, projectile speed) read from
// datatables/space/ship_weapon_components.iff and keyed by the component descriptor crc.
//
#ifndef SWG_SHARED_GAME_SPACE_SHIPCOMPONENTWEAPONMANAGER_H
#define SWG_SHARED_GAME_SPACE_SHIPCOMPONENTWEAPONMANAGER_H

#include <cstdint>

class ShipComponentWeaponManager
{
public:
    static void install();
    static void remove();
    static int getProjectileIndex(uint32_t componentCrc);
    static bool isAmmoConsuming(uint32_t componentCrc);
    static bool isMissile(uint32_t componentCrc);
    static bool isCountermeasure(uint32_t componentCrc);
    static bool isMining(uint32_t componentCrc);
    static bool isTractor(uint32_t componentCrc);
    static float getRange(uint32_t componentCrc);
    static float getProjectileSpeed(uint32_t componentCrc);
};

#endif
