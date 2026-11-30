// CommandHandlers.h -- the client command functions (the "cppHook" column of datatables/command/command_tables_*.iff) that CommandCppFuncs::install registers as
// forwarders (CommandCppFuncs.cpp) and that CommandHandlers*.cpp reconstruct: the radial menu, the toolbar, the command line and the macros run
// them through ClientCommandQueue::executeClientCommands.  The game library cannot link the user interface, so (as CuiChatBindings binds the instant message functions
// and ResourceCommandBindings binds split / survey / getSample) each function is bound with CommandCppFuncs::setHandler under its original address.
//
//
//   examine  CuiActionManager::performAction("examine", the target's id as text, or the parameters when there is no target)
//   pickup  CuiInventoryManager::pickupObject(target)  equip -> equipObject  unequip -> unequipObject
//   drop  CuiInventoryManager::dropObject(target)  destroyObject -> destroyObject(target, false)
//   conversationStart  CuiConversationManager::start(target)  conversationStop -> stop (a tail jump)
//   activate  a waypoint target: setWaypointActive(true), a refusal says "waypoint_in_other_space_zone" (planet "space_...") or "waypoint_on_other_planet"
//                            a mission target: every waypoint of its container is activated, a refusal says "mission_on_other_planet"
//   deactivate  the same without messages; for a mission only the first waypoint of its container is switched off
//   open  CuiInventoryManager::requestItemOpen(object, "", 0, 0, newWindow false, ignoreResult false)  openNewWindow (newWindow true)
//   itemMail  CuiPersistentMessageManager::attachObjectToComposeWindow(object)
//   join / decline  GroupManager::handleInviteResponse: the pending invitation box is dismissed (the argument is not read by the image)
//   addMapLocation  AddMapLocationMessage(planet, id, name, x, y, category, subCategory) sent reliably from the parameters "<planet> <id> <name> <x> <y> <category> <sub>"
//   getMapLocations GetMapLocationsMessage(planet, 0, 0, 0) sent reliably
//   consider  the con text of the target (the look-at target without one) in the chat window; "No valid target for /consider." / "You can't /consider other players."
//   language  /language [abbreviation]: the spoken languages, the current one, or switch (PlayerObject::setSpokenLanguage)
//   friendComment / friendGroup  CommunityManager::addFriend(name, group / comment);  friend / friendList -> showFriendList
//                  ignore / ignoreList -> showIgnoreList (tail jumps)
//   notepad  performAction("notepad", "")  questJournal -> performAction("questJournal", "")
//   sysgroup  the text goes through CuiStringVariablesManager::process (source = actor, target = the look-at target, other = the target id) and is sent as the
//                            server command "serversysgroup"
//   emptyMail  CuiPersistentMessageManager::emptyMail(false)  mailSave -> startWritingEmailsToDisk (tail jump)
//   chatterSpeech  the string "chatter_speech:<params>" is said as spatial chat ("say", the player's mood, private as the chat type says, the spoken language)
//   The CSR / debug commands of the ClientGame administrator switch (ConfigClientGame, [ClientGame] 0fd345d9, default off): setScale, setYaw, hideMe
//   reloadAdminTable, skills, spawn, destroy, editBank, editInventory, editDatapad, examineObjVars
//   renamePlayer, shownetworkids, debugexamine, unload, editBiography, targetPilot.  Most of them hand a "/remote ..." command line
//   to CuiMessageQueueManager::executeCommandByString (convertPlus true).
//
// Helpers of the image = Unicode::narrowToWide = Unicode::wideToNarrow, getCreatureOrPilot, nextStringParm, nextIntParm.
//
// NOT here: the space commands (manageShipComponents, boosterToggle, throttle, matchSpeed, waypointAutopilot, hyperspaceMap
// openCloseWings, componentDetail, zoneMap, weaponGroupAssignment), which SpaceCommandHandlers reconstructs; the commands that are
// bound elsewhere (attack, trade, tradeAccept, auctionUse, split, survey, getSample, the tells) and the functions CommandCppFuncs reconstructs itself.
#ifndef SWG_CLIENT_CUIGAME_HOSTS_COMMANDHANDLERS_H
#define SWG_CLIENT_CUIGAME_HOSTS_COMMANDHANDLERS_H

#include "CommandCppFuncs.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstddef>
#include <cstdint>
#include <string>

class CreatureObject;
class GameNetworkMessage;

namespace CommandHandlers
{
    typedef CommandCppFuncs::Func Func;

    struct Binding
    {
        const char *name;          // the command table function name
        uint32_t originalAddress;  // the original function
        Func function;
    };
    const Binding *bindings();     // every function of this package
    int bindingCount();
    // the administrator / debug commands (CommandHandlersAdmin.cpp), which `bindings()` appends to the gameplay ones
    const Binding *adminBindings();
    int adminBindingCount();

    void install();                // CommandCppFuncs::setHandler for every binding (remembers the handler it replaces)
    void remove();                 // gives the previous handlers back
    bool isInstalled();            // every binding is the handler of its address

