// SpaceCommandHandlers.cpp -- see SpaceCommandHandlers.h.
#include "SpaceCommandHandlers.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "Crc.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"
#include "GameObjectTypes.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerShipController.h"
#include "ShipChassisSlotType.h"
#include "ShipObject.h"
#include "SharedStringIds.h"
#include "StringId.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

namespace
{
    const char *const cs_actionManageShipComponents = "manageShipComponents";
    const char *const cs_actionShipComponentDetail = "shipComponentDetail";
    const char *const cs_actionHyperspaceMap = "hyperspaceMap";
    const char *const cs_actionSpaceZoneMap = "spaceZoneMap";
    const char *const cs_actionWeaponGroupAssignment = "weaponGroupAssignment";

    SpaceCommandHandlers::Services makeDefaults();
    SpaceCommandHandlers::Services &storage()
    {
        static SpaceCommandHandlers::Services s_services = makeDefaults();
        return s_services;
    }

    CreatureObject *defaultGetPlayerCreature() { return Game::getPlayerCreature(); }
    ShipObject *defaultGetPlayerPilotedShip() { return ShipObject::getPlayerPilotedShip(); }
    ShipObject *defaultGetPilotedShip(CreatureObject &creature) { return ShipObject::getPilotedShip(creature); }
    Object *defaultGetObjectById(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
    bool defaultGetSinglePlayer() { return Game::getSinglePlayer(); }
    bool defaultPerformAction(const std::string &action, const Unicode::String &params) { return CuiActionManager::performAction(action, params); }
    uint32_t defaultEnqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params) { return ClientCommandQueue::enqueueCommand(hash, target, params); }
    void defaultSendFakeSystemMessage(const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); }
    void defaultPrintToChat(const Unicode::String &text) { CommandCppFuncs::services().printToChat(text); }
    const std::string &defaultGetNonInstanceSceneId() { return Game::getNonInstanceSceneId(); }

    SpaceCommandHandlers::Services makeDefaults()
    {
        SpaceCommandHandlers::Services s;
        s.getPlayerCreature = &defaultGetPlayerCreature;
        s.getPlayerPilotedShip = &defaultGetPlayerPilotedShip;
        s.getPilotedShip = &defaultGetPilotedShip;
        s.getObjectById = &defaultGetObjectById;
        s.getSinglePlayer = &defaultGetSinglePlayer;
        s.performAction = &defaultPerformAction;
        s.enqueueCommand = &defaultEnqueueCommand;
        s.sendFakeSystemMessage = &defaultSendFakeSystemMessage;
        s.printToChat = &defaultPrintToChat;
        s.getNonInstanceSceneId = &defaultGetNonInstanceSceneId;
        return s;
    }

    SpaceCommandHandlers::Services &currentServices() { return storage(); }

    // the command hashes are cached in function statics of the image (the flag byte at says which are done)
    uint32_t hashOf(const char *name) { return Crc::normalizeAndCalculate(name); }

    Unicode::String toWide(const std::string &s) { return Unicode::narrowToWide(s); }
}

SpaceCommandHandlers::Services &SpaceCommandHandlers::services() { return storage(); }
void SpaceCommandHandlers::resetServices() { storage() = makeDefaults(); }

