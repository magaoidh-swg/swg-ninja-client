// RadialMenuRanges.cpp -- see RadialMenuRanges.h.
#include "RadialMenuRanges.h"

#include "DataTable.h"
#include "DataTableManager.h"

#include <cstdio>
#include <map>
#include <string>

namespace
{
    const char *const cs_tableName = "datatables/player/radial_menu.iff";    // s_datatables_player_radial_menu_if_018e344c

    bool s_loaded = false;
    std::map<int, float> s_ranges;                                          // row index -> column 1
    struct CommandEntry { std::string command; bool flag; };                // the row's name at +0x18 (column 2) and flag at +0x24 (column 3 != 0) of the same node
    std::map<int, CommandEntry> s_commands;
}

void RadialMenuRanges::loadFromTable(const DataTable &table)
{
    s_loaded = true;
    s_ranges.clear();
    s_commands.clear();
    const int rows = table.getNumRows();
    const bool hasCommands = table.getNumColumns() > 3;
    for (int row = 0; row < rows; ++row)
    {
        s_ranges[row] = table.getFloatValue(1, row);
        if (hasCommands)
        {
            CommandEntry entry;
            entry.command = table.getStringValue(2, row);
            entry.flag = table.getIntValue(3, row) != 0;
            s_commands[row] = entry;
        }
    }
}

void RadialMenuRanges::load()
{
    s_loaded = true;
    s_ranges.clear();
    const DataTable *const table = DataTableManager::getTable(cs_tableName, true);
    if (!table)
    {
        std::fprintf(stderr, "WARNING: Data file %s not available\n", cs_tableName);   // Warning
        return;
    }
    loadFromTable(*table);
}

bool RadialMenuRanges::getRangeForMenuType(int menuType, float &range)
{
    if (!s_loaded)
        load();
    const std::map<int, float>::const_iterator it = s_ranges.find(menuType);
    if (it == s_ranges.end())
        return false;
    range = it->second;
    return true;
}

bool RadialMenuRanges::getCommandForMenuType(int menuType, std::string &command, bool &passesTarget)
{
    if (!s_loaded)
        load();
    const std::map<int, CommandEntry>::const_iterator it = s_commands.find(menuType);
    if (it == s_commands.end())
        return false;
    command = it->second.command;
    passesTarget = it->second.flag;
    return true;
}

int RadialMenuRanges::getRowCount() { return static_cast<int>(s_ranges.size()); }

void RadialMenuRanges::reset()
{
    s_loaded = false;
    s_ranges.clear();
    s_commands.clear();
}
