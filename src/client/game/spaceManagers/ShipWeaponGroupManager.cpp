// ShipWeaponGroupManager.cpp -- see ShipWeaponGroupManager.h.
#include "ShipWeaponGroupManager.h"

#include "ExitChain.h"
#include "ForceFeedbackEffectTemplate.h"
#include "ForceFeedbackEffectTemplateList.h"
#include "Game.h"
#include "CreatureObject.h"
#include "Iff.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "InstallTimer.h"
#include "Os.h"
#include "ShipChassisSlotType.h"
#include "ShipObject.h"
#include "ShipWeaponGroup.h"
#include "ShipWeaponGroupsForShip.h"
#include "SpaceManagersExternals.h"
#include "Tag.h"
#include "Transceiver.h"
#include "UtilityDiag.h"

#include <map>
#include <string>

namespace
{
    using Manager = ShipWeaponGroupManager;
    using Groups = ShipWeaponGroupsForShip;

    // the profile file: FORM WPGS / FORM 0000 or 0001 / FORM WGFS per ship (chunk INFO = the ship id as text, then the ship's groups)
    Tag const cs_fileForm = TAG(W, P, G, S);
    Tag const cs_shipForm = TAG(W, G, F, S);
    Tag const cs_shipInfo = TAG(I, N, F, O);
    Tag const cs_version0 = TAG_STR("0000");
    Tag const cs_version1 = TAG_STR("0001");

    int const cs_weaponSlots = ShipChassisSlotType::cms_numWeaponIndices;   // 100
    int const cs_noSelection = -1;
    int const cs_noMissileType = -1;

    std::map<NetworkId, Groups *> s_groupsByShip;
    std::string s_profilePath;
    ForceFeedbackEffectTemplate const *s_gunsFireFeedback = nullptr;
    int s_selected[Manager::GT_Types] = { cs_noSelection, cs_noSelection };   // projectile / missile

    // the two transceivers
    MessageDispatch::Transceiver<Manager::Messages::WeaponGroupChanged::Payload const &, Manager::Messages::WeaponGroupChanged> s_selectionChanged;
    MessageDispatch::Transceiver<Manager::Messages::WeaponGroupsResetForShip::Payload const &, Manager::Messages::WeaponGroupsResetForShip> s_groupsReset;

    void announceSelection(int type)
    {
        s_selectionChanged.emitMessage(std::make_pair(static_cast<Manager::GroupType>(type), s_selected[type]));
    }

    // both selections go back to "none", each one announced
    void clearSelections()
    {
        for (int type = 0; type < Manager::GT_Types; ++type)
        {
            s_selected[type] = cs_noSelection;
            announceSelection(type);
        }
    }

    // the gunner stations are the seat types 4 .. 11; station n fires weapon n - 4
    int gunnerWeapon(CreatureObject const &gunner)
    {
        int const seat = gunner.getSeatType();
        if (seat < 4 || seat > 11)
            return -1;
        return seat - 4;
    }

    int weaponChassisSlot(int weapon)
    {
        return static_cast<int>(ShipChassisSlotType::SCST_weapon_first) + weapon;
    }

    // a projectile group cycles over non-missile weapons, a missile group over missile weapons
    bool weaponFitsType(ShipObject const &ship, int weapon, int type)
    {
        bool const missile = ship.isMissile(weapon);
        return missile ? (type == Manager::GT_Missile) : (type == Manager::GT_Projectile);
    }

    // every WGFS form of the version form; a ship id read twice keeps its first groups (the original leaks the duplicate
    // this frees it)
    void readShips(Iff &file, Tag version, void (Groups::*readGroups)(Iff &))
    {
        file.enterForm(version);
        while (!file.atEndOfForm() && file.enterForm(cs_shipForm))
        {
            file.enterChunk(cs_shipInfo);
            NetworkId const shipId(file.read_string());
            file.exitChunk();

            Groups *const groups = new Groups(shipId);
            (groups->*readGroups)(file);
            if (!s_groupsByShip.insert(std::make_pair(shipId, groups)).second)
                delete groups;

            file.exitForm();
        }
        file.exitForm();
    }
}

