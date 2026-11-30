// ShipSlotIdManager.h -- the container slot ids used by ships: pilot / operations / droid slots and the 100 gunner slots (plain and
// POB variants), resolved once from the SlotIdManager.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPSLOTIDMANAGER_H
#define SWG_SHARED_GAME_SHIP_SHIPSLOTIDMANAGER_H

#include "SlotId.h"

namespace ShipSlotIdManager
{
    void install();
    bool isInstalled();

    const SlotId &getShipPilotSlotId();
    const SlotId &getPobShipPilotSlotId();
    const SlotId &getShipOperationsSlotId();
    const SlotId &getPobShipOperationsSlotId();
    const SlotId &getShipDroidSlotId();
    const SlotId &getShipGunnerSlotId(int weaponIndex);
    const SlotId &getPobShipGunnerSlotId(int weaponIndex);
    int getGunnerSlotWeaponIndex(const SlotId &slotId);
    bool isGunnerSlot(const SlotId &slotId);
}

#endif
