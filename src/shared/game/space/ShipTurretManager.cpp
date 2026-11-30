// ShipTurretManager.cpp -- see ShipTurretManager.h.
#include "ShipTurretManager.h"

#include "CrcStrings.h"
#include "DataTable.h"
#include "IffSource.h"
#include "ShipChassis.h"
#include "UtilityDiag.h"

#include <map>
#include <string>

namespace
{
    struct ShipTurretData
    {
        float minYaw;
        float maxYaw;
        float minPitch;
        float maxPitch;
    };

    typedef std::map<int, ShipTurretData> WeaponTurretMap;
    typedef std::map<uint32_t, WeaponTurretMap> ChassisTurretMap;

    ChassisTurretMap s_shipTurretData;

    // (float)(PI * (1/180)): the product of the two float constants, stored as a float by the static initialiser
    const float PI_OVER_180 = static_cast<float>(static_cast<double>(3.1415927f) * static_cast<double>(0.0055555557f));

    const ShipTurretData *find(uint32_t chassisCrc, int weaponIndex)
    {
        ChassisTurretMap::const_iterator i = s_shipTurretData.find(chassisCrc);
        if (i == s_shipTurretData.end())
            return nullptr;
        WeaponTurretMap::const_iterator j = i->second.find(weaponIndex);
        if (j == i->second.end())
            return nullptr;
        return &j->second;
    }
}

void ShipTurretManager::install()
{
    Iff iff;
    if (!IffSource::open("datatables/space/ship_turret.iff", iff, true))
        return;

    DataTable dataTable;
    dataTable.load(iff);

    const int numberOfRows = dataTable.getNumRows();
    for (int row = 0; row < numberOfRows; ++row)
    {
        const std::string chassisName(dataTable.getStringValue(std::string("chassis"), row));
        const TemporaryCrcString chassisCrcString(chassisName.c_str(), false);
        const ShipChassis *const chassis = ShipChassis::findShipChassisByName(chassisCrcString);
        if (!chassis)
            UtilityDiag::fatal("ShipTurretManager::install: no such chassis '%s'", chassisName.c_str());

        const int weaponIndex = dataTable.getIntValue(std::string("weaponIndex"), row);
        ShipTurretData &data = s_shipTurretData[chassis->getCrc()][weaponIndex];
        data.minYaw = dataTable.getFloatValue(std::string("minYaw"), row) * PI_OVER_180;
        data.maxYaw = dataTable.getFloatValue(std::string("maxYaw"), row) * PI_OVER_180;
        data.minPitch = dataTable.getFloatValue(std::string("minPitch"), row) * PI_OVER_180;
        data.maxPitch = dataTable.getFloatValue(std::string("maxPitch"), row) * PI_OVER_180;
    }
}

bool ShipTurretManager::isTurret(uint32_t chassisCrc, int weaponIndex)
{
    return find(chassisCrc, weaponIndex) != nullptr;
}

float ShipTurretManager::getTurretMinYaw(uint32_t chassisCrc, int weaponIndex)
{
    const ShipTurretData *d = find(chassisCrc, weaponIndex);
    return d ? d->minYaw : 0.0f;
}

float ShipTurretManager::getTurretMaxYaw(uint32_t chassisCrc, int weaponIndex)
{
    const ShipTurretData *d = find(chassisCrc, weaponIndex);
    return d ? d->maxYaw : 0.0f;
}

float ShipTurretManager::getTurretMinPitch(uint32_t chassisCrc, int weaponIndex)
{
    const ShipTurretData *d = find(chassisCrc, weaponIndex);
    return d ? d->minPitch : 0.0f;
}

float ShipTurretManager::getTurretMaxPitch(uint32_t chassisCrc, int weaponIndex)
{
    const ShipTurretData *d = find(chassisCrc, weaponIndex);
    return d ? d->maxPitch : 0.0f;
}

void ShipTurretManager::clearForTest()
{
    s_shipTurretData.clear();
}
