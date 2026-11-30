// ShipWeaponGroupsForShip.cpp -- see ShipWeaponGroupsForShip.h.
#include "ShipWeaponGroupsForShip.h"

#include "Iff.h"
#include "IffWriter.h"
#include "NetworkIdManager.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentWeaponManager.h"
#include "ShipObject.h"
#include "ShipTurretManager.h"
#include "ShipWeaponGroup.h"
#include "Tag.h"
#include "UnicodeUtils.h"
#include "UtilityDiag.h"

#include <cstdio>
#include <string>

namespace
{
    const Tag TAG_SWGI = TAG(S, W, G, I);   // 0x53574749

    ShipObject *findShip(const NetworkId &shipId)
    {
        return dynamic_cast<ShipObject *>(NetworkIdManager::getObjectById(shipId));
    }
}

ShipWeaponGroupsForShip::ShipWeaponGroupsForShip(const NetworkId &shipId)
: m_shipId(shipId),
  m_weaponGroups(new std::vector<ShipWeaponGroup *>(NUM_GROUPS, static_cast<ShipWeaponGroup *>(0))),
  m_userModified(false)
{
    for (int index = 0; index < NUM_GROUPS; ++index)
        (*m_weaponGroups)[static_cast<size_t>(index)] = new ShipWeaponGroup(index);
}

ShipWeaponGroupsForShip::~ShipWeaponGroupsForShip()
{
    for (size_t i = 0; i < m_weaponGroups->size(); ++i)
        delete (*m_weaponGroups)[i];
    delete m_weaponGroups;
    m_weaponGroups = 0;
}

int ShipWeaponGroupsForShip::getGroupCount() const { return static_cast<int>(m_weaponGroups->size()); }

ShipWeaponGroup &ShipWeaponGroupsForShip::getGroup(int groupId) { return *(*m_weaponGroups)[static_cast<size_t>(groupId)]; }

const ShipWeaponGroup &ShipWeaponGroupsForShip::getGroup(int groupId) const { return *(*m_weaponGroups)[static_cast<size_t>(groupId)]; }

const NetworkId &ShipWeaponGroupsForShip::getShipId() const { return m_shipId; }

bool ShipWeaponGroupsForShip::isUserModified() const { return m_userModified; }

void ShipWeaponGroupsForShip::resetDefaults()
{
    for (size_t i = 0; i < m_weaponGroups->size(); ++i)
    {
        ShipWeaponGroup *const group = (*m_weaponGroups)[i];
        group->clear();
        group->clearUserModified();
    }

    // each weapon goes into its own group: projectiles first, then ammo consuming non missiles, then missiles, then countermeasures
    const int groupCount = getGroupCount();
    int group = 0;

    const ShipObject *const ship = findShip(m_shipId);
    if (!ship)
    {
        m_userModified = false;
        return;
    }

    for (int groupType = 0; groupType < 4; ++groupType)
    {
        for (int weaponIndex = 0; weaponIndex < ShipChassisSlotType::cms_numWeaponIndices && group < groupCount; ++weaponIndex)
        {
            const int chassisSlot = static_cast<int>(ShipChassisSlotType::SCST_weapon_first) + weaponIndex;
            const uint32_t componentCrc = ship->getComponentCrc(chassisSlot);
            if (componentCrc == 0 || ShipTurretManager::isTurret(ship->getChassisType(), weaponIndex))
                continue;

            const bool isAmmoConsuming = ShipComponentWeaponManager::isAmmoConsuming(componentCrc);
            const bool isMissile = ShipComponentWeaponManager::isMissile(componentCrc);
            const bool isCountermeasure = ShipComponentWeaponManager::isCountermeasure(componentCrc);

            switch (groupType)
            {
            case 0:   // projectile
                if (isAmmoConsuming || isMissile || isCountermeasure)
                    continue;
                break;
            case 1:   // ammo consuming non missile
                if (!isAmmoConsuming || isMissile || isCountermeasure)
                    continue;
                break;
            case 2:   // missile
                if (!isMissile)
                    continue;
                break;
            case 3:   // countermeasure
                if (!isCountermeasure)
                    continue;
                break;
            default:
                break;
            }

            ShipWeaponGroup &shipWeaponGroup = getGroup(group);
            shipWeaponGroup.addWeapon(weaponIndex, isMissile, isCountermeasure);
            shipWeaponGroup.clearUserModified();
            ++group;
        }
    }
    m_userModified = false;
}

void ShipWeaponGroupsForShip::load_0000(Iff &iff)
{
    const ShipObject *const ship = findShip(m_shipId);
    const int groupCount = getGroupCount();

    while (!iff.atEndOfForm() && iff.enterChunk(TAG_SWGI))
    {
        const int groupId = iff.read_int32();
        if (groupId < 0 || groupId >= groupCount)
        {
            UtilityDiag::warning("ShipWeaponGroupsForShip load_0000 [%s] group [%d] invalid", m_shipId.getValueString().c_str(), groupId);
            iff.exitChunk();
            continue;
        }

        ShipWeaponGroup &shipWeaponGroup = getGroup(groupId);
        shipWeaponGroup.clear();

        const int numWeapons = iff.read_int32();
        for (int i = 0; i < numWeapons; ++i)
        {
            const int weaponIndex = iff.read_int32();
            bool isMissile = false;
            bool isCountermeasure = false;
            if (ship)
            {
                isMissile = ship->isMissile(weaponIndex);
                isCountermeasure = ship->isCountermeasure(weaponIndex);
            }
            shipWeaponGroup.addWeapon(weaponIndex, isMissile, isCountermeasure);
        }

        if (shipWeaponGroup.isUserModified())
        {
            m_userModified = true;
            shipWeaponGroup.clearUserModified();
        }
        iff.exitChunk();
    }
}

