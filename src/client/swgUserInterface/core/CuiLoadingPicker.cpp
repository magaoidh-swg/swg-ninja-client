// CuiLoadingPicker.cpp -- see CuiLoadingPicker.h.
#include "CuiLoadingPicker.h"

#include "CuiLoadingManager.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "Random.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiLoadingGround.h"

namespace
{
    bool s_firstLoadingScreenPending = true;        // initialised to 1 in the original
}

std::string CuiLoadingPicker::getTableName(const std::string &planetName, int firstRandom, bool &generic)
{
    generic = false;
    std::string name = planetName;
    if (!SwgCuiCoreHost::isSpaceSceneId(planetName))
    {
        if (planetName.empty() || firstRandom % 3 == 0 || planetName == "tutorial" || planetName == "simple")
        {
            name = "general";
            generic = true;
        }
    }
    return "datatables/loading/" + name + ".iff";
}

bool CuiLoadingPicker::pick(StringId &title, StringId &description, std::string &screenshot)
{
    title.clear();
    screenshot.clear();
    CuiLoadingStages::setGenericLoadingData(false);
    const std::string planetName = CuiLoadingManager::getPlanetName();
    const int firstRandom = Random::random();
    bool generic = false;
    const std::string tableName = getTableName(planetName, firstRandom, generic);
    if (generic)
        CuiLoadingStages::setGenericLoadingData(true);

    DataTable *const table = DataTableManager::getTable(tableName, true);
    if (!table)
    {
        DataTableManager::close(tableName);
        return false;
    }
    const int rows = table->getNumRows();
    if (rows == 0)
    {
        DataTableManager::close(tableName);
        return false;
    }
    int row = Random::random() % rows;
    if (row < 0 || rows <= row)
        row = 0;
    title = StringId(table->getStringValue(0, row));                        // the canonical "table:text" form
    screenshot = table->getStringValue(1, row);
    description = StringId(table->getStringValue(2, row));
    DataTableManager::close(tableName);
    return true;
}

bool CuiLoadingPicker::isFirstLoadingScreenPending() { return s_firstLoadingScreenPending; }
void CuiLoadingPicker::clearFirstLoadingScreenPending() { s_firstLoadingScreenPending = false; }
void CuiLoadingPicker::resetForTesting() { s_firstLoadingScreenPending = true; }
