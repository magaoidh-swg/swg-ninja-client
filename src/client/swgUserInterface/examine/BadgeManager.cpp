// BadgeManager.cpp -- see BadgeManager.h.
#include "BadgeManager.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "StringId.h"

#include <map>

const char *const BadgeManager::DefaultTableName = "datatables/badge/badge_map.iff";

namespace
{
    const char *const cs_descriptionTable = "badge_d";
    const char *const cs_nameTable = "badge_n";

    bool s_installed = false;
    std::map<int, std::string> s_keys;
    std::map<Unicode::String, bool> s_shown;

    std::vector<Unicode::String> collect(const std::vector<uint32_t> &words, const char *table)
    {
        std::vector<Unicode::String> result;
        if (words.size() != static_cast<size_t>(BadgeManager::WordCount))      // the original tests the byte size of the vector against 0x3c
            return result;
        int index = 0;
        for (size_t word = 0; word < words.size(); ++word)
            for (int bit = 0; bit < 32; ++bit, ++index)
            {
                if ((words[word] & (1u << bit)) == 0)
                    continue;
                const std::map<int, std::string>::const_iterator found = s_keys.find(index);
                if (found == s_keys.end())
                    continue;
                result.push_back(StringId(std::string(table), found->second).localize());
            }
        return result;
    }
}

void BadgeManager::install(const char *tableName)
{
    s_installed = true;
    const DataTable *const dataTable = DataTableManager::getTable(std::string(tableName), true);
    if (!dataTable)
    {
        Warning("could not load data table [%s]", tableName);
        return;
    }
    const int rows = dataTable->getNumRows();
    for (int row = 0; row < rows; ++row)
    {
        const int index = dataTable->getIntValue(0, row);
        const std::string &key = dataTable->getStringValue(1, row);
        s_keys.insert(std::make_pair(index, key));

        const Unicode::String description = StringId(std::string(cs_descriptionTable), key).localize();
        const bool shown = dataTable->getIntValue(4, row) != 0;
        s_shown.insert(std::make_pair(description, shown));
    }
}

void BadgeManager::remove()
{
    s_keys.clear();
    s_shown.clear();
    s_installed = false;
}

bool BadgeManager::isInstalled()
{
    return s_installed;
}

std::vector<Unicode::String> BadgeManager::getBadgeNames(const std::vector<uint32_t> &words)
{
    return collect(words, cs_nameTable);
}

std::vector<Unicode::String> BadgeManager::getBadgeDescriptions(const std::vector<uint32_t> &words)
{
    return collect(words, cs_descriptionTable);
}

bool BadgeManager::isBadgeShown(const Unicode::String &description)
{
    const std::map<Unicode::String, bool>::const_iterator found = s_shown.find(description);
    return found != s_shown.end() ? found->second : false;
}

size_t BadgeManager::getBadgeCount()
{
    return s_keys.size();
}

bool BadgeManager::findBadgeKey(int index, std::string &key)
{
    const std::map<int, std::string>::const_iterator found = s_keys.find(index);
    if (found == s_keys.end())
        return false;
    key = found->second;
    return true;
}