uint32_t SpaceCommandHandlers::commandHashBoosterOn() { static const uint32_t h = hashOf("boosterOn"); return h; }
uint32_t SpaceCommandHandlers::commandHashBoosterOff() { static const uint32_t h = hashOf("boosterOff"); return h; }
uint32_t SpaceCommandHandlers::commandHashOpenWings() { static const uint32_t h = hashOf("openWings"); return h; }
uint32_t SpaceCommandHandlers::commandHashCloseWings() { static const uint32_t h = hashOf("closeWings"); return h; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------- the ship windows
void __cdecl SpaceCommandHandlers::manageShipComponents(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
{
    Services &s = currentServices();
    NetworkId localTarget(target);                                                                       // copy
    if (localTarget == NetworkId::cms_invalid)                                                           // both halves zero
    {
        if (ShipObject *const piloted = s.getPlayerPilotedShip())
            localTarget = piloted->getNetworkId();
    }
    Object *const object = s.getObjectById(localTarget);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    if (!clientObject)
        return;
    if (clientObject->asShipObject())                                                                    // the target is a ship
    {
        s.performAction(cs_actionManageShipComponents, toWide(localTarget.getValueString()));
        return;
    }
    // not a ship: the ship control device (object type 0x80a) holds the ships; every ship in it gets its component window
    if (clientObject->getGameObjectType() == GameObjectTypes::GOT_data_ship_control_device)               // the game object type == 0x80a
    {
        const Container *const container = ContainerInterface::getContainer(*clientObject);
        if (!container)
            return;
        for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
        {
            const CachedNetworkId item(*i);
            Object *const containedObject = item.getObject();
            ClientObject *const containedClient = containedObject ? containedObject->asClientObject() : nullptr;
            ShipObject *const containedShip = containedClient ? containedClient->asShipObject() : nullptr;
            if (containedShip)
                s.performAction(cs_actionManageShipComponents, toWide(containedShip->getNetworkId().getValueString()));
        }
    }
}

void __cdecl SpaceCommandHandlers::componentDetail(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
{
    ShipObject *const ship = currentServices().getPlayerPilotedShip();                                   // the original does not check the result's type
    if (!ship)
        return;
    currentServices().performAction(cs_actionShipComponentDetail, toWide(ship->getNetworkId().getValueString()));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------- flight commands
void __cdecl SpaceCommandHandlers::boosterToggle(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
{
    Services &s = currentServices();
    ShipObject *const ship = s.getPlayerPilotedShip();
    if (!ship)
    {
        s.sendFakeSystemMessage(StringId(SharedStringIds::booster_pilot_only.table, SharedStringIds::booster_pilot_only.name).localize());     // StringId
        return;
    }
    if (!ship->isSlotInstalled(ShipChassisSlotType::SCST_booster))
    {
        s.sendFakeSystemMessage(StringId(SharedStringIds::no_booster.table, SharedStringIds::no_booster.name).localize());                       // StringId
        return;
    }
    const bool boosterActive = ship->isBoosterActive();
    if (s.getSinglePlayer())
    {
        ship->clientSetComponentActive(ShipChassisSlotType::SCST_booster, !boosterActive);
        return;
    }
    s.enqueueCommand(boosterActive ? commandHashBoosterOff() : commandHashBoosterOn(), NetworkId::cms_invalid, Unicode::String());
}

void __cdecl SpaceCommandHandlers::throttle(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
{
    Services &s = currentServices();
    CreatureObject *const player = s.getPlayerCreature();
    if (!player)
        return;
    ShipObject *const ship = s.getPilotedShip(*player);
    if (!ship)
    {
        s.sendFakeSystemMessage(toWide("(debug) You must be piloting a ship to use the throttle."));
        return;
    }
    PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(ship->getController());   // on ship + 0x2c
    if (!controller)
        return;
    if (!params.empty())                                                                                 // *params.begin != *params.end
    {
        const float position = static_cast<float>(std::atof(Unicode::wideToNarrow(params).c_str()));
        controller->setThrottlePosition(position, true);
    }
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "(debug) Throttle: [%5.2f]", static_cast<double>(controller->getThrottlePosition()));
    buffer[sizeof(buffer) - 1] = 0;
    s.printToChat(toWide(buffer));
}

void __cdecl SpaceCommandHandlers::matchSpeed(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
{
    Services &s = currentServices();
    CreatureObject *const player = s.getPlayerCreature();
    if (!player)
        return;
    ShipObject *const ship = s.getPilotedShip(*player);
    if (!ship)
    {
        s.sendFakeSystemMessage(toWide("(debug) You must be piloting a ship to use the throttle."));     // the message of the throttle command
        return;
    }
    PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(ship->getController());
    if (!controller)
        return;
    Object *const object = s.getObjectById(target);
    ShipObject *const targetShip = dynamic_cast<ShipObject *>(object);                                   // Object -> ShipObject
    if (!targetShip)
    {
        s.printToChat(toWide("(unlocalized) You must have a ship targeted to matchSpeed."));
        return;
    }
    controller->matchSpeed(*targetShip);
}

void __cdecl SpaceCommandHandlers::waypointAutopilot(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
{
    Services &s = currentServices();
    ShipObject *const ship = s.getPlayerPilotedShip();
    if (!ship)
    {
        s.sendFakeSystemMessage(toWide("(debug) You must be piloting a ship to use the autopilot."));
        return;
    }
    PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(ship->getController());
    if (!controller)
        return;
    ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(s.getObjectById(target));
    if (!waypoint)
        return;
    if (waypoint->getPlanetName() != s.getNonInstanceSceneId())
    {
        s.sendFakeSystemMessage(toWide("(debug) You cannot autopilot to a different space zone."));
        return;
    }
    controller->engageAutopilotToLocation(waypoint->getLocation());
    waypoint->setWaypointActive(true);
}

void __cdecl SpaceCommandHandlers::openCloseWings(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
{
    Services &s = currentServices();
    CreatureObject *const player = s.getPlayerCreature();
    if (!player)
        return;
    ShipObject *const ship = s.getPilotedShip(*player);
    if (!ship || !ship->hasWings())
        return;
    const bool singlePlayer = s.getSinglePlayer();
    if (ship->hasCondition(ShipObject::C_wingsOpened))                                                   // ship + 0x38c >> 14 & 1
    {
        if (singlePlayer)
            ship->clearCondition(ShipObject::C_wingsOpened);
        else
            s.enqueueCommand(commandHashCloseWings(), NetworkId::cms_invalid, Unicode::String());
    }
    else
    {
        if (singlePlayer)
            ship->setCondition(ShipObject::C_wingsOpened);
        else
            s.enqueueCommand(commandHashOpenWings(), NetworkId::cms_invalid, Unicode::String());         // "openWings"
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------- the windows
void __cdecl SpaceCommandHandlers::hyperspaceMap(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
{
    currentServices().performAction(cs_actionHyperspaceMap, Unicode::String());
}

void __cdecl SpaceCommandHandlers::zoneMap(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
{
    currentServices().performAction(cs_actionSpaceZoneMap, params);
}

void __cdecl SpaceCommandHandlers::weaponGroupAssignment(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
{
    currentServices().performAction(cs_actionWeaponGroupAssignment, Unicode::String());
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------- binding
namespace
{
    const SpaceCommandHandlers::Binding kBindings[] = {
        { "manageShipComponents", 0x0048dbf0, &SpaceCommandHandlers::manageShipComponents },
        { "componentDetail", 0x0048de40, &SpaceCommandHandlers::componentDetail },
        { "boosterToggle", 0x0048df20, &SpaceCommandHandlers::boosterToggle },
        { "throttle", 0x0048e0e0, &SpaceCommandHandlers::throttle },
        { "matchSpeed", 0x0048e220, &SpaceCommandHandlers::matchSpeed },
        { "waypointAutopilot", 0x0048e350, &SpaceCommandHandlers::waypointAutopilot },
        { "hyperspaceMap", 0x0048e500, &SpaceCommandHandlers::hyperspaceMap },
        { "zoneMap", 0x0048e520, &SpaceCommandHandlers::zoneMap },
        { "openCloseWings", 0x0048e540, &SpaceCommandHandlers::openCloseWings },
        { "weaponGroupAssignment", 0x0048e640, &SpaceCommandHandlers::weaponGroupAssignment },
    };
    const int kBindingCount = static_cast<int>(sizeof(kBindings) / sizeof(kBindings[0]));
    bool s_installed = false;
    SpaceCommandHandlers::Func s_previous[sizeof(kBindings) / sizeof(kBindings[0])];
}

const SpaceCommandHandlers::Binding *SpaceCommandHandlers::bindings() { return kBindings; }
int SpaceCommandHandlers::bindingCount() { return kBindingCount; }

void SpaceCommandHandlers::install()
{
    if (s_installed)
        return;
    for (int i = 0; i < kBindingCount; ++i)
        s_previous[i] = CommandCppFuncs::setHandler(kBindings[i].originalAddress, kBindings[i].function);
    s_installed = true;
}

void SpaceCommandHandlers::remove()
{
    if (!s_installed)
        return;
    for (int i = kBindingCount - 1; i >= 0; --i)
        CommandCppFuncs::setHandler(kBindings[i].originalAddress, s_previous[i]);
    s_installed = false;
}

bool SpaceCommandHandlers::isInstalled() { return s_installed; }
