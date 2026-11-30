// SpaceCommandHandlers.h -- the ten SPACE client command functions of CommandCppFuncs::install (the "cppHook" column of datatables/command/command_tables_*_space.iff)
// which CommandCppFuncs.cpp registers as forwarders and which SpaceCommandHandlers.cpp reconstructs.  Like the functions of CommandHandlers each
// one is bound with CommandCppFuncs::setHandler under its original address.
//
//
//   manageShipComponents  the target (else the piloted ship) when it is a ship: CuiActionManager::performAction("manageShipComponents", the id as text); when it is a
//                                  ship control device (object type 0x80a) the same for every ship in its container
//   componentDetail  the piloted ship: performAction("shipComponentDetail", the ship's id)
//   boosterToggle  not piloting: the system message StringId space/space_interaction:booster_pilot_only; no booster installed (slot 7): :no_booster
// in the single player mode the booster component is switched (ShipObject::clientSetComponentActive), else the server command
//                                  "boosterOff" / "boosterOn" is queued (the hash is cached in a function static)
//   throttle  the debug throttle: a parameter sets the throttle position (PlayerShipController, stopping the autopilot), the position is printed to the chat
//                                  as "(debug) Throttle: [%5.2f]"; "(debug) You must be piloting a ship to use the throttle." as a fake system message without a ship
//   matchSpeed  the targeted ship: PlayerShipController::matchSpeed; "(unlocalized) You must have a ship targeted to matchSpeed." in the chat without one
//   waypointAutopilot  the waypoint target on the player's space zone: engageAutopilotToLocation, then the waypoint is activated
//   hyperspaceMap  performAction("hyperspaceMap", "")
//   zoneMap  performAction("spaceZoneMap", params)
//   openCloseWings  the piloted ship with wings: the wings-opened condition (0x4000) is cleared / set in single player mode, else "closeWings" / "openWings" is queued
//   weaponGroupAssignment performAction("weaponGroupAssignment", "")
// Not here: targetPilot (the administrator command, CommandHandlers) and the ship / weapon-group command parsers.
#ifndef SWG_CLIENT_CUIGAME_HOSTS_SPACECOMMANDHANDLERS_H
#define SWG_CLIENT_CUIGAME_HOSTS_SPACECOMMANDHANDLERS_H

#include "CommandCppFuncs.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>

class Command;
class CreatureObject;
class Object;
class ShipObject;

namespace SpaceCommandHandlers
{
    typedef CommandCppFuncs::Func Func;

    struct Binding
    {
        const char *name;          // the command table function name
        uint32_t originalAddress;  // the original function
        Func function;
    };
    const Binding *bindings();
    int bindingCount();            // 10

    void install();                // CommandCppFuncs::setHandler for every binding (remembers the handler it replaces)
    void remove();                 // gives the previous handlers back
    bool isInstalled();

    // The seams of this package; the defaults are the reconstructed classes.
    struct Services
    {
        // Game::getPlayerCreature.  Default: Game::getPlayerCreature.
        CreatureObject *(*getPlayerCreature)();
        // Game::getPlayerPilotedShip (the ship the player creature pilots).  Default: ShipObject::getPlayerPilotedShip.
        ShipObject *(*getPlayerPilotedShip)();
        // CreatureObject::getPilotedShip as a ShipObject.  Default: the creature's piloted ship.
        ShipObject *(*getPilotedShip)(CreatureObject &creature);
        // NetworkIdManager::getObjectById.  Default: NetworkIdManager::getObjectById.
        Object *(*getObjectById)(const NetworkId &id);
        // Game's single player flag.  Default: Game::getSinglePlayer.
        bool (*getSinglePlayer)();
        // CuiActionManager::performAction.  Default: CuiActionManager::performAction.
        bool (*performAction)(const std::string &action, const Unicode::String &params);
        // ClientCommandQueue::enqueueCommand (hash, target, params).  Default: ClientCommandQueue::enqueueCommand.
        uint32_t (*enqueueCommand)(uint32_t commandHash, const NetworkId &target, const Unicode::String &params);
        // CuiSystemMessageManager::sendFakeSystemMessage (text, false).  Default: CuiSystemMessageManager::sendFakeSystemMessage.
        void (*sendFakeSystemMessage)(const Unicode::String &text);
        // CuiChatRoomManager::sendPrelocalizedChat: a line in the chat window.  Default: CommandCppFuncs::services.printToChat.
        void (*printToChat)(const Unicode::String &text);
        // ClientWaypointObject lookups: the planet name of a waypoint and Game's non instance scene id.  Default: the objects' own.
        const std::string &(*getNonInstanceSceneId)();
    };
    Services &services();
    void resetServices();

    // the command hashes the single player branch does not need (Crc::normalizeAndCalculate of "boosterOn" / "boosterOff" / "openWings" / "closeWings")
    uint32_t commandHashBoosterOn();
    uint32_t commandHashBoosterOff();
    uint32_t commandHashOpenWings();
    uint32_t commandHashCloseWings();

#define SWG_SPACE_COMMAND(name, address) \
    void __cdecl name(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);   // address

    SWG_SPACE_COMMAND(manageShipComponents, 0x48dbf0)
    SWG_SPACE_COMMAND(componentDetail, 0x48de40)
    SWG_SPACE_COMMAND(boosterToggle, 0x48df20)
    SWG_SPACE_COMMAND(throttle, 0x48e0e0)
    SWG_SPACE_COMMAND(matchSpeed, 0x48e220)
    SWG_SPACE_COMMAND(waypointAutopilot, 0x48e350)
    SWG_SPACE_COMMAND(hyperspaceMap, 0x48e500)
    SWG_SPACE_COMMAND(zoneMap, 0x48e520)
    SWG_SPACE_COMMAND(openCloseWings, 0x48e540)
    SWG_SPACE_COMMAND(weaponGroupAssignment, 0x48e640)
#undef SWG_SPACE_COMMAND
}

#endif
