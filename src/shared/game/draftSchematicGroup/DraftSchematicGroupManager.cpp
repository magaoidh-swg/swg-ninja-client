// DraftSchematicGroupManager.cpp -- see DraftSchematicGroupManager.h.
#include "DraftSchematicGroupManager.h"

#include "ConfigSharedGame.h"
#include "Crc.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <map>

namespace
{
    typedef std::map<std::string, DraftSchematicGroupManager::SchematicVector> GroupMapping;

    GroupMapping s_groupMapping;
    bool s_installed = false;

    void install()
    {
        if (s_installed)
            return;
        s_installed = true;

        const std::string &path = ConfigSharedGame::getSchematicGroupDataTable();
        const DataTable *const table = DataTableManager::getTable(path, true);
        if (!table)
        {
            WarningStrictFatal("Cannot load schematic group datatable [%s]", path.c_str());
            return;
        }

        const int numRows = table->getNumRows();
        for (int i = 0; i < numRows; ++i)
        {
            const std::string &group = table->getStringValue(0, i);
            const std::string &schematic = table->getStringValue(1, i);

            // rfind('/') -> pos (npos when there is no slash, which makes pos + 1 == 0)
            const std::string::size_type slash = schematic.rfind('/');
            const std::string::size_type split = (slash == std::string::npos) ? 0 : slash + 1;
            const std::string sharedSchematic = schematic.substr(0, split) + "shared_" + schematic.substr(split);   // x2, "shared_"

            const uint32_t serverCrc = Crc::calculate(schematic.c_str());
            const uint32_t sharedCrc = Crc::calculate(sharedSchematic.c_str());
            const std::pair<uint32_t, uint32_t> crc(serverCrc, sharedCrc);

            DraftSchematicGroupManager::SchematicVector &sv = s_groupMapping[Unicode::toLower(group)];   // map::operator

            if (std::find(sv.begin(), sv.end(), crc) != sv.end())
                WarningStrictFatal("DraftSchematicGroupManager group [%s] schematic [%s] appears multiple times", group.c_str(), schematic.c_str());

            sv.push_back(crc);
        }
    }
}

void DraftSchematicGroupManager::getGroups(StringVector &sv)
{
    if (!s_installed)
        install();

    for (GroupMapping::const_iterator it = s_groupMapping.begin(); it != s_groupMapping.end(); ++it)
        sv.push_back(it->first);
}

bool DraftSchematicGroupManager::getSchematicsForGroup(const std::string &group, SchematicVector &sv)
{
    if (!s_installed)
        install();

    const GroupMapping::const_iterator it = s_groupMapping.find(Unicode::toLower(group));
    if (it == s_groupMapping.end())
        return false;

    sv = it->second;
    return true;
}

void DraftSchematicGroupManager::resetForTesting()
{
    s_groupMapping.clear();
    s_installed = false;
}

bool DraftSchematicGroupManager::isInstalledForTesting()
{
    return s_installed;
}
