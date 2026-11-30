// ClientCommandTables.cpp -- see ClientCommandTables.h.
#include "ClientCommandTables.h"

#include "CommandTable.h"
#include "DataTable.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffSource.h"

namespace
{
    // the "tableFilename" column of a list file; the names that exist are appended
    void appendList(const char *listFile, std::vector<std::string> &files)
    {
        Iff iff;
        if (!IffSource::open(listFile, iff, true))                 // table, name, true
            return;
        DataTable table;
        table.load(iff);
        const int rows = table.getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            const std::string name = table.getStringValue("tableFilename", row);      // "tableFilename"
            if (name.empty())
                continue;
            if (IffSource::exists(name))                                               // TreeFile::exists
                files.push_back(name);
            else
                Warning("'%s' from command table list '%s' is not a valid command table.", name.c_str(), listFile);
        }
    }
}

std::vector<std::string> ClientCommandTables::getTableFiles(bool space)
{
    std::vector<std::string> files;
    appendList("datatables/command/command_tables_shared.iff", files);
    appendList("datatables/command/command_tables_client.iff", files);
    if (!space)
    {
        appendList("datatables/command/command_tables_shared_ground.iff", files);
        appendList("datatables/command/command_tables_client_ground.iff", files);
    }
    else
    {
        appendList("datatables/command/command_tables_shared_space.iff", files);
        appendList("datatables/command/command_tables_client_space.iff", files);
    }
    return files;
}

int ClientCommandTables::load(bool space)
{
    if (!IffSource::isAvailable())
        return -1;                                                 // no file provider (tests): the tables stay as they are
    const std::vector<std::string> files = getTableFiles(space);
    CommandTable::loadCommandTables(files);
    return static_cast<int>(CommandTable::getCommandMap().size());
}
