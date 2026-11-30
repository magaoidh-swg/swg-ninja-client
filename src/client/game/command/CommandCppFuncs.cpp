// CommandCppFuncs.cpp -- see CommandCppFuncs.h.  The floating point expressions follow the original's x87 arithmetic (53 bit precision control:
// doubles, every store to a float rounds).
#include "CommandCppFuncs.h"

#include "Appearance.h"
#include "CachedNetworkId.h"
#include "CellProperty.h"
#include "ChatLogManager.h"
#include "ClientMacroManager.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientStringIds.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "CrcStrings.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "ObjectExternals.h"
#include "PlayerControlExternals.h"
#include "PlayerCreatureController.h"
#include "PlayerObject.h"
#include "StringId.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace
{
    using ObjectExternals::unimplemented;

    inline double d(float v) { return static_cast<double>(v); }

    bool s_installed = false;
    std::map<uint32_t, CommandCppFuncs::Func> s_handlers;
    std::set<std::string> s_logged;

    // the squared sit distance (2.0 * 2.0)
    const float k_sitDistanceSquared = 4.0f;

    const char *nameOfFunction(uint32_t address);

    void dispatchForwarded(uint32_t address, const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params)
    {
        std::map<uint32_t, CommandCppFuncs::Func>::const_iterator it = s_handlers.find(address);
        if (it != s_handlers.end() && it->second)
        {
            it->second(command, actor, target, params);
            return;
        }
        char text[200];
        std::snprintf(text, sizeof(text), "CommandCppFuncs: command function 0x%08x (%s) forwards to user interface / singleton code that is not reconstructed; nothing happens", address,
                      nameOfFunction(address));
        if (s_logged.insert(text).second)
            unimplemented(text);
    }

#define COMMAND_FORWARDER(address, name)                                                                                                       \
    void __cdecl name(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params)                    \
    {                                                                                                                                         \
        dispatchForwarded(address, command, actor, target, params);                                                                            \
    }

COMMAND_FORWARDER(0x00489630, f00489630)   // activate
COMMAND_FORWARDER(0x0048a3b0, f0048a3b0)   // addMapLocation
COMMAND_FORWARDER(0x00489c30, f00489c30)   // auctionUse
COMMAND_FORWARDER(0x004891f0, f004891f0)   // attack
COMMAND_FORWARDER(0x00489600, f00489600)   // conversationStart
COMMAND_FORWARDER(0x00489620, f00489620)   // conversationStop
COMMAND_FORWARDER(0x004898d0, f004898d0)   // deactivate
COMMAND_FORWARDER(0x00489e30, f00489e30)   // decline
COMMAND_FORWARDER(0x00489e00, f00489e00)   // destroyObject
COMMAND_FORWARDER(0x004895e0, f004895e0)   // drop
COMMAND_FORWARDER(0x004895a0, f004895a0)   // equip
COMMAND_FORWARDER(0x00489210, f00489210)   // examine
COMMAND_FORWARDER(0x0048a7b0, f0048a7b0)   // getMapLocations
COMMAND_FORWARDER(0x004894b0, f004894b0)   // getSample
COMMAND_FORWARDER(0x00489e20, f00489e20)   // join
COMMAND_FORWARDER(0x00489a50, f00489a50)   // open
COMMAND_FORWARDER(0x00489b20, f00489b20)   // openNewWindow
COMMAND_FORWARDER(0x00489580, f00489580)   // pickup
COMMAND_FORWARDER(0x00489de0, f00489de0)   // split
COMMAND_FORWARDER(0x00489420, f00489420)   // survey
COMMAND_FORWARDER(0x00489540, f00489540)   // trade
COMMAND_FORWARDER(0x00489560, f00489560)   // tradeAccept
COMMAND_FORWARDER(0x004895c0, f004895c0)   // unequip
COMMAND_FORWARDER(0x0048aba0, f0048aba0)   // instantMessageReply
COMMAND_FORWARDER(0x0048aa90, f0048aa90)   // instantMessageRetell
COMMAND_FORWARDER(0x0048a980, f0048a980)   // instantMessageTtell
COMMAND_FORWARDER(0x0048a870, f0048a870)   // instantMessageTell
COMMAND_FORWARDER(0x0048acb0, f0048acb0)   // consider
COMMAND_FORWARDER(0x0048ae20, f0048ae20)   // language
COMMAND_FORWARDER(0x0048d820, f0048d820)   // sysgroup
COMMAND_FORWARDER(0x0048bdd0, f0048bdd0)   // friendComment
COMMAND_FORWARDER(0x0048c080, f0048c080)   // friendGroup
COMMAND_FORWARDER(0x0048c330, f0048c330)   // friend
COMMAND_FORWARDER(0x0048c340, f0048c340)   // friendList
COMMAND_FORWARDER(0x0048c350, f0048c350)   // ignore
COMMAND_FORWARDER(0x0048c360, f0048c360)   // ignoreList
COMMAND_FORWARDER(0x0048c390, f0048c390)   // setScale
COMMAND_FORWARDER(0x0048c530, f0048c530)   // setYaw
COMMAND_FORWARDER(0x0048c6f0, f0048c6f0)   // hideMe
COMMAND_FORWARDER(0x0048c930, f0048c930)   // reloadAdminTable
COMMAND_FORWARDER(0x0048ca10, f0048ca10)   // skills
COMMAND_FORWARDER(0x0048cb40, f0048cb40)   // spawn
COMMAND_FORWARDER(0x0048cc50, f0048cc50)   // destroy
COMMAND_FORWARDER(0x0048cd80, f0048cd80)   // editBank
COMMAND_FORWARDER(0x0048ce90, f0048ce90)   // editInventory
COMMAND_FORWARDER(0x0048cfa0, f0048cfa0)   // editDatapad
COMMAND_FORWARDER(0x0048d0b0, f0048d0b0)   // examineObjVars
COMMAND_FORWARDER(0x0048d230, f0048d230)   // renamePlayer
COMMAND_FORWARDER(0x0048d400, f0048d400)   // shownetworkids
COMMAND_FORWARDER(0x0048d430, f0048d430)   // debugexamine
COMMAND_FORWARDER(0x0048d540, f0048d540)   // unload
COMMAND_FORWARDER(0x0048d670, f0048d670)   // emptyMail
COMMAND_FORWARDER(0x0048db90, f0048db90)   // targetPilot
COMMAND_FORWARDER(0x0048d680, f0048d680)   // editBiography
COMMAND_FORWARDER(0x0048db60, f0048db60)   // mailSave
COMMAND_FORWARDER(0x00489bf0, f00489bf0)   // itemMail
COMMAND_FORWARDER(0x0048c370, f0048c370)   // notepad
COMMAND_FORWARDER(0x0048dbf0, f0048dbf0)   // manageShipComponents
COMMAND_FORWARDER(0x0048df20, f0048df20)   // boosterToggle
COMMAND_FORWARDER(0x0048e0e0, f0048e0e0)   // throttle
COMMAND_FORWARDER(0x0048e220, f0048e220)   // matchSpeed
COMMAND_FORWARDER(0x0048e350, f0048e350)   // waypointAutopilot
COMMAND_FORWARDER(0x0048e500, f0048e500)   // hyperspaceMap
COMMAND_FORWARDER(0x0048e540, f0048e540)   // openCloseWings
COMMAND_FORWARDER(0x0048de40, f0048de40)   // componentDetail
COMMAND_FORWARDER(0x0048e520, f0048e520)   // zoneMap
COMMAND_FORWARDER(0x0048e640, f0048e640)   // weaponGroupAssignment
COMMAND_FORWARDER(0x0048e660, f0048e660)   // questJournal
COMMAND_FORWARDER(0x0048e680, f0048e680)   // chatterSpeech

#undef COMMAND_FORWARDER

    const CommandCppFuncs::Entry s_entries[] = {
        // the order of CommandCppFuncs::install
    { "activate", 0x00489630, &f00489630 },
    { "addMapLocation", 0x0048a3b0, &f0048a3b0 },
    { "auctionUse", 0x00489c30, &f00489c30 },
    { "clientcommandtest", 0x004890a0, &CommandCppFuncs::clientCommandTest },
    { "clientcommandtest", 0x004890a0, &CommandCppFuncs::clientCommandTest },
    { "attack", 0x004891f0, &f004891f0 },
    { "conversationStart", 0x00489600, &f00489600 },
    { "conversationStop", 0x00489620, &f00489620 },
    { "deactivate", 0x004898d0, &f004898d0 },
    { "decline", 0x00489e30, &f00489e30 },
    { "destroyObject", 0x00489e00, &f00489e00 },
    { "drop", 0x004895e0, &f004895e0 },
    { "equip", 0x004895a0, &f004895a0 },
    { "examine", 0x00489210, &f00489210 },
    { "follow", 0x0048a1f0, &CommandCppFuncs::follow },
    { "getMapLocations", 0x0048a7b0, &f0048a7b0 },
    { "getSample", 0x004894b0, &f004894b0 },
    { "join", 0x00489e20, &f00489e20 },
    { "kneel", 0x004890b0, &CommandCppFuncs::posture },
    { "kneel", 0x004890b0, &CommandCppFuncs::posture },
    { "open", 0x00489a50, &f00489a50 },
    { "openNewWindow", 0x00489b20, &f00489b20 },
    { "pickup", 0x00489580, &f00489580 },
    { "prone", 0x004890b0, &CommandCppFuncs::posture },
    { "prone", 0x004890b0, &CommandCppFuncs::posture },
    { "sitClient", 0x00489e40, &CommandCppFuncs::sitClient },
    { "split", 0x00489de0, &f00489de0 },
    { "stand", 0x004890b0, &CommandCppFuncs::posture },
    { "stand", 0x004890b0, &CommandCppFuncs::posture },
    { "stopFollow", 0x0048a300, &CommandCppFuncs::stopFollow },
    { "survey", 0x00489420, &f00489420 },
    { "trade", 0x00489540, &f00489540 },
    { "tradeAccept", 0x00489560, &f00489560 },
    { "unequip", 0x004895c0, &f004895c0 },
    { "instantMessageReply", 0x0048aba0, &f0048aba0 },
    { "instantMessageRetell", 0x0048aa90, &f0048aa90 },
    { "instantMessageTtell", 0x0048a980, &f0048a980 },
    { "instantMessageTell", 0x0048a870, &f0048a870 },
    { "consider", 0x0048acb0, &f0048acb0 },
    { "language", 0x0048ae20, &f0048ae20 },
    { "logChat", 0x0048bda0, &CommandCppFuncs::logChat },
    { "sysgroup", 0x0048d820, &f0048d820 },
    { "friendComment", 0x0048bdd0, &f0048bdd0 },
    { "friendGroup", 0x0048c080, &f0048c080 },
    { "friend", 0x0048c330, &f0048c330 },
    { "friendList", 0x0048c340, &f0048c340 },
    { "ignore", 0x0048c350, &f0048c350 },
    { "ignoreList", 0x0048c360, &f0048c360 },
    { "setScale", 0x0048c390, &f0048c390 },
    { "setYaw", 0x0048c530, &f0048c530 },
    { "hideMe", 0x0048c6f0, &f0048c6f0 },
    { "reloadAdminTable", 0x0048c930, &f0048c930 },
    { "skills", 0x0048ca10, &f0048ca10 },
    { "spawn", 0x0048cb40, &f0048cb40 },
    { "destroy", 0x0048cc50, &f0048cc50 },
    { "editBank", 0x0048cd80, &f0048cd80 },
    { "editInventory", 0x0048ce90, &f0048ce90 },
    { "editDatapad", 0x0048cfa0, &f0048cfa0 },
    { "examineObjVars", 0x0048d0b0, &f0048d0b0 },
    { "renamePlayer", 0x0048d230, &f0048d230 },
    { "shownetworkids", 0x0048d400, &f0048d400 },
    { "debugexamine", 0x0048d430, &f0048d430 },
    { "unload", 0x0048d540, &f0048d540 },
    { "emptyMail", 0x0048d670, &f0048d670 },
    { "targetPilot", 0x0048db90, &f0048db90 },
    { "editBiography", 0x0048d680, &f0048d680 },
    { "echo", 0x0048d9d0, &CommandCppFuncs::echo },
    { "macro", 0x0048da00, &CommandCppFuncs::macro },
    { "dumpPausedCommands", 0x0048db10, &CommandCppFuncs::dumpPausedCommands },
    { "mailSave", 0x0048db60, &f0048db60 },
    { "itemMail", 0x00489bf0, &f00489bf0 },
    { "friendGroup", 0x0048c080, &f0048c080 },
    { "notepad", 0x0048c370, &f0048c370 },
    { "target", 0x0048db70, &CommandCppFuncs::targetCommand },
    { "manageShipComponents", 0x0048dbf0, &f0048dbf0 },
    { "boosterToggle", 0x0048df20, &f0048df20 },
    { "throttle", 0x0048e0e0, &f0048e0e0 },
    { "matchSpeed", 0x0048e220, &f0048e220 },
    { "waypointAutopilot", 0x0048e350, &f0048e350 },
    { "hyperspaceMap", 0x0048e500, &f0048e500 },
    { "openCloseWings", 0x0048e540, &f0048e540 },
    { "componentDetail", 0x0048de40, &f0048de40 },
    { "zoneMap", 0x0048e520, &f0048e520 },
    { "weaponGroupAssignment", 0x0048e640, &f0048e640 },
    { "questJournal", 0x0048e660, &f0048e660 },
    { "chatterSpeech", 0x0048e680, &f0048e680 },
    { "logout", 0x0048e820, &CommandCppFuncs::logout },
    };
    const int s_entryCount = static_cast<int>(sizeof(s_entries) / sizeof(s_entries[0]));

    const char *nameOfFunction(uint32_t address)
    {
        for (int i = 0; i < s_entryCount; ++i)
            if (s_entries[i].originalAddress == address)
                return s_entries[i].name;
        return "?";
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
namespace CommandCppFuncs
{
    namespace
    {
        Services makeDefaults();
        Services &storage()
        {
            static Services s_services = makeDefaults();
            return s_services;
        }

        CreatureObject *defaultGetPlayerCreature()
        {
            Object *const player = ClientObjectExternals::hooks().getPlayer();
            return dynamic_cast<CreatureObject *>(player);
        }
        Object *defaultGetObjectById(const NetworkId &id) { return ClientObjectExternals::hooks().getObjectById(id); }
        Object *defaultGetChairAtCreature(CreatureObject *)
        {
            unimplemented("CommandCppFuncs::sitClient: the chair at the creature's position (a world query): no chair is ever found");
            return 0;
        }
        bool defaultGetTerrainHeightAndWater(const Vector &, float &, float &)
        {
            unimplemented("CommandCppFuncs::sitClient: terrain height / water height: the no_sitting_in_water check is skipped");
            return false;
        }
        bool defaultIsOnFloor(Object *) { return false; }
        void defaultSetPlayerChairUniqueId(PlayerObject *player, uint32_t uniqueId)
        {
            if (player)
                player->setLastSitOnAttemptUniqueId(uniqueId);
        }
        void defaultWarning(const char *text) { Warning("%s", text); }
        void defaultPrintToChat(const Unicode::String &)
        {
            unimplemented("CommandCppFuncs: chat window output (CuiChatRoomManager::sendPrelocalizedChat): the text is not shown");
        }
        int defaultPausedCommandChains()
        {
            unimplemented("CommandCppFuncs::dumpPausedCommands: paused command chains of the user interface: none are known");
            return 0;
        }

        Services makeDefaults()
        {
            Services s;
            s.getPlayerCreature = &defaultGetPlayerCreature;
            s.getObjectById = &defaultGetObjectById;
            s.getChairAtCreature = &defaultGetChairAtCreature;
            s.getTerrainHeightAndWater = &defaultGetTerrainHeightAndWater;
            s.isOnFloor = &defaultIsOnFloor;
            s.setPlayerChairUniqueId = &defaultSetPlayerChairUniqueId;
            s.warning = &defaultWarning;
            s.printToChat = &defaultPrintToChat;
            s.dumpPausedCommandChains = &defaultPausedCommandChains;
            return s;
        }

        // the StringIds of the sit messages (table "ui")
        const StringId &chairOutOfRange()
        {
            static const StringId id("ui", "chair_out_of_range");
            return id;
        }
        const StringId &noSittingInWater()
        {
            static const StringId id("ui", "no_sitting_in_water");
            return id;
        }

        // CuiSystemMessageManager::sendFakeSystemMessage(StringId::localize(id), false)
        void sendLocalizedSystemMessage(const StringId &id)
        {
            ClientCommandQueue::Host *const host = ClientCommandQueue::getHost();
            if (host)
                host->sendSystemMessage(host->localize(id));
        }

    }

    // the CRT atol of the original; atoi is the same function: leading white space (ctype _SPACE: ' ', '\t' .. '\r'), an optional sign, then decimal digits
    // accumulated in 32 bits (wrapping, no saturation); the first other character ends the number.  It is public because the map location and shownetworkids parameters
    // (nextIntParm) use it too.
    int32_t imageAtol(const std::string &text)
    {
        size_t i = 0;
        while (i < text.size() && (text[i] == ' ' || (text[i] >= '\t' && text[i] <= '\r')))
            ++i;
        const char sign = i < text.size() ? text[i] : '\0';
        if (sign == '-' || sign == '+')
            ++i;
        uint32_t value = 0;
        for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i)
            value = value * 10u + static_cast<uint32_t>(text[i] - '0');
        if (sign == '-')
            value = 0u - value;
        return static_cast<int32_t>(value);
    }

    Services &services() { return storage(); }
    void resetServices() { storage() = makeDefaults(); }

    // the "@<number>" parameter names a client object by its UNIQUE ID (ClientObject +0x280, the key of the map that the
    // ClientObject constructor fills and the destructor empties), not by its network id: params.substr(1), narrowed
    // atol (a 32 bit result in eax), ClientObject::findClientObjectByUniqueId
    Object *objectOfAtParameter(const Unicode::String &params)
    {
        if (params.empty() || params[0] != static_cast<Unicode::unicode_char_t>('@'))
            return 0;
        std::string digits;
        for (size_t i = 1; i < params.size(); ++i)
            digits.push_back(static_cast<char>(params[i] & 0xff));
        return ClientObject::findClientObjectByUniqueId(static_cast<uint32_t>(imageAtol(digits)));
    }

    const Entry *entries() { return s_entries; }
    int entryCount() { return s_entryCount; }
    int distinctFunctionCount()
    {
        std::set<uint32_t> addresses;
        for (int i = 0; i < s_entryCount; ++i)
            addresses.insert(s_entries[i].originalAddress);
        return static_cast<int>(addresses.size());
    }

    void install()
    {
        for (int i = 0; i < s_entryCount; ++i)
            CommandTable::addCppFunction(s_entries[i].name, reinterpret_cast<Command::CppFunc>(s_entries[i].function));
        s_installed = true;
    }
    bool isInstalled() { return s_installed; }

    Func setHandler(uint32_t originalAddress, Func handler)
    {
        const Func previous = getHandler(originalAddress);
        s_handlers[originalAddress] = handler;
        return previous;
    }
    Func getHandler(uint32_t originalAddress)
    {
        std::map<uint32_t, Func>::const_iterator it = s_handlers.find(originalAddress);
        return it == s_handlers.end() ? 0 : it->second;
    }

    const std::string &sitServerCommand()
    {
        static const std::string s_name("sitServer");
        return s_name;
    }
    const std::string &logoutServerCommand()
    {
        static const std::string s_name("logoutServer");
        return s_name;
    }

    // the appearance has the hardpoint "foot" (appearance->vtable[0x38](&hardpoint "foot", transform))
    bool isChair(const Object &object)
    {
        const Appearance *const appearance = object.getAppearance();
        if (!appearance)
            return false;
        static const ConstCharCrcLowerString s_hardpoint("foot");
        Transform ignored;
        return appearance->findHardpoint(s_hardpoint, ignored);
    }

    Unicode::String chairParameterText(const Object &chair)
    {
        const Transform &local = chair.getTransform_o2p();
        // the position members of the object: +0x5c / +0x6c / +0x7c are the translation of the object to parent transform
        const float x = local.matrix[0][3];
        const float y = local.matrix[1][3];
        const float z = local.matrix[2][3];
        CellProperty *const cell = chair.getParentCell();
        std::string cellId;
        if (cell != CellProperty::getWorldCellProperty())
            cellId = cell->getOwner().getNetworkId().getValueString();
        else
            cellId = NetworkId::cms_invalid.getValueString();
        char buffer[255];
        std::snprintf(buffer, sizeof(buffer), "%g,%g,%g,%s", d(x), d(y), d(z), cellId.c_str());
        return Unicode::narrowToWide(buffer);
    }

    namespace
    {
        void printChat(const char *text)   // the narrow text becomes the wide chat line
        {
            services().printToChat(Unicode::narrowToWide(text));
        }
        std::string narrowLow(const Unicode::String &text)
        {
            std::string r;
            for (size_t i = 0; i < text.size(); ++i)
                r.push_back(static_cast<char>(text[i] & 0xff));
            return r;
        }
    }

    // toggles the chat log and shows the matching text
    void __cdecl logChat(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        ChatLogManager::setEnabled(!ChatLogManager::isEnabled());
        if (ChatLogManager::isEnabled())
            ChatLogManager::showEnabledText();
        else
            ChatLogManager::showDisabledText();
    }

    void __cdecl macro(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        if (params.empty())
            return;
        const std::string name = narrowLow(params);
        if (!ClientMacroManager::executeMacroByUserDefinedName(name, true))
            printChat(("Unable to execute macro: " + name).c_str());
    }

    void __cdecl echo(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        if (params.empty())
            printChat("Echo");
        else
            services().printToChat(params);
    }

    void __cdecl dumpPausedCommands(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        const int count = services().dumpPausedCommandChains();
        if (count > 0)
        {
            char text[128];
            std::snprintf(text, sizeof(text), "%d paused command chains dumped.", count);
            printChat(text);
        }
        else
            printChat("No paused commands exist to be dumped.");
    }

    void __cdecl clientCommandTest(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        services().warning("client command table test function called");
    }

    void __cdecl posture(const Command &command, const NetworkId &actor, const NetworkId &, const Unicode::String &)
    {
        ClientCommandQueue::Host *const host = ClientCommandQueue::getHost();
        if (!host || !host->isTestIoWinMode())
            return;
        static const uint32_t s_prone = Crc::normalizeAndCalculate("prone");
        static const uint32_t s_kneel = Crc::normalizeAndCalculate("kneel");
        static const uint32_t s_stand = Crc::normalizeAndCalculate("stand");
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(CachedNetworkId(actor).getObject());
        if (!creature)
            return;
        if (command.m_commandHash == s_prone)
            creature->setServerPosture(CreatureObject::P_prone);
        else if (command.m_commandHash == s_kneel)
            creature->setServerPosture(CreatureObject::P_crouched);
        else if (command.m_commandHash == s_stand)
            creature->setServerPosture(CreatureObject::P_upright);
    }

    void __cdecl targetCommand(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (CreatureObject *const creature = services().getPlayerCreature())
            creature->setLookAtTarget(CachedNetworkId(target));
    }

    void __cdecl sitClient(const Command &, const NetworkId &actor, const NetworkId &target, const Unicode::String &params)
    {
        Services &s = services();
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(s.getObjectById(actor));
        if (!creature)
            return;

        TangibleObject *chair = 0;
        if (target.getValue() != 0)
            chair = dynamic_cast<TangibleObject *>(s.getObjectById(target));
        else if (!params.empty())
            chair = dynamic_cast<TangibleObject *>(objectOfAtParameter(params));

        NetworkId chairId;
        bool decided = false;   // stands in for a goto of the original
        if (!chair)
        {
            // the look-at target of the creature (the id at +0x598)
            chair = dynamic_cast<TangibleObject *>(creature->getLookAtTarget().getObject());
            if (!chair)
                decided = true;
        }
        if (!decided)
        {
            if (!isChair(*chair))
                chair = 0;
            else
            {
                if (chair != s.getChairAtCreature(creature))
                {
                    sendLocalizedSystemMessage(chairOutOfRange());
                    return;
                }
                const Transform &creatureTransform = creature->getTransform_o2w();
                const Transform &chairTransform = chair->getTransform_o2w();
                const double dx = d(chairTransform.matrix[0][3]) - d(creatureTransform.matrix[0][3]);
                const double dy = d(chairTransform.matrix[1][3]) - d(creatureTransform.matrix[1][3]);
                const double dz = d(chairTransform.matrix[2][3]) - d(creatureTransform.matrix[2][3]);
                const double distanceSquared = (dy * dy + dz * dz) + dx * dx;
                if (!(distanceSquared <= d(k_sitDistanceSquared)) && !std::isnan(distanceSquared))
                {
                    sendLocalizedSystemMessage(chairOutOfRange());
                    return;
                }
                chairId = chair->getNetworkId();
                if (chairId.getValue() == 0)
                    chairId = actor;
            }
        }

        if (chairId.getValue() == 0)
        {
            // no chair: sitting in the water is not allowed
            const bool onFloor = s.isOnFloor(creature);
            if (!onFloor && creature->isInWorldCell())
            {
                const Transform &t = creature->getTransform_o2w();
                const Vector position(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]);
                float height = 0.0f;
                float water = 0.0f;
                if (s.getTerrainHeightAndWater(position, height, water) && water > height)
                {
                    sendLocalizedSystemMessage(noSittingInWater());
                    return;
                }
            }
        }

        const bool haveChair = chairId.getValue() != 0;
        if (chairId == actor && chair)
        {
            if (PlayerObject *const player = creature->getPlayerObject())
                s.setPlayerChairUniqueId(player, chair->getUniqueId());
        }
        if (!haveChair)
            ClientCommandQueue::enqueueCommand(sitServerCommand(), NetworkId::cms_invalid, Unicode::String());
        else if (chair)
            ClientCommandQueue::enqueueCommand(sitServerCommand(), NetworkId::cms_invalid, chairParameterText(*chair));
    }

    void __cdecl logout(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params)
    {
        CreatureObject *const creature = services().getPlayerCreature();
        if (!creature)
            return;
        if (creature->hasState(CreatureObject::S_combat))
        {
            sendLocalizedSystemMessage(ClientStringIds::you_cannot_log_out_while_in_combat());
            return;
        }
        if (!creature->isSittingOnChairAnimation())   // byte at +0x8d9
            sitClient(command, actor, target, params);
        ClientCommandQueue::enqueueCommand(logoutServerCommand(), NetworkId::cms_invalid, Unicode::String());
    }

    namespace
    {
        // the creature of the actor: NetworkIdManager::getObjectById, a dynamic_cast to ClientObject, ClientObject vtable +0x60
        // (asCreatureObject)
        CreatureObject *actorCreature(const NetworkId &actor)
        {
            ClientObject *const clientObject = dynamic_cast<ClientObject *>(services().getObjectById(actor));
            return clientObject ? clientObject->asCreatureObject() : 0;
        }

        // the ship the creature pilots (seat type 1 at +0x990), NULL otherwise
        Object *pilotedShip(CreatureObject &creature)
        {
            if (creature.getSeatType() != 1)
                return 0;
            return PlayerControlExternals::hooks().getShipOfObject(&creature);
        }

        // the creature's controller (+0x2c) as a PlayerCreatureController
        PlayerCreatureController *playerCreatureController(CreatureObject &creature)
        {
            Controller *const controller = creature.getController();
            return controller ? dynamic_cast<PlayerCreatureController *>(controller) : 0;
        }
    }

    void __cdecl follow(const Command &, const NetworkId &actor, const NetworkId &target, const Unicode::String &)
    {
        if (target.getValue() == 0)
            return;
        CreatureObject *const creature = actorCreature(actor);
        if (!creature)
            return;
        if (!pilotedShip(*creature))
        {
            // on the ground: only a creature is followed
            CreatureObject *const followed = dynamic_cast<CreatureObject *>(services().getObjectById(target));
            if (!followed)
                return;
            if (PlayerCreatureController *const controller = playerCreatureController(*creature))
                controller->setTarget(followed);
        }
        else
        {
            // a pilot: the ship target (a dynamic_cast to ShipObject) goes to the ship's PlayerShipController
            unimplemented("CommandCppFuncs::follow: the ship branch (PlayerShipController) is not reconstructed: the ship does not follow");
        }
    }

    void __cdecl stopFollow(const Command &, const NetworkId &actor, const NetworkId &, const Unicode::String &)
    {
        if (actor.getValue() == 0)
            return;
        CreatureObject *const creature = actorCreature(actor);
        if (!creature)
            return;
        if (!pilotedShip(*creature))
        {
            if (PlayerCreatureController *const controller = playerCreatureController(*creature))
                controller->setTarget(0);
        }
        else
            unimplemented("CommandCppFuncs::stopFollow: the ship branch (PlayerShipController) is not reconstructed");
    }
}
