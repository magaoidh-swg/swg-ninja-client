// ClientCommandTables.h -- the load of the command tables that Game::setScene performs for every scene.
//
#ifndef SWG_CLIENT_GAME_COMMAND_CLIENTCOMMANDTABLES_H
#define SWG_CLIENT_GAME_COMMAND_CLIENTCOMMANDTABLES_H

#include <string>
#include <vector>

namespace ClientCommandTables
{
    // the table files of a scene kind, in load order (the list files are read through IffSource)
    std::vector<std::string> getTableFiles(bool space);
    // CommandTable::loadCommandTables: loads them; the number of commands in the table afterwards (-1: no file provider, nothing was loaded)
    int load(bool space);
}

#endif
