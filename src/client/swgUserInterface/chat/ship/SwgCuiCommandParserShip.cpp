// SwgCuiCommandParserShip.cpp -- see SwgCuiCommandParserShip.h.
#include "SwgCuiCommandParserShip.h"

#include "ClientObject.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "Game.h"
#include "NetworkIdManager.h"
#include "ObjectTemplate.h"
#include "ProjectileManager.h"
#include "Random.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentDescriptor.h"
#include "ShipHitEffectsManagerClient.h"
#include "ShipObject.h"
#include "SpaceControlMessages.h"
#include "SwgCuiCommandParserShipWeaponGroup.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace
{
    typedef CommandParser::StringVector_t StringVector_t;
    typedef CommandParser::String_t String_t;

    const double kPi = 3.14159265358979323846;

    // the table (filled by the initialiser): the "info" row and the terminator
    const CommandParser::CmdInfo s_commandTable[] = {
        { "info", 0, "", "Show ship info" },
        { "", 0, "", "" } };

    // the arguments the original reads without a bound check: the parser has checked the minimum argument count of the table rows, a call that skips it (the commands that are
    // not in the retail table) reads an empty string here instead of the stack garbage the original would read
    const String_t &arg(const StringVector_t &argv, size_t i)
    {
        static const String_t empty;
        return i < argv.size() ? argv[i] : empty;
    }

    std::string narrowArg(const StringVector_t &argv, size_t i) { return Unicode::wideToNarrow(arg(argv, i)); }
    float floatArg(const StringVector_t &argv, size_t i) { return static_cast<float>(std::atof(narrowArg(argv, i).c_str())); }       // atof, stored as float
    int intArg(const StringVector_t &argv, size_t i) { return std::atoi(narrowArg(argv, i).c_str()); }                               // atoi

    // dynamic_cast<ShipObject *>(player->getLookAtTarget.getObject) (on the result of CachedNetworkId::getObject)
    ShipObject *lookAtShip(const CreatureObject &player)
    {
        return dynamic_cast<ShipObject *>(player.getLookAtTarget().getObject());
    }
}

const char *const SwgCuiCommandParserShip::CommandNames::info = "info";
const char *const SwgCuiCommandParserShip::CommandNames::destroyComponent = "destroyComponent";
const char *const SwgCuiCommandParserShip::CommandNames::destroyShip = "destroyShip";
const char *const SwgCuiCommandParserShip::CommandNames::chassisSetHp = "chassisSetHp";
const char *const SwgCuiCommandParserShip::CommandNames::componentSetHp = "componentSetHp";
const char *const SwgCuiCommandParserShip::CommandNames::componentSetFlags = "componentSetFlags";
const char *const SwgCuiCommandParserShip::CommandNames::pseudoInstallComponent = "pseudoInstallComponent";
const char *const SwgCuiCommandParserShip::CommandNames::purgeComponent = "purgeComponent";
const char *const SwgCuiCommandParserShip::CommandNames::startShipDestruction = "startShipDestruction";
const char *const SwgCuiCommandParserShip::CommandNames::projectileMe = "projectileMe";
const char *const SwgCuiCommandParserShip::CommandNames::hit = "hit";

const CommandParser::CmdInfo *SwgCuiCommandParserShip::getCommandTable() { return s_commandTable; }

SwgCuiCommandParserShip::SwgCuiCommandParserShip()
: CommandParser("Ship", 0, "...", "Ship commands", nullptr)
{
    createDelegateCommands(s_commandTable);
    addSubCommand(new SwgCuiCommandParserShipWeaponGroup);                                          // the sub parser owns itself through the parent
}

