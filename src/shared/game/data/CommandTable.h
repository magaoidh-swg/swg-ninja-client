// CommandTable.h -- client command table: command CRC -> Command, loaded from the datatables/command/command_tables_*.iff list.
//
#ifndef SWG_SHARED_GAME_DATA_COMMANDTABLE_H
#define SWG_SHARED_GAME_DATA_COMMANDTABLE_H

#include "Command.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

class DataTable;

class CommandTable
{
public:
    typedef std::map<uint32_t, Command> CommandMap;

    static void loadCommandTables(const std::vector<std::string> &commandTableFilenames);
    static void addCppFunction(const std::string &funcName, Command::CppFunc func);
    static const Command &getCommand(uint32_t commandHash);
    static const CommandMap &getCommandMap();
    static const Command &getNullCommand();
    static Command::CppFunc lookupCppFunc(const std::string &funcName);
    static void loadCommandRow(const DataTable &table, int row);
    static void clear();                                                                      // test support (not in the binary)
};

#endif