    // The seams of this package.  Defaults are the neutral answers of a client without the setting.
    struct Services
    {
        // ConfigClientGame: [ClientGame] 0fd345d9 (the CSR switch).  Default: false (every admin command does nothing).
        bool (*isAdminEnabled)();
        // GameNetwork::send of the map location messages.  Default: GameNetwork::send when GameNetwork is installed, else the message is dropped.
        void (*sendMessage)(const GameNetworkMessage &message, bool reliable);
        // ---- the player's PlayerObject (the language command, chatterSpeech) ----------------------------------------------------------------------------------
        bool (*hasPlayerObject)();                         // Game::getPlayerObject != 0.  Default: Game::getPlayerObject
        bool (*playerSpeaksLanguage)(int languageId);      // PlayerObject::speaksLanguage: the skill mod "<language>_speak" of the player creature is above zero.  Default: false
        bool (*playerComprehendsLanguage)(int languageId); // PlayerObject::comprehendsLanguage.  Default: false
        int (*getPlayerSpokenLanguage)();                  // PlayerObject::getSpokenLanguage.  Default: the language of Game::getPlayerObject, 0 without one
        void (*setPlayerSpokenLanguage)(int languageId);   // PlayerObject::setSpokenLanguage (the "setSpokenLanguage" command).  Default: logs UNIMPLEMENTED
        // CuiSpatialChatManager::sendMessage (target id, chat type, mood, text, private, skip source, language).  Default: CuiSpatialChatManager::sendMessage
        void (*sendSpatialChat)(int64_t targetId, uint32_t chatType, uint32_t mood, const Unicode::String &text, bool isPrivate, bool skipSource, uint32_t language);
    };
    Services &services();
    void resetServices();

    // ---- helpers of the image ------------------------------------------------------------------------------------------------------------------------------------
    // the creature of an object id: the object itself when it is a creature, the pilot of a ship, else null
    CreatureObject *getCreatureOrPilot(const NetworkId &id);
    // the next white space separated token of `params` from `pos` (Unicode::getFirstToken with " \n\r\t"), narrowed; `pos` moves behind it.  An empty string and
    // an untouched `pos` when there is none.
    std::string nextStringParm(const Unicode::String &params, size_t &pos);
    // the next token as an integer (the image's atoi), -1 when there is none
    int nextIntParm(const Unicode::String &params, size_t &pos);

    // ---- the command functions (all `void __cdecl (Command const &, NetworkId const & actor, NetworkId const & target, Unicode::String const & params)`) ------------------------
#define SWG_COMMAND_HANDLER(name, address) \
    void __cdecl name(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);   // address

    SWG_COMMAND_HANDLER(examine, 0x489210)
    SWG_COMMAND_HANDLER(pickup, 0x489580)
    SWG_COMMAND_HANDLER(equip, 0x4895a0)
    SWG_COMMAND_HANDLER(unequip, 0x4895c0)
    SWG_COMMAND_HANDLER(drop, 0x4895e0)
    SWG_COMMAND_HANDLER(conversationStart, 0x489600)
    SWG_COMMAND_HANDLER(conversationStop, 0x489620)
    SWG_COMMAND_HANDLER(activate, 0x489630)
    SWG_COMMAND_HANDLER(deactivate, 0x4898d0)
    SWG_COMMAND_HANDLER(open, 0x489a50)
    SWG_COMMAND_HANDLER(openNewWindow, 0x489b20)
    SWG_COMMAND_HANDLER(itemMail, 0x489bf0)
    SWG_COMMAND_HANDLER(destroyObject, 0x489e00)
    SWG_COMMAND_HANDLER(join, 0x489e20)
    SWG_COMMAND_HANDLER(decline, 0x489e30)
    SWG_COMMAND_HANDLER(addMapLocation, 0x48a3b0)
    SWG_COMMAND_HANDLER(getMapLocations, 0x48a7b0)
    SWG_COMMAND_HANDLER(consider, 0x48acb0)
    SWG_COMMAND_HANDLER(language, 0x48ae20)
    SWG_COMMAND_HANDLER(friendComment, 0x48bdd0)
    SWG_COMMAND_HANDLER(friendGroup, 0x48c080)
    SWG_COMMAND_HANDLER(friendCommand, 0x48c330)
    SWG_COMMAND_HANDLER(friendList, 0x48c340)
    SWG_COMMAND_HANDLER(ignore, 0x48c350)
    SWG_COMMAND_HANDLER(ignoreList, 0x48c360)
    SWG_COMMAND_HANDLER(notepad, 0x48c370)
    SWG_COMMAND_HANDLER(setScale, 0x48c390)
    SWG_COMMAND_HANDLER(setYaw, 0x48c530)
    SWG_COMMAND_HANDLER(hideMe, 0x48c6f0)
    SWG_COMMAND_HANDLER(reloadAdminTable, 0x48c930)
    SWG_COMMAND_HANDLER(skills, 0x48ca10)
    SWG_COMMAND_HANDLER(spawn, 0x48cb40)
    SWG_COMMAND_HANDLER(destroy, 0x48cc50)
    SWG_COMMAND_HANDLER(editBank, 0x48cd80)
    SWG_COMMAND_HANDLER(editInventory, 0x48ce90)
    SWG_COMMAND_HANDLER(editDatapad, 0x48cfa0)
    SWG_COMMAND_HANDLER(examineObjVars, 0x48d0b0)
    SWG_COMMAND_HANDLER(renamePlayer, 0x48d230)
    SWG_COMMAND_HANDLER(shownetworkids, 0x48d400)
    SWG_COMMAND_HANDLER(debugexamine, 0x48d430)
    SWG_COMMAND_HANDLER(unload, 0x48d540)
    SWG_COMMAND_HANDLER(emptyMail, 0x48d670)
    SWG_COMMAND_HANDLER(editBiography, 0x48d680)
    SWG_COMMAND_HANDLER(sysgroup, 0x48d820)
    SWG_COMMAND_HANDLER(mailSave, 0x48db60)
    SWG_COMMAND_HANDLER(targetPilot, 0x48db90)
    SWG_COMMAND_HANDLER(questJournal, 0x48e660)
    SWG_COMMAND_HANDLER(chatterSpeech, 0x48e680)
#undef SWG_COMMAND_HANDLER
}

#endif
