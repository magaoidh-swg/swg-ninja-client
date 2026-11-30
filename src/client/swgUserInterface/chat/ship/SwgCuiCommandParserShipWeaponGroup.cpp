// SwgCuiCommandParserShipWeaponGroup.cpp -- see SwgCuiCommandParserShipWeaponGroup.h.
#include "SwgCuiCommandParserShipWeaponGroup.h"

#include "CreatureObject.h"
#include "CuiSoundManager.h"
#include "Game.h"
#include "ShipChassisSlotType.h"
#include "ShipObject.h"
#include "ShipWeaponGroup.h"
#include "ShipWeaponGroupManager.h"
#include "ShipWeaponGroupsForShip.h"
#include "UnicodeUtils.h"

#include <cstdlib>
#include <string>
#include <vector>

namespace
{
    typedef CommandParser::StringVector_t StringVector_t;
    typedef CommandParser::String_t String_t;

    // the table (13 rows and the terminator), built at start-up by the initialiser at from the name pointers
    const CommandParser::CmdInfo s_commandTable[] = {
        { "info", 0, "[all]", "Show all WeaponGroup info for ship(s)" },
        { "defaults", 0, "[all]", "Reset defaults for current or all ships' weapon groups" },
        { "add", 2, "<group> <weapon>", "Add a weapon to a group" },
        { "remove", 2, "<group> <weapon>", "Remove a weapon from a group" },
        { "clear", 1, "<group>", "Clear a weapon group" },
        { "fire", 0, "", "Fire weapons the specified projectile group." },
        { "fireProjectile", 0, "[next]", "Fire weapons in the current projectile group." },
        { "previousProjectile", 0, "", "Select previous projectile group." },
        { "nextProjectile", 0, "", "Select next projectile group." },
        { "fireMissile", 0, "[next]", "Fire weapons in the current missile group." },
        { "fireCountermeasures", 0, "", "Fire countermeasures." },
        { "previousMissile", 0, "", "Select previous missile group." },
        { "nextMissile", 0, "", "Select next missile group." },
        { "", 0, "", "" } };

    const String_t &arg(const StringVector_t &argv, size_t i)
    {
        static const String_t empty;
        return i < argv.size() ? argv[i] : empty;
    }

    int intArg(const StringVector_t &argv, size_t i) { return std::atoi(Unicode::wideToNarrow(arg(argv, i)).c_str()); }      // atoi

    void say(String_t &result, const char *text) { result += Unicode::narrowToWide(std::string(text)); }

    // the sound of a successful group change (CuiSoundManager::restart of the sound: "select_popup")
    void restartSelectSound() { CuiSoundManager::restart("select_popup"); }
}

const CommandParser::CmdInfo *SwgCuiCommandParserShipWeaponGroup::getCommandTable() { return s_commandTable; }

SwgCuiCommandParserShipWeaponGroup::SwgCuiCommandParserShipWeaponGroup()
: CommandParser("WeaponGroup", 0, "...", "Weapon Group commands", nullptr)
{
    createDelegateCommands(s_commandTable);
}

