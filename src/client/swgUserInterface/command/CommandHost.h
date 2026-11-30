// CommandHost.h -- the seams of the command browser and the macro editor to neighbours that this package cannot link (the message queue manager lives in
// swgUserInterface/core, which links this package).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMAND_COMMANDHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMAND_COMMANDHOST_H

#include "Unicode.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace CommandHost
{
    struct Services
    {
        // CuiMessageQueueManager::findInputMapCommandText: the text of the input map command named `commandName` ("CMD_..." names); false when there is none.
        // SwgCuiCommandBrowser::selectCommandString uses it to turn a toolbar slot's CMD_ name into the command line.  Not installed: the text is used as it is.
        std::function<bool(const std::string &commandName, std::string &text)> findInputMapCommandText;
        // the commands (abilities) of the local player: Game::getPlayerCreature -> getPlayerObject -> the command list at +0x2ac;
        // null = the player has no creature (the "abilities" lists stay empty).  Not installed: Game::getPlayerObject()->getCommands().
        std::function<const std::vector<std::string> *()> getPlayerCommands;
        // the chatter phrases of the "chatter" tab: the sorted "command" column of datatables/player/chatter_speech.iff (after built it).
        // Not installed: ChatterSpeech::getCommands() reads the data table itself.
        std::function<const std::vector<std::string> &()> getChatterSpeechCommands;
    };

    Services &services();
    void reset();
    void reportUnimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();
}

namespace ChatterSpeech
{
    // the "command" column of DataTableManager::getTable("datatables/player/chatter_speech.iff"), the strings sorted; loaded on first use
    const std::vector<std::string> &getCommands();
    void reload();                                  // forgets the cached list (test support)
}

#endif
