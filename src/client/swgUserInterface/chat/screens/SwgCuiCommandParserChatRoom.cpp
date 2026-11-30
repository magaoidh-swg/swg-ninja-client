// SwgCuiCommandParserChatRoom.cpp -- see SwgCuiCommandParserChatRoom.h.
#include "SwgCuiCommandParserChatRoom.h"

#include "CuiChatRoomDataNode.h"
#include "CuiChatRoomManager.h"
#include "StringId.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <string>
#include <vector>

namespace
{
    typedef CommandParser::String_t String_t;
    typedef CommandParser::StringVector_t StringVector_t;
    typedef CuiChatRoomManager RoomManager;

    uint32_t s_currentRoomId = 0;

    // The 20 rows of the table, as the initialiser stores them (the empty-string argument pointer of the rows without arguments is the shared
    // "").  The row order is the original's; the sub command set sorts by name anyway.
    const CommandParser::CmdInfo s_commandTable[] = {
        { "create", 4, "<room> <moderated> <public> <title>", "Create a chat room" },
        { "destroy", 1, "<room>", "Destroy a chat room" },
        { "join", 1, "<room>", "Enter a chat room" },
        { "leave", 0, "[room]", "Leave a chat room" },
        { "list", 0, "", "List joined chat rooms" },
        { "listAll", 0, "", "List all chat rooms" },
        { "refresh", 0, "", "Refresh chatroom list" },
        { "send", 0, "<room> <msg>", "Send a chat message" },
        { "who", 0, "[room]", "List ppl in a chat room" },
        { "query", 0, "[room]", "Request update for list of ppl in a chat room" },
        { "invite", 1, "<player> [room]", "Invite a player to the chat room" },
        { "invites", 0, "[room]", "List the invitees for a chat room" },
        { "uninvite", 1, "<player> [room]", "Uninvite a player from the chat room" },
        { "info", 0, "[room]", "Show some info about the chat room" },
        { "op", 1, "<player> [room]", "Give a player moderator status in the chat room" },
        { "deop", 1, "<player> [room]", "Revoke a player's moderator status" },
        { "ops", 0, "[room]", "List the moderators of the room" },
        { "kick", 1, "<player> [room]", "Kick a player from the room" },
        { "ban", 1, "<player> [room]", "Ban a player from the room" },
        { "unban", 1, "<player> [room]", "Unban a player from the room" },
        { "", 0, "", "" } };

    // the static strings of the flags: "\@01  ", "\@02  ", "\#pcontrast1 ", "\#."
    const String_t &tabStop() { static const String_t s = Unicode::narrowToWide("\\@01    "); return s; }
    const String_t &tabStop2() { static const String_t s = Unicode::narrowToWide("\\@02    "); return s; }
    const String_t &colorContrast() { static const String_t s = Unicode::narrowToWide("\\#pcontrast1 "); return s; }
    const String_t &colorReset() { static const String_t s = Unicode::narrowToWide("\\#."); return s; }

    // argv[i] when it exists (the parser guarantees the minimum argument count of the table)
    const String_t &arg(const StringVector_t &argv, size_t i)
    {
        static const String_t empty;
        return i < argv.size() ? argv[i] : empty;
    }
    std::string narrowArg(const StringVector_t &argv, size_t i) { return Unicode::wideToNarrow(arg(argv, i)); }

    String_t localize(const char *name)
    {
        return RoomManager::getHost().localize(StringId("ui_chatroom", name));   // StringId::localize
    }

    void newline(String_t &result) { result.append(1, static_cast<Unicode::unicode_char_t>('\n')); }

    // "<command path> : <err_parser_no_room_specified>\n" (the path of the node)
    void noRoomSpecified(const CommandParser *node, String_t &result)
    {
        String_t text = node ? node->constructFullPath() : String_t();
        text += Unicode::narrowToWide(" : ");
        text += localize("err_parser_no_room_specified");
        result += text;
        newline(result);
    }