void ShipWeaponGroupsForShip::load_0001(Iff &iff)
{
    const int groupCount = getGroupCount();

    while (!iff.atEndOfForm() && iff.enterChunk(TAG_SWGI))
    {
        const int groupId = iff.read_int32();
        if (groupId < 0 || groupId >= groupCount)
        {
            UtilityDiag::warning("ShipWeaponGroupsForShip load_0001 [%s] group [%d] invalid", m_shipId.getValueString().c_str(), groupId);
            iff.exitChunk();
            continue;
        }

        ShipWeaponGroup &shipWeaponGroup = getGroup(groupId);
        shipWeaponGroup.clear();

        const int numWeapons = iff.read_int32();
        for (int i = 0; i < numWeapons; ++i)
        {
            const int weaponIndex = iff.read_int32();
            const uint8_t isMissile = iff.read_uint8();
            const uint8_t isCountermeasure = iff.read_uint8();
            shipWeaponGroup.addWeapon(weaponIndex, isMissile != 0, isCountermeasure != 0);
        }

        if (shipWeaponGroup.isUserModified())
        {
            m_userModified = true;
            shipWeaponGroup.clearUserModified();
        }
        iff.exitChunk();
    }
}

void ShipWeaponGroupsForShip::save(IffWriter &iff)
{
    if (!isUserModified())
    {
        UtilityDiag::warning("ShipWeaponGroupsForShip::save attempt to save groups that are not user modified.");
        return;
    }

    for (size_t i = 0; i < m_weaponGroups->size(); ++i)
    {
        const ShipWeaponGroup *const shipWeaponGroup = (*m_weaponGroups)[i];
        if (shipWeaponGroup->isEmpty())
            continue;

        iff.insertChunk(TAG_SWGI);
        iff.insertChunkData(static_cast<int32_t>(shipWeaponGroup->getGroupId()));
        const int weaponCount = shipWeaponGroup->getWeaponCount();
        iff.insertChunkData(static_cast<int32_t>(weaponCount));

        int weaponsInserted = 0;
        for (int weaponIndex = 0; weaponIndex < ShipChassisSlotType::cms_numWeaponIndices && weaponsInserted < weaponCount; ++weaponIndex)
        {
            if (shipWeaponGroup->hasWeapon(weaponIndex))
            {
                iff.insertChunkData(static_cast<int32_t>(weaponIndex));
                iff.insertChunkData<uint8_t>(static_cast<uint8_t>(shipWeaponGroup->hasMissile(weaponIndex)));
                iff.insertChunkData<uint8_t>(static_cast<uint8_t>(shipWeaponGroup->hasCountermeasure(weaponIndex)));
                ++weaponsInserted;
            }
        }
        iff.exitChunk();
    }
}

bool ShipWeaponGroupsForShip::checkForModifications()
{
    bool modifications = false;
    for (size_t i = 0; i < m_weaponGroups->size(); ++i)
    {
        ShipWeaponGroup *const group = (*m_weaponGroups)[i];
        if (group->isUserModified())
        {
            modifications = true;
            group->clearUserModified();
        }
    }
    m_userModified = m_userModified || modifications;
    return modifications;
}

void ShipWeaponGroupsForShip::printInfo(Unicode::String &result) const
{
    const ShipObject *const ship = findShip(m_shipId);

    char buf[256];
    const size_t bufSize = sizeof(buf);

    std::snprintf(buf, bufSize, "(unlocalized) Ship [%s] (%s)\n", m_shipId.getValueString().c_str(),
                  ship ? Unicode::wideToNarrow(ship->getLocalizedName()).c_str() : "NOT LOADED");
    result += Unicode::narrowToWide(buf);

    std::snprintf(buf, bufSize, "(unlocalized) User Modifed [%s]\n", m_userModified ? "yes" : "default");
    result += Unicode::narrowToWide(buf);

    const int groupCount = getGroupCount();
    for (int groupIndex = 0; groupIndex < groupCount; ++groupIndex)
    {
        const ShipWeaponGroup &group = getGroup(groupIndex);
        if (group.isEmpty())
            continue;

        std::snprintf(buf, bufSize, "(unlocalized) Group [%d]\n", groupIndex);
        result += Unicode::narrowToWide(buf);

        const int weaponCount = group.getWeaponCount();
        int weaponsPrinted = 0;
        for (int weaponIndex = 0; weaponIndex < ShipChassisSlotType::cms_numWeaponIndices && weaponsPrinted < weaponCount; ++weaponIndex)
        {
            if (!group.hasWeapon(weaponIndex))
                continue;

            if (ship)
            {
                const int chassisSlot = weaponIndex + static_cast<int>(ShipChassisSlotType::SCST_weapon_first);
                const uint32_t componentCrc = ship->getComponentCrc(chassisSlot);
                if (componentCrc != 0)
                {
                    const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorByCrc(componentCrc);
                    const std::string descriptorName = descriptor ? std::string(descriptor->getName().getString()) : std::string("none");
                    const Unicode::String weaponName = ship->getComponentName(chassisSlot);
                    std::snprintf(buf, bufSize, "%20d -[%s] (%s)\n", weaponIndex, descriptorName.c_str(), Unicode::wideToNarrow(weaponName).c_str());
                }
                else
                    std::snprintf(buf, bufSize, "%20d - WEAPON SLOT NOT INSTALLED\n", weaponIndex);
            }
            else
                std::snprintf(buf, bufSize, "%20d - SHIP NOT LOADED\n", weaponIndex);

            result += Unicode::narrowToWide(buf);
            ++weaponsPrinted;
        }
    }
}