bool SwgCuiCommandParserShip::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *)
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return true;
    if (argv.empty())
        return false;

    // ---- info ----------------------------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::info))
    {
        ShipObject *ship;
        if (argv.size() > 1)
            ship = dynamic_cast<ShipObject *>(NetworkIdManager::getObjectById(NetworkId(narrowArg(argv, 1))));
        else
        {
            ship = lookAtShip(*player);
            if (!ship)
                ship = dynamic_cast<ShipObject *>(ShipObject::getPilotedShip(*player));
        }
        if (!ship)
        {
            result += Unicode::narrowToWide(std::string("(unlocalized) Invalid ship"));
            return true;
        }
        result += Unicode::narrowToWide(std::string("Ship name: "));
        result += ship->getLocalizedName();
        return true;
    }

    // ---- destroyComponent <chassis slot> <severity> -----------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::destroyComponent))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;
        const int chassisSlot = ShipChassisSlotType::getTypeFromName(narrowArg(argv, 1));
        const float severity = floatArg(argv, 2);
        ship->handleComponentDestruction(chassisSlot, severity, true);
        return true;
    }

    // ---- destroyShip <severity> ------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::destroyShip))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;
        const float severity = floatArg(argv, 1);
        ship->handleFinalShipDestruction(severity, nullptr);
        if (ship != ShipObject::getPlayerContainingShip())
            ship->kill();                                                                           // vtable +0x18
        return true;
    }

    // ---- startShipDestruction <severity> -------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::startShipDestruction))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;
        const float severity = floatArg(argv, 1);
        ship->startShipDestructionSequence(severity);
        ship->setShipKillableByDestructionSequence(true);
        return true;
    }

    // ---- chassisSetHp <cur> <max> -----------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::chassisSetHp))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;
        const float cur = floatArg(argv, 1);
        const float max = floatArg(argv, 2);
        ship->clientSetChassisHitPoints(cur, max);
        return true;
    }

    // ---- componentSetHp <slot> <cur> <max> -------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::componentSetHp))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;
        const int chassisSlot = ShipChassisSlotType::getTypeFromName(narrowArg(argv, 1));
        const float cur = floatArg(argv, 2);
        const float max = floatArg(argv, 3);
        ship->clientSetComponentHitPoints(chassisSlot, cur, max);
        return true;
    }

    // ---- componentSetFlags <slot> <flags> -------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::componentSetFlags))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;
        const int chassisSlot = ShipChassisSlotType::getTypeFromName(narrowArg(argv, 1));
        const int flags = intArg(argv, 2);
        ship->clientSetComponentFlags(chassisSlot, flags);
        return true;
    }

    // ---- pseudoInstallComponent <component> <slot> -----------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::pseudoInstallComponent))
    {
        ShipObject *const ship = lookAtShip(*player);
        const std::string componentName = narrowArg(argv, 1);
        const std::string slotName = narrowArg(argv, 2);
        if (!ship)
        {
            result += Unicode::narrowToWide(std::string("no ship"));
            return true;
        }
        const uint32_t componentCrc = Crc::normalizeAndCalculate(componentName.c_str());
        if (!ShipComponentDescriptor::findShipComponentDescriptorByCrc(componentCrc))
        {
            result += Unicode::narrowToWide(std::string("Invalid component name"));
            return true;
        }
        const ShipChassisSlotType::Type slotType = ShipChassisSlotType::getTypeFromName(slotName);
        if (slotType == ShipChassisSlotType::SCST_num_types)
        {
            result += Unicode::narrowToWide(std::string("not a valid slot name"));
            return true;
        }
        if (!ship->clientPseudoInstallComponent(static_cast<int>(slotType), componentCrc))
            result += Unicode::narrowToWide(std::string("Installation Failed... check warnings"));
        else
            result += Unicode::narrowToWide(std::string("Installation Success"));
        return true;
    }

    // ---- purgeComponent <slot> ---------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::purgeComponent))
    {
        ShipObject *const ship = lookAtShip(*player);
        const std::string slotName = narrowArg(argv, 1);
        if (!ship)
        {
            result += Unicode::narrowToWide(std::string("no ship"));
            return true;
        }
        const ShipChassisSlotType::Type slotType = ShipChassisSlotType::getTypeFromName(slotName);
        if (slotType == ShipChassisSlotType::SCST_num_types)
        {
            result += Unicode::narrowToWide(std::string("not a valid slot name"));
            return true;
        }
        if (!ship->isSlotInstalled(static_cast<int>(slotType)))
        {
            result += Unicode::narrowToWide(std::string("That slot is not filled"));
            return true;
        }
        ship->clientPurgeComponent(static_cast<int>(slotType));
        result += Unicode::narrowToWide(std::string("Purge Success"));
        return true;
    }

    // ---- projectileMe [angle] ----------------------------------------------------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::projectileMe))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;

        float angle;
        if (argv.size() > 1)
            angle = floatArg(argv, 1);
        else
            angle = Random::randomReal(0.0f, static_cast<float>(kPi * 2.0));                         // * range * 2^-31 (the range is the 2 pi constant)

        Object *const projectile = ship->getObjectTemplate()->createObject();                       // vtable +0x18 of the object template
        projectile->setTransform_o2w(ship->getTransform_o2w());

        const float projectileTravelDistance = std::max(100.0f, ship->getTangibleExtent().getRadius() * 2.0f);

        // the travel time is projectileTravelDistance meters at 200 m/s
        projectile->move_o(Vector::unitZ * (ship->getCurrentSpeed() * (projectileTravelDistance * 0.005f)));       // 1 / 200
        if (angle != 0.0f)
            projectile->pitch_o(angle);                                                             // the reorthonormalise counter at +0x40, vtable +0x54
        projectile->move_o(Vector::unitZ * -projectileTravelDistance);

        ProjectileManager::createClientProjectile(projectile, 0, 1, 200.0f, 20.0f);
        delete projectile;
        return true;
    }

    // ---- hit <type> <integrity> <previous integrity> [<x> <y> <z>] -----------------------------------------------------------------------------------------------------
    if (isCommand(argv[0], CommandNames::hit))
    {
        ShipObject *const ship = lookAtShip(*player);
        if (!ship)
            return true;

        const int type = intArg(argv, 1);
        const float integrity = floatArg(argv, 2);
        const float previousIntegrity = floatArg(argv, 3);

        Vector up = Vector::unitY;
        if (argv.size() > 4)
        {
            up.x = floatArg(argv, 4);
            if (argv.size() > 5)
            {
                up.y = floatArg(argv, 5);
                if (argv.size() > 6)
                    up.z = floatArg(argv, 6);
            }
        }

        const MessageQueueShipHit message(up, type, integrity, previousIntegrity);
        ShipHitEffectsManagerClient::handleShipHit(*ship, message);
        return true;
    }

    return false;
}
