// DroidProgramSizeManager.cpp -- see DroidProgramSizeManager.h.
#include "DroidProgramSizeManager.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "InstallTimer.h"

#include <map>
#include <set>

namespace
{
    bool s_installed = false;
    std::map<std::string, int> s_droidProgramSizes;
    std::set<std::string> s_programmableDroids;
    const std::string s_droidCommandProgramSizeFile("datatables/space_command/droid_program_size.iff");
    const std::string s_programmableDroidsFile("datatables/space_command/programmable_droids.iff");
}

void DroidProgramSizeManager::install()
{
    InstallTimer const installTimer("DroidProgramSizeManager::install");

    s_installed = true;
    ExitChain::add(DroidProgramSizeManager::remove, "DroidProgramSizeManager::remove", 0, false);

    s_droidProgramSizes.clear();
    DataTable *table = DataTableManager::getTable(s_droidCommandProgramSizeFile, true);
    if (table)
    {
        int const numRows = table->getNumRows();
        for (int i = 0; i < numRows; ++i)
        {
            std::string const &programName = table->getStringValue("program_name", i);
            int const size = table->getIntValue("program_size", i);
            s_droidProgramSizes[programName] = size;
        }
        DataTableManager::close(s_droidCommandProgramSizeFile);
    }

    s_programmableDroids.clear();
    table = DataTableManager::getTable(s_programmableDroidsFile, true);
    if (table)
    {
        int const numRows = table->getNumRows();
        for (int i = 0; i < numRows; ++i)
            s_programmableDroids.insert(table->getStringValue("object_template", i));
        DataTableManager::close(s_programmableDroidsFile);
    }
}

void DroidProgramSizeManager::remove()
{
    s_droidProgramSizes.clear();
    s_programmableDroids.clear();
    s_installed = false;
}

int DroidProgramSizeManager::getDroidProgramSize(std::string const &droidProgramCommandName)
{
    std::map<std::string, int>::const_iterator const it = s_droidProgramSizes.find(droidProgramCommandName);
    return it == s_droidProgramSizes.end() ? 0 : it->second;
}

bool DroidProgramSizeManager::isDroidProgrammable(std::string const &droidControlDeviceTemplateName)
{
    return s_programmableDroids.find(droidControlDeviceTemplateName) != s_programmableDroids.end();
}

bool DroidProgramSizeManager::isInstalled() { return s_installed; }
int DroidProgramSizeManager::getNumberOfPrograms() { return static_cast<int>(s_droidProgramSizes.size()); }
int DroidProgramSizeManager::getNumberOfProgrammableDroids() { return static_cast<int>(s_programmableDroids.size()); }
const char *DroidProgramSizeManager::getProgramSizeFileName() { return s_droidCommandProgramSizeFile.c_str(); }
const char *DroidProgramSizeManager::getProgrammableDroidsFileName() { return s_programmableDroidsFile.c_str(); }