    // the room named by argv[1], else the current chat room, else nullptr after printing the "no room specified" line
    // (who / invites / info / ops).  `printed` is set when the error was printed.
    const CuiChatRoomDataNode *roomOfArgument(const StringVector_t &argv, const CommandParser *node, String_t &result, bool &printed)
    {
        printed = false;
        if (argv.size() > 1)
            return RoomManager::findRoomNode(narrowArg(argv, 1));
        if (s_currentRoomId)
            return RoomManager::findRoomNode(s_currentRoomId);
        noRoomSpecified(node, result);
        printed = true;
        return nullptr;
    }

    void appendAvatarLines(String_t &result, const CuiChatRoomDataNode::AvatarVector &list)
    {
        for (size_t i = 0; i < list.size(); ++i)
        {
            result += tabStop();
            result += Unicode::narrowToWide(CuiChatRoomAvatar::getFullName(list[i].chatId));
            newline(result);
        }
    }

    String_t formatBoolean(bool b)
    {
        String_t s;
        UIUtils::FormatBoolean(s, b);
        return s;
    }

    String_t formatInteger(uint32_t value)
    {
        String_t s;
        UIUtils::FormatInteger(s, static_cast<int>(value));
        return s;
    }

    // `<command> <player> [room]`: setInvited / setBanned / setModerator / kick in their two forms (room name from argv[2], else the current room id)
    template <typename ByName, typename ById>
    void playerRoomCommand(const StringVector_t &argv, const CommandParser *node, String_t &result, ByName byName, ById byId)
    {
        const std::string playerName = narrowArg(argv, 1);
        if (argv.size() > 2)
            byName(narrowArg(argv, 2), playerName, result);
        else if (s_currentRoomId)
            byId(s_currentRoomId, playerName, result);
        else
        {
            noRoomSpecified(node, result);
            return;
        }
    }
}

SwgCuiCommandParserChatRoom::SwgCuiCommandParserChatRoom() :
    CommandParser("chatRoom", 0, "...", "Chat Room commands", nullptr)
{
    createDelegateCommands(s_commandTable);
}

const CommandParser::CmdInfo *SwgCuiCommandParserChatRoom::getCommandTable() { return s_commandTable; }

void SwgCuiCommandParserChatRoom::setCurrentChatRoom(uint32_t id) { s_currentRoomId = id; }
uint32_t SwgCuiCommandParserChatRoom::getCurrentChatRoom() { return s_currentRoomId; }

