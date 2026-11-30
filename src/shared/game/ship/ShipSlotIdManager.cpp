// ShipSlotIdManager.cpp -- see ShipSlotIdManager.h.
#include "ShipSlotIdManager.h"

#include "ShipChassisSlotType.h"
#include "SlotIdManager.h"
#include "UtilityDiag.h"

#include <cstdio>
#include <string>

namespace
{
    const int cs_numGunners = ShipChassisSlotType::cms_numWeaponIndices;    // 100

    SlotId s_shipPilotSlotId;
    SlotId s_pobShipPilotSlotId;
    SlotId s_shipOperationsSlotId;
    SlotId s_pobShipOperationsSlotId;
    SlotId s_shipGunnerSlotIds[cs_numGunners];
    SlotId s_pobShipGunnerSlotIds[cs_numGunners];
    SlotId s_shipDroidSlotId;
    bool s_installed = false;

    void checkIndex(int weaponIndex)
    {
        if (weaponIndex < 0 || weaponIndex >= cs_numGunners)
            UtilityDiag::fatal("tried to get gunner slot id for invalid weaponIndex");
    }
}

void ShipSlotIdManager::install()
{
    if (!SlotIdManager::isInstalled())
        return;

    s_shipPilotSlotId = SlotIdManager::findSlotId(std::string("ship_pilot"));
    s_pobShipPilotSlotId = SlotIdManager::findSlotId(std::string("ship_pilot_pob"));
    s_shipOperationsSlotId = SlotIdManager::findSlotId(std::string("ship_operations"));
    s_pobShipOperationsSlotId = SlotIdManager::findSlotId(std::string("ship_operations_pob"));

    for (int i = 0; i < cs_numGunners; ++i)
    {
        char buf[32];
        std::snprintf(buf, 0x1f, "ship_gunner%d", i);
        buf[0x1f] = '\0';
        s_shipGunnerSlotIds[i] = SlotIdManager::findSlotId(std::string(buf));
        std::snprintf(buf, 0x1f, "ship_gunner%d_pob", i);
        buf[0x1f] = '\0';
        s_pobShipGunnerSlotIds[i] = SlotIdManager::findSlotId(std::string(buf));
    }

    s_shipDroidSlotId = SlotIdManager::findSlotId(std::string("ship_droid"));
    s_installed = true;
}

bool ShipSlotIdManager::isInstalled()
{
    return s_installed;
}

const SlotId &ShipSlotIdManager::getShipPilotSlotId() { return s_shipPilotSlotId; }
const SlotId &ShipSlotIdManager::getPobShipPilotSlotId() { return s_pobShipPilotSlotId; }
const SlotId &ShipSlotIdManager::getShipOperationsSlotId() { return s_shipOperationsSlotId; }
const SlotId &ShipSlotIdManager::getPobShipOperationsSlotId() { return s_pobShipOperationsSlotId; }
const SlotId &ShipSlotIdManager::getShipDroidSlotId() { return s_shipDroidSlotId; }

const SlotId &ShipSlotIdManager::getShipGunnerSlotId(int weaponIndex)
{
    checkIndex(weaponIndex);
    return s_shipGunnerSlotIds[weaponIndex];
}

const SlotId &ShipSlotIdManager::getPobShipGunnerSlotId(int weaponIndex)
{
    checkIndex(weaponIndex);
    return s_pobShipGunnerSlotIds[weaponIndex];
}

int ShipSlotIdManager::getGunnerSlotWeaponIndex(const SlotId &slotId)
{
    for (int i = 0; i < cs_numGunners; ++i)
        if (s_shipGunnerSlotIds[i] == slotId || s_pobShipGunnerSlotIds[i] == slotId)
            return i;
    return -1;
}

bool ShipSlotIdManager::isGunnerSlot(const SlotId &slotId)
{
    return getGunnerSlotWeaponIndex(slotId) != -1;
}
