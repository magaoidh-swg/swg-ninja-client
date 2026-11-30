// CommandHost.cpp -- see CommandHost.h.
#include "CommandHost.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "Log.h"

#include <algorithm>

namespace
{
    CommandHost::Services s_services;
    std::set<std::string> s_reports;

    std::vector<std::string> &chatterList()
    {
        static std::vector<std::string> s_list;               // the vector is built by once, at the manager install
        return s_list;
    }
    bool s_chatterLoaded = false;
}

CommandHost::Services &CommandHost::services() { return s_services; }

void CommandHost::reset()
{
    s_services = Services();
    s_reports.clear();
}

void CommandHost::reportUnimplemented(const char *what)
{
    if (s_reports.insert(what).second)
        Log::write("UNIMPLEMENTED: %s", what);
}

const std::set<std::string> &CommandHost::unimplementedReports() { return s_reports; }
void CommandHost::clearUnimplementedReports() { s_reports.clear(); }

// the "command" column of the chatter speech table, sorted ascending (the original sorts the strings with std::sort)
const std::vector<std::string> &ChatterSpeech::getCommands()
{
    if (!s_chatterLoaded)
    {
        s_chatterLoaded = true;
        chatterList().clear();
        DataTable *const table = DataTableManager::getTable("datatables/player/chatter_speech.iff", true);
        if (!table)
            Warning("could not load data table: %s", "datatables/player/chatter_speech.iff");
        else
        {
            const int rows = table->getNumRows();
            for (int row = 0; row < rows; ++row)
                chatterList().push_back(table->getStringValue(std::string("command"), row));
            std::sort(chatterList().begin(), chatterList().end());
        }
    }
    return chatterList();
}

void ChatterSpeech::reload()
{
    s_chatterLoaded = false;
    chatterList().clear();
}
