// CommandHandlers.cpp -- see CommandHandlers.h.
// The administrator / debug commands are in CommandHandlersAdmin.cpp.
#include "CommandHandlers.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientMissionObject.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientTextManager.h"
#include "ClientWaypointObject.h"
#include "Colors.h"
#include "CommandCppFuncs.h"
#include "CommunityManager.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "Crc.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiCombatManager.h"
#include "CuiConversationManager.h"
#include "CuiInventoryManager.h"
#include "CuiPersistentMessageManager.h"
#include "CuiSpatialChatManager.h"
#include "CuiStringIdsCommunity.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "GameLanguageManager.h"
#include "Game.h"
#include "ObjectExternals.h"
#include "GameNetwork.h"
#include "GroupInviteManager.h"
#include "MapLocationMessages.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlanetMapManager.h"
#include "PlayerObject.h"
#include "SharedStringIds.h"
#include "ShipObject.h"
#include "SpatialChatManager.h"
#include "StringId.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <string>
#include <vector>

namespace
{
    // the static std::string ids of the actions the command functions perform (initialisers)
    const char *const cs_examine = "examine";
    const char *const cs_notepad = "notepad";
    const char *const cs_questJournal = "questJournal";

    // the StringIds of table "game_language" the language command localizes (static initialisers)
    namespace GameLanguageIds
    {
        const StringId &spoken_languages() { static const StringId id("game_language", "spoken_languages"); return id; }
        const StringId &speak() { static const StringId id("game_language", "speak"); return id; }
        const StringId &comprehend() { static const StringId id("game_language", "comprehend"); return id; }
        const StringId &fluent_one() { static const StringId id("game_language", "fluent_one"); return id; }
        const StringId &fluent_many() { static const StringId id("game_language", "fluent_many"); return id; }
        const StringId &prose_speak() { static const StringId id("game_language", "prose_speak"); return id; }
        const StringId &prose_comprehend() { static const StringId id("game_language", "prose_comprehend"); return id; }
        const StringId &language_current() { static const StringId id("game_language", "language_current"); return id; }
        const StringId &not_fluent_in_language() { static const StringId id("game_language", "not_fluent_in_language"); return id; }
        const StringId &not_spoken_language() { static const StringId id("game_language", "not_spoken_language"); return id; }
        const StringId &usage() { static const StringId id("game_language", "usage"); return id; }
    }

    // CuiChatRoomManager::sendPrelocalizedChat (the line goes to the chat window through the command functions' printToChat seam), and for narrow text
    void printToChat(const Unicode::String &text) { CommandCppFuncs::services().printToChat(text); }
    void printToChat(const char *text) { CommandCppFuncs::services().printToChat(Unicode::narrowToWide(text)); }

    // CuiSystemMessageManager::sendFakeSystemMessage(StringId::localize(id), false)
    void sendSystemMessage(const SharedStringIds::Id &id) { CuiSystemMessageManager::sendFakeSystemMessage(StringId(id.table, id.name).localize(), false); }

    ClientObject *clientObjectOf(const NetworkId &id)
    {
        return dynamic_cast<ClientObject *>(NetworkIdManager::getObjectById(id));   // __RTDynamicCast(Object -> ClientObject)
    }

    // the CRT strncmp
    bool startsWithSpace(const std::string &planet) { return std::strncmp("space_", planet.c_str(), 6) == 0; }   // "space_"
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
namespace CommandHandlers
{
    namespace
    {
        bool defaultIsAdminEnabled() { return false; }          // ConfigClientGame [ClientGame] 0fd345d9 default 0
        void defaultSendMessage(const GameNetworkMessage &message, bool reliable)
        {
            if (GameNetwork::isInstalled())
                GameNetwork::send(message, reliable);
        }
        bool defaultHasPlayerObject() { return Game::getPlayerObject() != nullptr; }
        bool defaultNoLanguage(int) { return false; }
        int defaultGetPlayerSpokenLanguage()
        {
            const PlayerObject *const player = Game::getPlayerObject();
            return player ? player->getLanguage() : 0;
        }
        void defaultSetPlayerSpokenLanguage(int)
        {
            ObjectExternals::unimplemented("CommandHandlers::language: PlayerObject::setSpokenLanguage is not bound: the spoken language is not changed");
        }
        void defaultSendSpatialChat(int64_t targetId, uint32_t chatType, uint32_t mood, const Unicode::String &text, bool isPrivate, bool skipSource, uint32_t language)
        {
            CuiSpatialChatManager::sendMessage(targetId, chatType, mood, text, isPrivate, skipSource, language);
        }
        Services makeDefaults()
        {
            Services s;
            s.isAdminEnabled = &defaultIsAdminEnabled;
            s.sendMessage = &defaultSendMessage;
            s.hasPlayerObject = &defaultHasPlayerObject;
            s.playerSpeaksLanguage = &defaultNoLanguage;
            s.playerComprehendsLanguage = &defaultNoLanguage;
            s.getPlayerSpokenLanguage = &defaultGetPlayerSpokenLanguage;
            s.setPlayerSpokenLanguage = &defaultSetPlayerSpokenLanguage;
            s.sendSpatialChat = &defaultSendSpatialChat;
            return s;
        }
        Services &storage()
        {
            static Services s_services = makeDefaults();
            return s_services;
        }
    }

