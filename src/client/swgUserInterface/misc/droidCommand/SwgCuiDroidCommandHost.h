// SwgCuiDroidCommandHost.h -- what the droid command screen needs from the rest of the client: the local player creature and the controller message that sends the
// programming to the server.
//
// The screen talks to classes that live elsewhere (Game, the controller of the player creature, GameNetwork).  Those neighbours are reached through this single interface, like
// the earlier packages do with their Host classes (SocialHost, SwgCuiAuctionHost).  The default answers like a client without a game world (no player creature) and logs
// "UNIMPLEMENTED: <what>" once where the original would have sent something; the production host (src/client/cuiGame/hosts/DroidCommandScreenHost.cpp) binds both.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_DROIDCOMMAND_SWGCUIDROIDCOMMANDHOST_H

#include "NetworkId.h"

#include <string>
#include <vector>

class ClientObject;

class SwgCuiDroidCommandHost
{
public:
    // the content of the DroidCommandProgrammingMessage (controller message 0x435; the wire format is DroidCommandProgrammingData in WorldControllerMessages.h)
    struct Programming
    {
        std::vector<std::string> commands;                                                          // +0x04: plain command names to add (the player's own commands)
        std::vector<NetworkId> chipsToAdd;                                                          // +0x10: program chips that were moved to the droid
        std::vector<NetworkId> chipsToRemove;                                                       // +0x1c: command items that were taken off the droid
        NetworkId droid;                                                                            // +0x28: the droid control device (the invalid id when the screen has no droid)
    };

    virtual ~SwgCuiDroidCommandHost() {}

    // Game::getPlayerCreature: null without a player
    virtual ClientObject *getPlayerCreature();
    virtual ClientObject *getPlayerBank();                                                          // the object in the player's "bank" slot, null without one
    virtual const std::vector<std::string> &getPlayerCommands();                                    // the commands of the player (empty without a player object)
    virtual bool playerHasCommand(const std::string &commandName);
    // true when the message was handed to the controller of the player creature (false without a player or a controller: the original then sends nothing)
    virtual bool sendProgramming(const Programming &programming);

    static SwgCuiDroidCommandHost &get();
    static void setHost(SwgCuiDroidCommandHost *host);
    static void unimplemented(const char *what);
};

#endif
