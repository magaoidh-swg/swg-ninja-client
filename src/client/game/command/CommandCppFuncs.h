// CommandCppFuncs.h -- the client side C++ implementations of commands of the command table (the "cppHook" column of
// datatables/command/command_tables_*.iff): /sit, /stand, /kneel, /prone, /logout, /target, /examine, /follow ... 80 functions.
//
// Every function is `void __cdecl f(Command const &command, NetworkId const &actor, NetworkId const &target, Unicode::String const &params)` (the
// ClientCommandQueue::CommandCppFunc signature; ClientCommandQueue::executeClientCommands calls it after the command was queued).
//
// Implemented here:
//   logout  in combat: the "you_cannot_log_out_while_in_combat" system message; otherwise /sit unless the creature already sits on a chair
//                               (sitClient), then the server command `logoutserver`.  Together with the server command `logout` that the queue sent before the
//                               hook ran this is the observed expansion  logout, sitserver, logoutserver.
//   sitClient  resolves the chair (target id, "@id" parameter, or the look-at target), checks that it is a chair (hardpoint "foot"), that
//                               the creature stands at it and within 2 m, that the creature does not stand in water, and enqueues `sitserver` with the chair
//                               position text as the parameter ("%g,%g,%g,%s": local position and cell id), or without a parameter when there is no chair
//   posture  stand / kneel / prone: only in the io win test mode, sets the server posture of the actor directly
//   clientcommandtest  Warning("client command table test function called")
//   target  sets the look-at target of the player creature
//   follow  a creature target: PlayerCreatureController::setTarget(target) (realAlter then walks the player to it)
//                               a pilot in a ship: PlayerShipController follow (ship controllers are out of scope: logged UNIMPLEMENTED)
//   stopFollow  PlayerCreatureController::setTarget(NULL); a pilot: PlayerShipController (logged UNIMPLEMENTED)
//   logChat (toggles ChatLogManager), macro (ClientMacroManager::executeMacroByUserDefinedName), echo, dumpPausedCommands
// All other functions forward to user interface / singleton consumers (CuiManager, auction, trade, mail, ship components ...) that are not reconstructed: they are
// registered under their original names and addresses and, when run, call the handler bound with setHandler() for their address, or log UNIMPLEMENTED once.
#ifndef SWG_CLIENT_GAME_COMMAND_COMMANDCPPFUNCS_H
#define SWG_CLIENT_GAME_COMMAND_COMMANDCPPFUNCS_H

#include "ClientCommandQueue.h"
#include "NetworkId.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>

class Command;
class CreatureObject;
class Object;
class PlayerObject;

namespace CommandCppFuncs
{
    typedef ClientCommandQueue::CommandCppFunc Func;

    struct Entry
    {
        const char *name;          // the command table function name
        uint32_t originalAddress;  // the original function
        Func function;
    };

    // the 87 registrations in the order of CommandCppFuncs::install
    const Entry *entries();
    int entryCount();
    // the number of distinct functions (80)
    int distinctFunctionCount();

    void install();
    bool isInstalled();

    // binds the implementation of a not reconstructed command function (identified by its original address); returns the previous one
    Func setHandler(uint32_t originalAddress, Func handler);
    Func getHandler(uint32_t originalAddress);

    // The seams of the reconstructed functions.  Every default is the behaviour that needs no neighbouring package or logs UNIMPLEMENTED.
    struct Services
    {
        // Game::getPlayerCreature.  Default: ClientObjectExternals::getPlayer cast to the creature.
        CreatureObject *(*getPlayerCreature)();
        // NetworkIdManager::getObjectById.  Default: ClientObjectExternals::hooks.getObjectById.
        Object *(*getObjectById)(const NetworkId &id);
        // the chair the creature stands at (CreatureObject -> world query with the cell id and the position).  Default: NULL, logs UNIMPLEMENTED.
        Object *(*getChairAtCreature)(CreatureObject *creature);
        // the terrain height and the water height at a world position; false when there is no terrain.  Default: false (no
        // water check), logs UNIMPLEMENTED.
        bool (*getTerrainHeightAndWater)(const Vector &position, float &height, float &water);
        // asked of the collision property: the creature stands on a floor of a building / bridge.  Default: false.
        bool (*isOnFloor)(Object *creature);
        // the PlayerObject remembers the unique id of the chair (+0x600).  Default: PlayerObject::setLastSitOnAttemptUniqueId.
        void (*setPlayerChairUniqueId)(PlayerObject *player, uint32_t uniqueId);
        // CuiSystemMessageManager::sendFakeSystemMessage(text, false) and StringId::localize come from ClientCommandQueue::getHost.
        // Warning(...).  Default: Fatal.h Warning.
        void (*warning)(const char *text);
        // CuiChatRoomManager::sendPrelocalizedChat (for narrow text): a line in the chat window.  Default: logs UNIMPLEMENTED, nothing is shown.
        void (*printToChat)(const Unicode::String &text);
        // the number of paused command chains of the user interface (the call also discards them).  Default: 0, logs UNIMPLEMENTED.
        int (*dumpPausedCommandChains)();
    };
    Services &services();
    void resetServices();

    // the command names of the server commands the expansion enqueues
    const std::string &sitServerCommand();      // "sitServer"
    const std::string &logoutServerCommand();   // "logoutServer"

    // the reconstructed functions (also reachable through the table)
    void __cdecl logout(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl sitClient(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl posture(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl clientCommandTest(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl logChat(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl macro(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl echo(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl dumpPausedCommands(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl targetCommand(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl follow(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl stopFollow(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);

    // the text parameter of `sitserver` for a chair: "<x>,<y>,<z>,<cell id>" with the local position (+0x5c / +0x6c / +0x7c) printed with %g
    Unicode::String chairParameterText(const Object &chair);
    // the object can be sat on (its appearance has the hardpoint "foot")
    bool isChair(const Object &object);
    // the original's atol / atoi: decimal text to a 32 bit integer (white space, sign, digits; wrapping; the first other character ends it)
    int32_t imageAtol(const std::string &text);
    // the object named by an "@<unique id>" parameter (ClientObject::findClientObjectByUniqueId of atol(params.substr(1))); NULL when the
    // parameter does not start with '@' or no client object has that unique id
    Object *objectOfAtParameter(const Unicode::String &params);
}

#endif