    Services &services() { return storage(); }
    void resetServices() { storage() = makeDefaults(); }

    // ---- helpers -------------------------------------------------------------------------------------------------------------------------------------------
    CreatureObject *getCreatureOrPilot(const NetworkId &id)
    {
        Object *const object = NetworkIdManager::getObjectById(id);
        if (!object)
            return nullptr;
        ClientObject *const client = object->asClientObject();                   // Object vtable +0x40
        if (!client)
            return nullptr;
        if (CreatureObject *const creature = client->asCreatureObject())         // ClientObject vtable +0x5c
            return creature;
        if (ShipObject *const ship = client->asShipObject())                      // ClientObject vtable +0x74
            return const_cast<CreatureObject *>(ship->getPilot());
        return nullptr;
    }

    std::string nextStringParm(const Unicode::String &params, size_t &pos)
    {
        size_t endpos = 0;
        Unicode::String token;
        static const Unicode::String separators = Unicode::narrowToWide(" \n\r\t");   // L" \n\r\t"
        if (!Unicode::getFirstToken(params, pos, endpos, token, separators.c_str()))
            return std::string();
        pos = endpos;
        return Unicode::wideToNarrow(token);
    }

    int nextIntParm(const Unicode::String &params, size_t &pos)
    {
        const std::string text = nextStringParm(params, pos);
        if (text.empty())
            return -1;
        return CommandCppFuncs::imageAtol(text);                                 // atoi = atol
    }

    // ---- examine / notepad / questJournal: the user interface actions --------------------------------------------------------------------------------------------
    void __cdecl examine(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &params)
    {
        if (target.getValue() != 0)
            CuiActionManager::performAction(cs_examine, Unicode::narrowToWide(target.getValueString()));
        else
            CuiActionManager::performAction(cs_examine, params);
    }

    void __cdecl notepad(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        CuiActionManager::performAction(cs_notepad, Unicode::String());
    }

    void __cdecl questJournal(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        CuiActionManager::performAction(cs_questJournal, Unicode::String());
    }

    // ---- items ---------------------------------------------------------------------------------------------------------------------------------------------------
    void __cdecl pickup(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &) { CuiInventoryManager::pickupObject(target); }
    void __cdecl equip(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &) { CuiInventoryManager::equipObject(target); }
    void __cdecl unequip(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &) { CuiInventoryManager::unequipObject(target); }
    void __cdecl drop(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &) { CuiInventoryManager::dropObject(target); }
    void __cdecl destroyObject(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &) { CuiInventoryManager::destroyObject(target, false); }

    // the object, a ClientObject, opened in the same window; the slot name is the empty string
    void __cdecl open(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (ClientObject *const object = clientObjectOf(target))
            CuiInventoryManager::requestItemOpen(*object, std::string(), 0, 0, false, false);
    }

    void __cdecl openNewWindow(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (ClientObject *const object = clientObjectOf(target))
            CuiInventoryManager::requestItemOpen(*object, std::string(), 0, 0, true, false);
    }

    void __cdecl itemMail(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (ClientObject *const object = clientObjectOf(target))
            CuiPersistentMessageManager::attachObjectToComposeWindow(*object);
    }

