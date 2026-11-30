// SwgCuiCommandParserChatRoom.h -- the "/chatRoom" command parser: create, destroy, join, leave, list, listAll, refresh, send, who, query, invite, uninvite, invites, info,
// op, deop, ops, kick, ban, unban.  Each command is a thin front end over CuiChatRoomManager: it resolves the room (by name, or the current chat room of the
// chat window), calls the manager and prints the manager's answer / the room lists into the result.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICOMMANDPARSERCHATROOM_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICOMMANDPARSERCHATROOM_H

#include "CommandParser.h"

#include <cstdint>

class SwgCuiCommandParserChatRoom : public CommandParser
{
public:
    SwgCuiCommandParserChatRoom();
    virtual ~SwgCuiCommandParserChatRoom() {}

    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);

    // the room the commands without a room argument act on (the chat window's current chat room; 0 = none)
    static void setCurrentChatRoom(uint32_t id);
    static uint32_t getCurrentChatRoom();

    // the 20 rows of the command table (the terminating row has an empty command)
    static const CmdInfo *getCommandTable();

private:
    SwgCuiCommandParserChatRoom(const SwgCuiCommandParserChatRoom &);
    SwgCuiCommandParserChatRoom &operator=(const SwgCuiCommandParserChatRoom &);
};

#endif