void ShipWeaponGroupManager::install()
{
    InstallTimer const timer("ShipWeaponGroupManager::install");
    ExitChain::add(ShipWeaponGroupManager::remove, "ShipWeaponGroupManager::remove");
    s_gunsFireFeedback = ForceFeedbackEffectTemplateList::fetch(std::string("forcefeedback/guns_fire.ffe"), true);
    clearSelections();
}

void ShipWeaponGroupManager::remove()
{
    clear();
    if (s_gunsFireFeedback != nullptr)
        ForceFeedbackEffectTemplateList::release(s_gunsFireFeedback);
    s_gunsFireFeedback = nullptr;
}

void ShipWeaponGroupManager::clear()
{
    for (auto &node : s_groupsByShip)
        delete node.second;
    s_groupsByShip.clear();
    clearSelections();
}

void ShipWeaponGroupManager::reset()
{
    save();
    clear();
    load();
}

std::string const &ShipWeaponGroupManager::getFilePath() { return s_profilePath; }
void ShipWeaponGroupManager::setFilePathForTest(std::string const &path) { s_profilePath = path; }

// "profiles/<login>/<cluster>/<character id>.wpg"; a missing file starts from the defaults
void ShipWeaponGroupManager::load()
{
    s_profilePath.clear();

    std::string login;
    std::string cluster;
    Unicode::String character;
    NetworkId characterId;
    if (!SpaceManagersExternals::hooks().getPlayerPath(login, cluster, character, characterId))
        return;

    s_profilePath = "profiles/";
    s_profilePath += login;
    s_profilePath += "/";
    s_profilePath += cluster;
    s_profilePath += "/";
    s_profilePath += characterId.getValueString();
    s_profilePath += ".wpg";

    Iff file;
    if (!IffSource::open(s_profilePath, file, true))
    {
        resetDefaults();
        return;
    }

    // the original enters WPGS with validation; the Iff class here reports a mismatch, which skips the contents
    if (file.enterForm(cs_fileForm))
    {
        if (!file.atEndOfForm())
        {
            Tag const version = file.getCurrentName();
            if (version == cs_version0)
                load_0000(file);
            else if (version == cs_version1)
                load_0001(file);
        }
        file.exitForm();
    }

    updateWeaponGroups();
}

void ShipWeaponGroupManager::load_0000(Iff &iff) { readShips(iff, cs_version0, &Groups::load_0000); }
void ShipWeaponGroupManager::load_0001(Iff &iff) { readShips(iff, cs_version1, &Groups::load_0001); }

// only the ships whose groups the user changed are written (always as version 0001)
void ShipWeaponGroupManager::save()
{
    if (s_profilePath.empty())
        return;

    IffWriter file;   // Iff(0x2004, growable)
    file.insertForm(cs_fileForm);
    file.insertForm(cs_version1);
    for (auto const &node : s_groupsByShip)
    {
        Groups *const groups = node.second;
        if (!groups->isUserModified())
            continue;
        file.insertForm(cs_shipForm);
        file.insertChunk(cs_shipInfo);
        file.insertChunkString(groups->getShipId().getValueString().c_str());
        file.exitChunk();
        groups->save(file);
        file.exitForm();
    }
    file.exitForm();
    file.exitForm();

    // the folder is everything before the last '/', or the whole path when it has none (Os::createDirectories)
    std::string::size_type const cut = s_profilePath.rfind('/');
    std::string const folder = (cut == std::string::npos) ? s_profilePath : s_profilePath.substr(0, cut);
    Os::createDirectories(folder.c_str());

    if (!file.write(s_profilePath.c_str(), true))
        UtilityDiag::warning("ShipWeaponGroupManager failed to write file [%s]", s_profilePath.c_str());
}

void ShipWeaponGroupManager::resetDefaults()
{
    clear();
    save();
    updateWeaponGroups();
}

// every ship is asked (no short cut); any change is saved and the selections are refreshed
void ShipWeaponGroupManager::update(float)
{
    bool changed = false;
    for (auto const &node : s_groupsByShip)
        changed = node.second->checkForModifications() || changed;

    if (!changed)
        return;
    save();
    updateWeaponGroups();
}