    // ---- conversation --------------------------------------------------------------------------------------------------------------------------------------------
    void __cdecl conversationStart(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &) { CuiConversationManager::start(target); }
    void __cdecl conversationStop(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { CuiConversationManager::stop(); }

    // ---- waypoints -----------------------------------------------------------------------------------------------------------------------------------------------
    void __cdecl activate(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(target)))
        {
            if (!waypoint->setWaypointActive(true))
            {
                if (startsWithSpace(waypoint->getPlanetName()))                        // strncmp("space_", planet, 6)
                    sendSystemMessage(SharedStringIds::waypoint_in_other_space_zone);
                else
                    sendSystemMessage(SharedStringIds::waypoint_on_other_planet);
            }
            return;
        }
        ClientMissionObject *const mission = dynamic_cast<ClientMissionObject *>(NetworkIdManager::getObjectById(target));
        if (!mission)
            return;
        Container *const container = ContainerInterface::getContainer(static_cast<Object &>(*mission));
        if (!container)
            return;
        for (ContainerIterator i = container->begin(); i != container->end(); ++i)
        {
            ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>((*i).getObject());
            if (waypoint && !waypoint->setWaypointActive(true))
                sendSystemMessage(SharedStringIds::mission_on_other_planet);
        }
    }

    void __cdecl deactivate(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(target)))
        {
            waypoint->setWaypointActive(false);
            return;
        }
        ClientMissionObject *const mission = dynamic_cast<ClientMissionObject *>(NetworkIdManager::getObjectById(target));
        if (!mission)
            return;
        Container *const container = ContainerInterface::getContainer(static_cast<Object &>(*mission));
        if (!container)
            return;
        for (ContainerIterator i = container->begin(); i != container->end(); ++i)
        {
            if (ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>((*i).getObject()))
            {
                waypoint->setWaypointActive(false);
                break;                                                                  // only the first waypoint of the mission
            }
        }
    }

    // ---- groups --------------------------------------------------------------------------------------------------------------------------------------------------
    // push 1 / push 0; call (GroupManager::handleInviteResponse)
    void __cdecl join(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { GroupInviteManager::handleInviteResponse(true); }
    void __cdecl decline(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { GroupInviteManager::handleInviteResponse(false); }

    // ---- planet map locations ------------------------------------------------------------------------------------------------------------------------------------
    // "<planet> <location id> <name> <x> <y> <category> <subCategory>"
    void __cdecl addMapLocation(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        size_t pos = 0;
        const std::string planetName = nextStringParm(params, pos);
        const NetworkId locationId(nextStringParm(params, pos));
        const std::string locationName = nextStringParm(params, pos);
        const float x = static_cast<float>(nextIntParm(params, pos));                     // fild / fstp
        const float y = static_cast<float>(nextIntParm(params, pos));
        const uint8_t category = PlanetMapManager::findCategory(nextStringParm(params, pos));
        const uint8_t subCategory = PlanetMapManager::findCategory(nextStringParm(params, pos));
        const AddMapLocationMessage message(planetName, locationId.getValue(), Unicode::narrowToWide(locationName), x, y, category, subCategory);
        services().sendMessage(message, true);
    }

    void __cdecl getMapLocations(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        size_t pos = 0;
        const std::string planetName = nextStringParm(params, pos);
        const GetMapLocationsMessage message(planetName, 0, 0, 0);
        services().sendMessage(message, true);
    }

    // ---- consider ------------------------------------------------------------------------------------------------------------------------------------------------
    void __cdecl consider(const Command &, const NetworkId &actor, const NetworkId &target, const Unicode::String &)
    {
        CreatureObject *const player = CommandCppFuncs::services().getPlayerCreature();     // Game::getPlayerCreature
        if (!player)
            return;
        if (player->getNetworkId() != actor)
            return;
        Object *const object = target.getValue() == 0 ? player->getLookAtTarget().getObject()
                                                      : NetworkIdManager::getObjectById(target);
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(object);
        if (!creature || creature->isDead())
        {
            printToChat("No valid target for /consider.");
            return;
        }
        if (!creature->isPlayerOrAttackerFlagged() || creature == ClientObjectExternals::hooks().getPlayer())        // Game::getPlayer
        {
            Unicode::String text;
            CuiCombatManager::getConText(creature, text);
            printToChat(text);
        }
        else
            printToChat("You can't /consider other players.");
    }

    // ---- /language -----------------------------------------------------------------------------------------------------------------------------------------------
    void __cdecl language(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        Unicode::UnicodeStringVector argv;
        Unicode::String result;
        Unicode::tokenize(params, argv);
        const Services &host = services();
        const bool player = host.hasPlayerObject();                                         // Game::getPlayerObject

        if (argv.empty())
        {
            result += GameLanguageIds::spoken_languages().localize();
            result += static_cast<Unicode::unicode_char_t>('\n');

            std::vector<std::string> languages;
            GameLanguageManager::getLanguages(languages);
            int speakCount = 0;
            int comprehendCount = 0;
            if (player && !languages.empty())
            {
                for (std::vector<std::string>::const_iterator it = languages.begin(); it != languages.end(); ++it)
                {
                    const int id = GameLanguageManager::getLanguageId(*it);
                    const bool speaks = host.playerSpeaksLanguage(id);
                    const bool comprehends = host.playerComprehendsLanguage(id);
                    if (!speaks && !comprehends)
                        continue;
                    result += Unicode::narrowToWide(*it);
                    if (speaks)
                    {
                        result += static_cast<Unicode::unicode_char_t>(' ');
                        result += ClientTextManager::getColorCode(PackedRgb::solidYellow);
                        result += Unicode::narrowToWide("[");
                        result += ClientTextManager::getColorCode(PackedRgb::solidGreen);
                        result += GameLanguageIds::speak().localize();
                        result += ClientTextManager::getColorCode(PackedRgb::solidYellow);
                        result += Unicode::narrowToWide("]");
                        ++speakCount;
                    }
                    if (comprehends)
                    {
                        result += static_cast<Unicode::unicode_char_t>(' ');
                        result += ClientTextManager::getColorCode(PackedRgb::solidYellow);
                        result += Unicode::narrowToWide("[");
                        result += ClientTextManager::getColorCode(PackedRgb::solidGreen);
                        result += GameLanguageIds::comprehend().localize();
                        result += ClientTextManager::getColorCode(PackedRgb::solidYellow);
                        result += Unicode::narrowToWide("]");
                        ++comprehendCount;
                    }
                    result += Unicode::narrowToWide("\\#.\n");
                }

                if (speakCount == comprehendCount)
                {
                    if (speakCount == 1)
                        result += GameLanguageIds::fluent_one().localize();
                    else if (speakCount > 1)
                    {
                        CuiStringVariablesData data;
                        data.digit_i = speakCount;
                        Unicode::String many;
                        CuiStringVariablesManager::process(GameLanguageIds::fluent_many(), data, many);
                        result += many;
                    }
                }
                else
                {
                    CuiStringVariablesData data;
                    data.digit_i = speakCount;
                    Unicode::String proseSpeak;
                    CuiStringVariablesManager::process(GameLanguageIds::prose_speak(), data, proseSpeak);
                    data.digit_i = comprehendCount;
                    Unicode::String proseComprehend;
                    CuiStringVariablesManager::process(GameLanguageIds::prose_comprehend(), data, proseComprehend);
                    result += proseSpeak;
                    result += static_cast<Unicode::unicode_char_t>(' ');
                    result += proseComprehend;
                }
            }
            result += static_cast<Unicode::unicode_char_t>('\n');

            if (player)
            {
                Unicode::String localizedName;
                GameLanguageManager::getLocalizedLanguageName(host.getPlayerSpokenLanguage(), localizedName);
                CuiStringVariablesData data;
                data.targetName = localizedName;
                Unicode::String current;
                CuiStringVariablesManager::process(GameLanguageIds::language_current(), data, current);
                result += current;
            }
        }
        else if (argv.size() == 1)
        {
            uint32_t languageId = 0;
            if (!GameLanguageManager::isLanguageAbbreviationValid(argv[0], languageId))
            {
                CuiStringVariablesData data;
                data.targetName = argv[0];
                Unicode::String notSpoken;
                CuiStringVariablesManager::process(GameLanguageIds::not_spoken_language(), data, notSpoken);
                result += notSpoken;
            }
            else
            {
                std::string languageName;
                GameLanguageManager::getLanguageName(static_cast<int>(languageId), languageName);
                if (!player || !host.playerSpeaksLanguage(GameLanguageManager::getLanguageId(languageName)))
                {
                    Unicode::String localizedName;
                    GameLanguageManager::getLocalizedLanguageName(languageName, localizedName);
                    CuiStringVariablesData data;
                    data.targetName = localizedName;
                    Unicode::String notFluent;
                    CuiStringVariablesManager::process(GameLanguageIds::not_fluent_in_language(), data, notFluent);
                    result += notFluent;
                }
                else if (!languageName.empty())
                {
                    const int id = GameLanguageManager::getLanguageId(languageName);
                    if (id == host.getPlayerSpokenLanguage())
                    {
                        // no change of language: the current one is repeated
                        Unicode::String localizedName;
                        GameLanguageManager::getLocalizedLanguageName(host.getPlayerSpokenLanguage(), localizedName);
                        CuiStringVariablesData data;
                        data.targetName = localizedName;
                        Unicode::String current;
                        CuiStringVariablesManager::process(GameLanguageIds::language_current(), data, current);
                        result += current;
                    }
                    else
                        host.setPlayerSpokenLanguage(id);
                }
            }
        }
        else
            result += GameLanguageIds::usage().localize();

        if (!result.empty())
            printToChat(result);
    }

    // ---- friends and ignores -------------------------------------------------------------------------------------------------------------------------------------
    // friendComment <name> <comment>
    void __cdecl friendComment(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        Unicode::String result;
        Unicode::UnicodeStringVector argv;
        Unicode::tokenize(params, argv);
        if (argv.size() < 2)
            result = CuiStringIdsCommunity::friend_comment_usage().localize();
        else
        {
            const Unicode::String &name = argv[0];
            if (CommunityManager::isFriend(name))
            {
                const Unicode::String comment = params.substr(name.size() + 1);                    // params, size + 1, npos
                if (!comment.empty())
                {
                    CommunityManager::addFriend(name, Unicode::String(), comment, true);
                    CuiStringVariablesData data;
                    data.sourceName = name;
                    CuiStringVariablesManager::process(CuiStringIdsCommunity::friend_comment_success(), data, result);
                }
            }
            else
            {
                CuiStringVariablesData data;
                data.sourceName = name;
                Unicode::String invalid;
                CuiStringVariablesManager::process(CuiStringIdsCommunity::friend_invalid(), data, invalid);
                result += invalid;
            }
        }
        if (!result.empty())
            printToChat(result);
    }

    // friendGroup <name> <group>
    void __cdecl friendGroup(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        Unicode::String result;
        Unicode::UnicodeStringVector argv;
        Unicode::tokenize(params, argv);
        if (argv.size() < 2)
            result = CuiStringIdsCommunity::friend_group_usage().localize();
        else
        {
            const Unicode::String &name = argv[0];
            if (CommunityManager::isFriend(name))
            {
                const Unicode::String group = params.substr(name.size() + 1);
                if (!group.empty())
                {
                    CommunityManager::addFriend(name, group, Unicode::String(), true);
                    CuiStringVariablesData data;
                    data.sourceName = name;
                    CuiStringVariablesManager::process(CuiStringIdsCommunity::friend_group_success(), data, result);
                }
            }
            else
            {
                CuiStringVariablesData data;
                data.sourceName = name;
                Unicode::String invalid;
                CuiStringVariablesManager::process(CuiStringIdsCommunity::friend_invalid(), data, invalid);
                result += invalid;
            }
        }
        if (!result.empty())
            printToChat(result);
    }

    void __cdecl friendCommand(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { CommunityManager::showFriendList(); }
    void __cdecl friendList(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { CommunityManager::showFriendList(); }
    void __cdecl ignore(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { CommunityManager::showIgnoreList(); }
    void __cdecl ignoreList(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { CommunityManager::showIgnoreList(); }

    // ---- mail ----------------------------------------------------------------------------------------------------------------------------------------------------
    void __cdecl emptyMail(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { CuiPersistentMessageManager::emptyMail(false); }          // push 0
    void __cdecl mailSave(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { CuiPersistentMessageManager::startWritingEmailsToDisk(); }

    // ---- /sysgroup -----------------------------------------------------------------------------------------------------------------------------------------------
    // the text is expanded with the actor as the source, the look-at target as the target and the command target as `other`, and sent to the server as "serversysgroup"
    void __cdecl sysgroup(const Command &, const NetworkId &actor, const NetworkId &target, const Unicode::String &params)
    {
        static const uint32_t s_serverCommand = Crc::normalizeAndCalculate("serversysgroup");
        Unicode::String resultText;
        CuiStringVariablesData data;
        CreatureObject *const player = dynamic_cast<CreatureObject *>(NetworkIdManager::getObjectById(actor));
        if (!player)
            return;
        ClientObject *const other = clientObjectOf(target);
        ClientObject *const lookAt = dynamic_cast<ClientObject *>(player->getLookAtTarget().getObject());       // +0x598
        data.source = static_cast<ClientObject *>(player);
        data.target = lookAt;
        data.other = other;
        CuiStringVariablesManager::process(params, data, resultText);
        ClientCommandQueue::enqueueCommand(s_serverCommand, NetworkId::cms_invalid, resultText);
    }

    // ---- chatter speech ------------------------------------------------------------------------------------------------------------------------------------------
    // "<params>" names an entry of the string table "chatter_speech"; its text is said as "say"
    void __cdecl chatterSpeech(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        const StringId id("chatter_speech", Unicode::wideToNarrow(params));
        const Unicode::String text = id.localize();
        const uint32_t chatType = SpatialChatManager::getChatTypeByName("say");
        CreatureObject *const creature = CommandCppFuncs::services().getPlayerCreature();
        const uint32_t mood = creature ? creature->getMood() : 0;
        const bool isPrivate = SpatialChatManager::isPrivate(chatType);
        const uint32_t languageId = services().hasPlayerObject() ? static_cast<uint32_t>(services().getPlayerSpokenLanguage()) : 0;
        services().sendSpatialChat(NetworkId::cms_invalid.getValue(), chatType, mood, text, isPrivate, false, languageId);
    }

    // ---- the table -----------------------------------------------------------------------------------------------------------------------------------------------
    namespace
    {
        const Binding s_gameBindings[] = {
            { "examine", 0x00489210, &examine },
            { "pickup", 0x00489580, &pickup },
            { "equip", 0x004895a0, &equip },
            { "unequip", 0x004895c0, &unequip },
            { "drop", 0x004895e0, &drop },
            { "conversationStart", 0x00489600, &conversationStart },
            { "conversationStop", 0x00489620, &conversationStop },
            { "activate", 0x00489630, &activate },
            { "deactivate", 0x004898d0, &deactivate },
            { "open", 0x00489a50, &open },
            { "openNewWindow", 0x00489b20, &openNewWindow },
            { "itemMail", 0x00489bf0, &itemMail },
            { "destroyObject", 0x00489e00, &destroyObject },
            { "join", 0x00489e20, &join },
            { "decline", 0x00489e30, &decline },
            { "addMapLocation", 0x0048a3b0, &addMapLocation },
            { "getMapLocations", 0x0048a7b0, &getMapLocations },
            { "consider", 0x0048acb0, &consider },
            { "language", 0x0048ae20, &language },
            { "friendComment", 0x0048bdd0, &friendComment },
            { "friendGroup", 0x0048c080, &friendGroup },
            { "friend", 0x0048c330, &friendCommand },
            { "friendList", 0x0048c340, &friendList },
            { "ignore", 0x0048c350, &ignore },
            { "ignoreList", 0x0048c360, &ignoreList },
            { "notepad", 0x0048c370, &notepad },
            { "emptyMail", 0x0048d670, &emptyMail },
            { "sysgroup", 0x0048d820, &sysgroup },
            { "mailSave", 0x0048db60, &mailSave },
            { "questJournal", 0x0048e660, &questJournal },
            { "chatterSpeech", 0x0048e680, &chatterSpeech },
        };
        const int s_gameBindingCount = static_cast<int>(sizeof(s_gameBindings) / sizeof(s_gameBindings[0]));

        std::vector<Binding> &allBindings()
        {
            static std::vector<Binding> s_all;
            if (s_all.empty())
            {
                for (int i = 0; i < s_gameBindingCount; ++i)
                    s_all.push_back(s_gameBindings[i]);
                for (int i = 0; i < adminBindingCount(); ++i)
                    s_all.push_back(adminBindings()[i]);
            }
            return s_all;
        }

        std::vector<Func> &previousHandlers()
        {
            static std::vector<Func> s_previous;
            return s_previous;
        }
        bool s_installed = false;
    }

    const Binding *bindings() { return &allBindings()[0]; }
    int bindingCount() { return static_cast<int>(allBindings().size()); }

    void install()
    {
        if (s_installed)
            return;
        const std::vector<Binding> &all = allBindings();
        previousHandlers().assign(all.size(), nullptr);
        for (size_t i = 0; i < all.size(); ++i)
            previousHandlers()[i] = CommandCppFuncs::setHandler(all[i].originalAddress, all[i].function);
        s_installed = true;
    }

    void remove()
    {
        if (!s_installed)
            return;
        const std::vector<Binding> &all = allBindings();
        for (size_t i = 0; i < all.size(); ++i)
            if (CommandCppFuncs::getHandler(all[i].originalAddress) == all[i].function)
                CommandCppFuncs::setHandler(all[i].originalAddress, previousHandlers()[i]);
        s_installed = false;
    }

    bool isInstalled()
    {
        if (!s_installed)
            return false;
        const std::vector<Binding> &all = allBindings();
        for (size_t i = 0; i < all.size(); ++i)
            if (CommandCppFuncs::getHandler(all[i].originalAddress) != all[i].function)
                return false;
        return true;
    }
}