bool SwgCuiCommandParserShipWeaponGroup::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *)
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return true;
    if (argv.empty())
        return false;

    // ---- info [all] --------------------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], "info"))
    {
        const bool all = argv.size() > 1 && argv[1] == Unicode::narrowToWide(std::string("all"));
        ShipWeaponGroupManager::ShipWeaponGroupsForShipVector groups;
        if (!all)
        {
            ShipObject *const ship = dynamic_cast<ShipObject *>(ShipObject::getPilotedShip(*player));
            if (!ship)
            {
                say(result, "(unlocalized) Invalid ship");
                return true;
            }
            groups.push_back(&ShipWeaponGroupManager::getShipWeaponGroupsForShip(ship->getNetworkId()));
        }
        else
        {
            ShipWeaponGroupManager::getAllShipWeaponGroupsForShip(groups);
            if (groups.empty())
            {
                say(result, "(unlocalized) No ship groups");
                return true;
            }
        }
        for (size_t i = 0; i < groups.size(); ++i)
            groups[i]->printInfo(result);
        return true;
    }

    // ---- defaults [all] ----------------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], "defaults"))
    {
        if (argv.size() > 1 && argv[1] == Unicode::narrowToWide(std::string("all")))
        {
            ShipWeaponGroupManager::resetDefaults();
            return true;
        }
        ShipObject *const ship = dynamic_cast<ShipObject *>(ShipObject::getPilotedShip(*player));
        if (!ship)
        {
            say(result, "(unlocalized) Invalid ship");
            return true;
        }
        ShipWeaponGroupManager::resetDefaultsForShip(ship->getNetworkId(), true);
        return true;
    }

    // ---- add <group> <weapon> / remove <group> <weapon> ---------------------------------------------------------------------------------------------------------------
    const bool isAdd = isCommand(argv[0], "add");
    if (isAdd || isCommand(argv[0], "remove"))
    {
        ShipObject *const ship = dynamic_cast<ShipObject *>(ShipObject::getPilotedShip(*player));
        if (!ship)
        {
            say(result, "(unlocalized) Invalid ship");
            return true;
        }
        const int groupId = intArg(argv, 1);
        const int weaponIndex = intArg(argv, 2);
        ShipWeaponGroupsForShip &groups = ShipWeaponGroupManager::getShipWeaponGroupsForShip(ship->getNetworkId());
        if (groupId < 0 || groupId >= groups.getGroupCount())
        {
            say(result, "(unlocalized) Invalid group id");
            return true;
        }
        if (weaponIndex < 0 || weaponIndex >= ShipChassisSlotType::cms_numWeaponIndices)
        {
            say(result, "(unlocalized) Invalid weapon id.");
            return true;
        }
        if (!ship->isSlotInstalled(weaponIndex + static_cast<int>(ShipChassisSlotType::SCST_weapon_first)))
            say(result, "(unlocalized) Note: weapon slot is not currently installed.");

        ShipWeaponGroup &group = groups.getGroup(groupId);
        if (isAdd)
        {
            if (group.hasWeapon(weaponIndex))
                say(result, "(unlocalized) Weapon slot is already grouped.");
            else
                group.addWeapon(weaponIndex, ship->isMissile(weaponIndex), ship->isCountermeasure(weaponIndex));
        }
        else
        {
            if (!group.hasWeapon(weaponIndex))
                say(result, "(unlocalized) Weapon slot is not grouped.");
            else
                group.removeWeapon(weaponIndex);
        }
        return true;
    }

    // ---- clear <group> -----------------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], "clear"))
    {
        ShipObject *const ship = dynamic_cast<ShipObject *>(ShipObject::getPilotedShip(*player));
        if (!ship)
        {
            say(result, "(unlocalized) Invalid ship");
            return true;
        }
        const int groupId = intArg(argv, 1);
        ShipWeaponGroupsForShip &groups = ShipWeaponGroupManager::getShipWeaponGroupsForShip(ship->getNetworkId());
        if (groupId < 0 || groupId >= groups.getGroupCount())
        {
            say(result, "(unlocalized) Invalid group id");
            return true;
        }
        groups.getGroup(groupId).clear();
        return true;
    }

    // ---- fire <group> ------------------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], "fire"))
    {
        ShipWeaponGroupManager::fireWeaponGroupForCurrentShip(intArg(argv, 1));
        return true;
    }

    // ---- fireProjectile [next] / fireMissile [next] -------------------------------------------------------------------------------------------------------------------------
    const bool isFireProjectile = isCommand(argv[0], "fireProjectile");
    if (isFireProjectile || isCommand(argv[0], "fireMissile"))
    {
        const ShipWeaponGroupManager::GroupType groupType = isFireProjectile ? ShipWeaponGroupManager::GT_Projectile : ShipWeaponGroupManager::GT_Missile;
        ShipWeaponGroupManager::fireCurrentWeaponGroupForShip(groupType);
        if (argv.size() > 1)
            ShipWeaponGroupManager::findCurrentGroup(groupType, false);                             // cycle forward
        return true;
    }

    // ---- previousProjectile / nextProjectile / previousMissile / nextMissile ------------------------------------------------------------------------------------------------
    int groupType;
    bool isPrevious;
    if (isCommand(argv[0], "previousProjectile"))
    {
        groupType = ShipWeaponGroupManager::GT_Projectile;
        isPrevious = true;
    }
    else if (isCommand(argv[0], "nextProjectile"))
    {
        groupType = ShipWeaponGroupManager::GT_Projectile;
        isPrevious = false;
    }
    else if (isCommand(argv[0], "fireCountermeasures"))
    {
        ShipWeaponGroupManager::fireCountermeasure();
        return true;
    }
    else if (isCommand(argv[0], "previousMissile"))
    {
        groupType = ShipWeaponGroupManager::GT_Missile;
        isPrevious = true;
    }
    else if (isCommand(argv[0], "nextMissile"))
    {
        groupType = ShipWeaponGroupManager::GT_Missile;
        isPrevious = false;
    }
    else
        return false;

    if (ShipWeaponGroupManager::findCurrentGroup(groupType, isPrevious))
        restartSelectSound();
    return true;
}