// an unknown ship gets its default groups
ShipWeaponGroupsForShip &ShipWeaponGroupManager::getShipWeaponGroupsForShip(NetworkId const &shipId)
{
    if (!shipId.isValid())
        UtilityDiag::fatal("ShipWeaponGroupManager::getShipWeaponGroupsForShip invalid shipId");

    auto const known = s_groupsByShip.find(shipId);
    if (known != s_groupsByShip.end())
        return *known->second;

    Groups *const fresh = new Groups(shipId);
    fresh->resetDefaults();
    s_groupsByShip.insert(std::make_pair(shipId, fresh));
    return *fresh;
}

void ShipWeaponGroupManager::getAllShipWeaponGroupsForShip(ShipWeaponGroupsForShipVector &result)
{
    result.reserve(result.size() + s_groupsByShip.size());
    for (auto const &node : s_groupsByShip)
        result.push_back(node.second);
}

// a pilot fires every non-turret weapon of the group (stopping once as many have fired as the group holds); a gunner fires the weapon
// of the station
bool ShipWeaponGroupManager::fireWeaponGroupForCurrentShip(int groupId)
{
    CreatureObject *const player = SpaceManagersExternals::hooks().getPlayerCreature();
    if (player == nullptr)
        return false;

    if (ShipObject *const piloted = ShipObject::getPlayerPilotedShip())
    {
        Groups &groups = getShipWeaponGroupsForShip(piloted->getNetworkId());
        if (groupId < 0 || groupId >= groups.getGroupCount())
            return false;

        ShipWeaponGroup const &group = groups.getGroup(groupId);
        int const members = group.getWeaponCount();
        int fired = 0;
        for (int weapon = 0; weapon < cs_weaponSlots; ++weapon)
        {
            if (fired >= members)
                break;
            if (!group.hasWeapon(weapon) || piloted->isTurret(weapon))
                continue;
            if (piloted->fireWeapon(weapon))
                ++fired;
        }
        return fired > 0;
    }

    ShipObject *const occupied = ShipObject::getPlayerContainingShip();
    if (occupied == nullptr)
        return false;
    int const weapon = gunnerWeapon(*player);
    return weapon >= 0 && occupied->fireWeapon(weapon);
}

// unless forced, groups the user edited stay as they are
void ShipWeaponGroupManager::resetDefaultsForShip(NetworkId const &shipId, bool override)
{
    Groups &groups = getShipWeaponGroupsForShip(shipId);
    if (!override && groups.isUserModified())
        return;

    groups.resetDefaults();

    ShipObject const *const piloted = ShipObject::getPlayerPilotedShip();
    if (piloted != nullptr && piloted->getNetworkId() == shipId)
        updateWeaponGroups();

    s_groupsReset.emitMessage(shipId);
}

bool ShipWeaponGroupManager::fireCurrentWeaponGroupForShip(GroupType groupType)
{
    return fireWeaponGroupForCurrentShip(s_selected[groupType]);
}

// every installed countermeasure weapon of the piloted ship is fired
bool ShipWeaponGroupManager::fireCountermeasure()
{
    if (SpaceManagersExternals::hooks().getPlayerCreature() == nullptr)
        return false;
    ShipObject *const piloted = ShipObject::getPlayerPilotedShip();
    if (piloted == nullptr)
        return false;

    bool anyFired = false;
    for (int weapon = 0; weapon < cs_weaponSlots; ++weapon)
    {
        if (!piloted->isSlotInstalled(weaponChassisSlot(weapon)) || !piloted->isCountermeasure(weapon))
            continue;
        if (piloted->fireWeapon(weapon))
            anyFired = true;
    }
    return anyFired;
}

int ShipWeaponGroupManager::getCurrentGroup(GroupType groupType) { return s_selected[groupType]; }

// group 0 never counts as a missile selection here
int ShipWeaponGroupManager::getMissileTypeIdFromCurrentGroup()
{
    int const selected = getCurrentGroup(GT_Missile);
    if (selected <= 0)
        return cs_noMissileType;
    return getMissileTypeIdFromGroupId(selected);
}

