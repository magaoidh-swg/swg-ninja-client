// ShipComponentWeaponManager.cpp -- see ShipComponentWeaponManager.h.
#include "ShipComponentWeaponManager.h"

#include "CrcStrings.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentType.h"
#include "UtilityDiag.h"

#include <map>
#include <string>

namespace
{
    enum DatatableColumns
    {
        DC_componentName,
        DC_projectileIndex,
        DC_range,
        DC_speed,
        DC_ammoConsuming,
        DC_missile,
        DC_countermeasure,
        DC_mining,
        DC_tractor
    };

    struct Data
    {
        int projectileIndex;
        bool ammoConsuming;
        bool missile;
        bool countermeasure;
        bool mining;
        bool tractor;
        float range;
        float speed;
    };

    typedef std::map<uint32_t, Data> CrcDataMap;
    CrcDataMap s_dataMap;
    bool s_installed = false;

    const Data *find(uint32_t componentCrc)
    {
        CrcDataMap::const_iterator it = s_dataMap.find(componentCrc);
        return it != s_dataMap.end() ? &it->second : nullptr;
    }
}

void ShipComponentWeaponManager::install()
{
    s_installed = true;
    const std::string filename("datatables/space/ship_weapon_components.iff");
    DataTable *const dt = DataTableManager::getTable(filename, true);
    if (!dt)
    {
        UtilityDiag::warning("ShipComponentWeaponManager no such datatable [%s]", filename.c_str());
        return;
    }

    const int numRows = dt->getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        const std::string &componentName = dt->getStringValue(DC_componentName, row);
        const TemporaryCrcString nameString(componentName.c_str(), true);
        const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorByName(nameString);
        if (!descriptor)
        {
            UtilityDiag::warning("getComponentType datatable specified invalid component [%s]", componentName.c_str());
            continue;
        }
        if (descriptor->getComponentType() != ShipComponentType::SCT_weapon)
        {
            UtilityDiag::warning("ShipComponentWeaponManager specified non-weapon component [%s]", componentName.c_str());
            continue;
        }

        Data data;
        data.projectileIndex = dt->getIntValue(DC_projectileIndex, row);
        data.ammoConsuming = dt->getIntValue(DC_ammoConsuming, row) != 0;
        data.missile = dt->getIntValue(DC_missile, row) != 0;
        data.countermeasure = dt->getIntValue(DC_countermeasure, row) != 0;
        data.mining = dt->getIntValue(DC_mining, row) != 0;
        data.tractor = dt->getIntValue(DC_tractor, row) != 0;
        data.range = dt->getFloatValue(DC_range, row);
        data.speed = dt->getFloatValue(DC_speed, row);
        s_dataMap.insert(std::make_pair(descriptor->getCrc(), data));   // an existing entry is kept
    }

    ExitChain::add(ShipComponentWeaponManager::remove, "ShipComponentWeaponManager::remove");
}

void ShipComponentWeaponManager::remove()
{
    s_installed = false;
    s_dataMap.clear();
}

int ShipComponentWeaponManager::getProjectileIndex(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->projectileIndex : -1;
}

bool ShipComponentWeaponManager::isAmmoConsuming(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->ammoConsuming : false;
}

bool ShipComponentWeaponManager::isMissile(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->missile : false;
}

bool ShipComponentWeaponManager::isCountermeasure(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->countermeasure : false;
}

bool ShipComponentWeaponManager::isMining(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->mining : false;
}

bool ShipComponentWeaponManager::isTractor(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->tractor : false;
}

float ShipComponentWeaponManager::getRange(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->range : 0.0f;
}

float ShipComponentWeaponManager::getProjectileSpeed(uint32_t componentCrc)
{
    const Data *d = find(componentCrc);
    return d ? d->speed : 0.0f;
}
