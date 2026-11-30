// ZoneMapSpaceStationTable.cpp -- see ZoneMapSpaceStationTable.h.
#include "ZoneMapSpaceStationTable.h"

#include "AppearanceTemplateList.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "StringId.h"

namespace
{
    std::string s_sceneName;                       // the scene of the loaded data
    ZoneMapSpaceStationTable::DataVector s_data;
}

// The scene name is cached only after the table file was found (an unknown scene is retried on the next call).
void ZoneMapSpaceStationTable::loadForScene(const std::string &sceneName)
{
    if (s_sceneName == sceneName)
        return;

    s_data.clear();

    const std::string fileName = std::string("datatables/space/spacestation/") + sceneName + ".iff";
    if (!AppearanceTemplateList::fileExists(fileName.c_str()))   // TreeFile::exists
        return;

    DataTable *const table = DataTableManager::getTable(fileName, true);
    if (table)
    {
        s_sceneName = sceneName;
        const int numberOfRows = table->getNumRows();
        for (int row = 0; row < numberOfRows; ++row)
        {
            Data data;
            // the label is the "Name" cell, localised through the space/space_mobile_type string table
            const StringId stringId(std::string("space/space_mobile_type"), table->getStringValue(std::string("Name"), row));
            data.m_localizedName = stringId.localize();
            data.m_location.x = table->getFloatValue(std::string("LocationX"), row);
            data.m_location.y = table->getFloatValue(std::string("LocationY"), row);
            data.m_location.z = table->getFloatValue(std::string("LocationZ"), row);
            s_data.push_back(data);
        }
    }
    DataTableManager::close(fileName);
}

const ZoneMapSpaceStationTable::DataVector &ZoneMapSpaceStationTable::getData()
{
    return s_data;
}

void ZoneMapSpaceStationTable::clear()
{
    s_sceneName.clear();
    s_data.clear();
}
