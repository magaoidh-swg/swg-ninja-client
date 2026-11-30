// CuiSoundManager.cpp -- see CuiSoundManager.h.
#include "CuiSoundManager.h"

#include "Audio.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "Fatal.h"

namespace
{
    bool s_installed = false;
    std::map<std::string, std::string> s_pathMap;
    const std::string s_emptyString;
}

const char *const CuiSoundManager::SoundTableName = "datatables/player/sounds.iff";

void CuiSoundManager::install()
{
    s_installed = true;

    const std::string tableName(SoundTableName);
    DataTable *const table = DataTableManager::getTable(tableName, true);
    if (!table)
    {
        Warning("could not load data table [%s]", tableName.c_str());
        return;
    }

    const int numRows = table->getNumRows();
    for (int i = 0; i < numRows; ++i)
    {
        const std::string &name = table->getStringValue(0, i);
        const std::string &path = table->getStringValue(1, i);
        s_pathMap.insert(std::make_pair(name, path));         // an existing name keeps its first path (std::map::insert)
    }
    DataTableManager::close(tableName);
}

bool CuiSoundManager::isInstalled()
{
    return s_installed;
}

void CuiSoundManager::remove()
{
    s_installed = false;
    s_pathMap.clear();
}

const std::string &CuiSoundManager::findSoundPath(const std::string &name)
{
    if (!s_installed)
        install();
    if (!name.empty())
    {
        const std::map<std::string, std::string>::const_iterator it = s_pathMap.find(name);
        if (it != s_pathMap.end())
            return it->second;
    }
    return s_emptyString;
}

void CuiSoundManager::play(const std::string &name)
{
    if (!s_installed)
        install();
    const std::string &path = findSoundPath(name);
    if (!path.empty())
        Audio::playSound(path.c_str(), static_cast<const AudioCell *>(nullptr));
    else
        Warning("CuiSoundManager: No path exists for sound name [%s]", name.c_str());
}

void CuiSoundManager::restart(const std::string &name)
{
    if (!s_installed)
        install();
    const std::string &path = findSoundPath(name);
    if (!path.empty())
        Audio::restartSound(path.c_str(), nullptr, 0.0f);
    else
        Warning("CuiSoundManager: No path exists for sound name [%s]", name.c_str());
}