// the ammo type of the group's first missile weapon, or of the gunner station's weapon
int ShipWeaponGroupManager::getMissileTypeIdFromGroupId(int groupId)
{
    CreatureObject *const player = SpaceManagersExternals::hooks().getPlayerCreature();
    if (player == nullptr)
        return cs_noMissileType;

    if (ShipObject *const piloted = ShipObject::getPlayerPilotedShip())
    {
        Groups &groups = getShipWeaponGroupsForShip(piloted->getNetworkId());
        if (groupId < 0 || groupId >= groups.getGroupCount())
        {
            UtilityDiag::warning("ShipWeaponGroupManager::getMissileTypeIdFromGroupId Invalid group id [%d]", groupId);
            return cs_noMissileType;
        }

        ShipWeaponGroup const &group = groups.getGroup(groupId);
        // the original's loop tests "weapon count > 0" but never counts anything, so an empty group finds nothing and a non-empty one scans all slots
        if (group.getWeaponCount() <= 0)
            return cs_noMissileType;
        for (int weapon = 0; weapon < cs_weaponSlots; ++weapon)
        {
            if (group.hasWeapon(weapon) && piloted->isMissile(weapon))
                return piloted->getWeaponAmmoType(weaponChassisSlot(weapon));
        }
        return cs_noMissileType;
    }

    ShipObject *const occupied = ShipObject::getPlayerContainingShip();
    if (occupied == nullptr)
        return cs_noMissileType;
    int const weapon = gunnerWeapon(*player);
    if (weapon < 0 || !occupied->isMissile(weapon))
        return cs_noMissileType;
    return occupied->getWeaponAmmoType(weaponChassisSlot(weapon));
}

// steps the selection of one group type (or of both, with GT_Types) forwards or backwards to the next group that holds a weapon of that
// type which is not a countermeasure.  Every step stores its result (-1 for an unusable group) and announces it whenever it differs from the
// selection the search started from.
bool ShipWeaponGroupManager::findCurrentGroup(int groupType, bool isPrevious)
{
    if (SpaceManagersExternals::hooks().getPlayerCreature() == nullptr)
        return false;
    ShipObject *const piloted = ShipObject::getPlayerPilotedShip();
    if (piloted == nullptr)
        return false;

    Groups const &groups = getShipWeaponGroupsForShip(piloted->getNetworkId());
    int const groupCount = groups.getGroupCount();
    if (groupCount == 0)
        return false;

    int const step = isPrevious ? -1 : 1;
    bool announced = false;
    for (int type = GT_Projectile; type < GT_Types; ++type)
    {
        if (groupType != GT_Types && groupType != type)
            continue;

        int const startedFrom = s_selected[type];
        int candidate = startedFrom;
        bool usable = false;
        for (int tries = 0; tries < groupCount && !usable; ++tries)
        {
            candidate += step;
            if (candidate >= groupCount)
                candidate = 0;
            else if (candidate < 0)
                candidate = groupCount - 1;

            // the first weapon of the group that fits the type decides: a countermeasure makes the group unusable
            ShipWeaponGroup const &group = groups.getGroup(candidate);
            for (int weapon = 0; weapon < cs_weaponSlots; ++weapon)
            {
                if (!group.hasWeapon(weapon) || !weaponFitsType(*piloted, weapon, type))
                    continue;
                usable = !piloted->isCountermeasure(weapon);
                break;
            }

            s_selected[type] = usable ? candidate : cs_noSelection;
            if (s_selected[type] != startedFrom)
            {
                announceSelection(type);
                announced = true;
            }
        }
    }
    return announced;
}

// the first weapon of the selected group that fits the type; 100 (cms_numWeaponIndices) when there is none
int ShipWeaponGroupManager::getWeaponIndexFromCurrentGroup(int groupType)
{
    if (SpaceManagersExternals::hooks().getPlayerCreature() == nullptr || groupType >= GT_Types)
        return cs_weaponSlots;
    ShipObject *const piloted = ShipObject::getPlayerPilotedShip();
    if (piloted == nullptr)
        return cs_weaponSlots;

    Groups const &groups = getShipWeaponGroupsForShip(piloted->getNetworkId());
    int const selected = s_selected[groupType];
    if (groups.getGroupCount() == 0 || selected < 0)
        return cs_weaponSlots;

    ShipWeaponGroup const &group = groups.getGroup(selected);
    for (int weapon = 0; weapon < cs_weaponSlots; ++weapon)
    {
        if (group.hasWeapon(weapon) && weaponFitsType(*piloted, weapon, groupType))
            return weapon;
    }
    return cs_weaponSlots;
}

void ShipWeaponGroupManager::updateWeaponGroups()
{
    findCurrentGroup(GT_Types, false);
}