bool SwgCuiCommandParserChatRoom::performParsing(const NetworkId &, const StringVector_t &argv, const String_t &, String_t &result, const CommandParser *node)
{
    if (argv.empty())
        return false;

    // join
    if (isCommand(argv[0], "join"))
    {
        RoomManager::enterRoom(narrowArg(argv, 1), result);
        return true;
    }

    // list: the entered rooms
    if (isCommand(argv[0], "list"))
    {
        RoomManager::ChatRoomsEnteredVector rooms;
        RoomManager::getEnteredRooms(rooms);
        for (size_t i = 0; i < rooms.size(); ++i)
        {
            const uint32_t id = rooms[i];
            const CuiChatRoomDataNode *const room = RoomManager::findRoomNode(id);
            Unicode::appendStringField(result, formatInteger(id), 5, Unicode::FA_RIGHT);
            result += tabStop();
            if (!room)
                result += Unicode::narrowToWide("ERROR!");
            else
            {
                Unicode::appendStringField(result, Unicode::narrowToWide(room->data.path), 20, Unicode::FA_LEFT);
                result.append(room->data.title.begin(), room->data.title.end());
            }
            newline(result);
        }
        return true;
    }

    // listAll: the whole tree, depth first from the last child
    if (isCommand(argv[0], "listAll"))
    {
        std::vector<const CuiChatRoomDataNode *> stack;
        stack.push_back(&RoomManager::getTree());
        while (!stack.empty())
        {
            const CuiChatRoomDataNode *const room = stack.back();
            stack.pop_back();
            if (room->data.roomId)
            {
                Unicode::appendStringField(result, formatInteger(room->data.roomId), 5, Unicode::FA_RIGHT);
                result += tabStop();
                if (!node)
                    result += Unicode::narrowToWide("ERROR!");
                else
                {
                    Unicode::appendStringField(result, Unicode::narrowToWide(room->data.path), 20, Unicode::FA_LEFT);
                    result.append(4, static_cast<Unicode::unicode_char_t>(' '));
                    result.append(room->data.title.begin(), room->data.title.end());
                }
                newline(result);
            }
            const CuiChatRoomDataNode::NodeVector &children = room->getChildren();
            for (size_t i = 0; i < children.size(); ++i)
                stack.push_back(children[i]);
        }
        return true;
    }

    if (isCommand(argv[0], "refresh"))
    {
        RoomManager::requestRoomsRefresh();
        return true;
    }

    if (isCommand(argv[0], "leave"))
    {
        if (argv.size() > 1)
            RoomManager::leaveRoom(narrowArg(argv, 1), result);
        else if (s_currentRoomId)
            RoomManager::leaveRoom(s_currentRoomId, result);
        else
            noRoomSpecified(node, result);
        return true;
    }

    if (isCommand(argv[0], "create"))
    {
        // argv[2][0] == '1' / argv[3][0] == '1' (the string's first character, NUL for an empty string)
        const bool moderated = !arg(argv, 2).empty() && arg(argv, 2)[0] == '1';
        const bool isPublic = !arg(argv, 3).empty() && arg(argv, 3)[0] == '1';
        RoomManager::createRoom(narrowArg(argv, 1), moderated, isPublic, arg(argv, 4));
        return true;
    }

    if (isCommand(argv[0], "destroy"))
    {
        RoomManager::destroyRoom(narrowArg(argv, 1), result);
        return true;
    }

    if (isCommand(argv[0], "send"))
    {
        String_t command;
        reconstructString(argv, 1, argv.size(), true, command);
        if (RoomManager::parse(command, result, true) == CommandParser::ERR_NONE)
            result += Unicode::narrowToWide("Bad parsing");
        return true;
    }

    if (isCommand(argv[0], "query"))
    {
        if (argv.size() > 1)
            RoomManager::queryRoom(narrowArg(argv, 1), result);
        else if (s_currentRoomId)
            RoomManager::queryRoom(s_currentRoomId, result);
        else
            noRoomSpecified(node, result);
        return true;
    }

    if (isCommand(argv[0], "who"))
    {
        bool printed = false;
        const CuiChatRoomDataNode *const room = roomOfArgument(argv, node, result, printed);
        if (printed)
            return true;
        if (!room)
        {
            result += localize("err_not_found");
            return true;
        }
        result += localize("who_header");
        newline(result);
        appendAvatarLines(result, room->getMembers());
        return true;
    }

    if (isCommand(argv[0], "invite"))
    {
        playerRoomCommand(argv, node, result,
                          [](const std::string &room, const std::string &player, String_t &r) { RoomManager::setInvited(room, player, true, r); },
                          [](uint32_t id, const std::string &player, String_t &r) { RoomManager::setInvited(id, player, true, r); });
        return true;
    }

    if (isCommand(argv[0], "uninvite"))
    {
        playerRoomCommand(argv, node, result,
                          [](const std::string &room, const std::string &player, String_t &r) { RoomManager::setInvited(room, player, false, r); },
                          [](uint32_t id, const std::string &player, String_t &r) { RoomManager::setInvited(id, player, false, r); });
        return true;
    }

    if (isCommand(argv[0], "ban"))
    {
        playerRoomCommand(argv, node, result,
                          [](const std::string &room, const std::string &player, String_t &r) { RoomManager::setBanned(room, player, true, r); },
                          [](uint32_t id, const std::string &player, String_t &r) { RoomManager::setBanned(id, player, true, r); });
        return true;
    }

    if (isCommand(argv[0], "unban"))
    {
        playerRoomCommand(argv, node, result,
                          [](const std::string &room, const std::string &player, String_t &r) { RoomManager::setBanned(room, player, false, r); },
                          [](uint32_t id, const std::string &player, String_t &r) { RoomManager::setBanned(id, player, false, r); });
        return true;
    }

    // invites: prints the invitees and then RETURNS FALSE (the code falls out of the if chain; only the "no room specified" line returns true)
    if (isCommand(argv[0], "invites"))
    {
        bool printed = false;
        const CuiChatRoomDataNode *const room = roomOfArgument(argv, node, result, printed);
        if (printed)
            return true;
        if (!room)
        {
            result += localize("err_not_found");
            return false;
        }
        result += localize("invitees_header");
        newline(result);
        appendAvatarLines(result, room->getInvitees());
        return false;
    }

    if (isCommand(argv[0], "info"))
    {
        bool printed = false;
        const CuiChatRoomDataNode *const room = roomOfArgument(argv, node, result, printed);
        if (printed)
            return true;
        if (!room)
        {
            result += localize("err_not_found");
            return true;
        }

        result += colorContrast();
        result += localize("info_header");
        newline(result);

        result += localize("info_owner");
        result += colorReset();
        result += tabStop2();
        result += Unicode::narrowToWide(CuiChatRoomAvatar::getFullName(room->data.owner));
        newline(result);

        result += colorContrast();
        result += localize("info_creator");
        result += colorReset();
        result += tabStop2();
        result += Unicode::narrowToWide(CuiChatRoomAvatar::getFullName(room->data.creator));
        newline(result);

        result += colorContrast();
        result += localize("info_private_prefix");
        result += colorReset();
        result += tabStop2();
        result += formatBoolean(room->data.flags == 1);                                // the room type CHAT_ROOM_PRIVATE
        newline(result);

        result += colorContrast();
        result += localize("info_moderated_prefix");
        result += colorReset();
        result += tabStop2();
        result += formatBoolean(room->data.moderated != 0);
        newline(result);

        const struct { const char *header; const CuiChatRoomDataNode::AvatarVector &list; } sections[] = {
            { "info_moderators", room->getModerators() },
            { "info_members", room->getMembers() },
            { "info_invitees", room->getInvitees() } };
        for (size_t s = 0; s < 3; ++s)
        {
            if (sections[s].list.empty())
                continue;
            result += colorContrast();
            result += localize(sections[s].header);
            result += colorReset();
            newline(result);
            appendAvatarLines(result, sections[s].list);
        }
        return true;
    }

    if (isCommand(argv[0], "op"))
    {
        playerRoomCommand(argv, node, result,
                          [](const std::string &room, const std::string &player, String_t &r) { RoomManager::setModerator(room, player, true, r); },
                          [](uint32_t id, const std::string &player, String_t &r) { RoomManager::setModerator(id, player, true, r); });
        return true;
    }

    if (isCommand(argv[0], "deop"))
    {
        playerRoomCommand(argv, node, result,
                          [](const std::string &room, const std::string &player, String_t &r) { RoomManager::setModerator(room, player, false, r); },
                          [](uint32_t id, const std::string &player, String_t &r) { RoomManager::setModerator(id, player, false, r); });
        return true;
    }

    if (isCommand(argv[0], "ops"))
    {
        bool printed = false;
        const CuiChatRoomDataNode *const room = roomOfArgument(argv, node, result, printed);
        if (printed)
            return true;
        if (!room)
        {
            result += localize("err_not_found");
            return true;
        }
        result += localize("ops_header");
        newline(result);
        appendAvatarLines(result, room->getModerators());
        return true;
    }

    if (isCommand(argv[0], "kick"))
    {
        playerRoomCommand(argv, node, result,
                          [](const std::string &room, const std::string &player, String_t &r) { RoomManager::kick(room, player, r); },
                          [](uint32_t id, const std::string &player, String_t &r) { RoomManager::kick(id, player, r); });
        return true;
    }

    return false;
}
