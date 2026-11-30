// CuiPoiManager.cpp -- see CuiPoiManager.h.
#include "CuiPoiManager.h"

#include "ClientWaypointObject.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "Fatal.h"

#include <cstdio>

namespace
{
    CuiPoiManager::Host *s_host = nullptr;
    bool s_installed = false;
    bool s_fatalOnBadPoiEntry = true;
    bool s_loaded = false;
    std::vector<ClientWaypointObject *> s_poiWaypoints;
    const std::string s_tableName("datatables/clientpoi/clientpoi.iff");

    struct NullHost : CuiPoiManager::Host
    {
        ClientWaypointObject *createClientWaypoint(const Unicode::String &, const std::string &, const Vector &, const std::string &, bool, const char *, bool) override { return nullptr; }
        void setDescription(ClientWaypointObject &, const StringId &) override {}
        bool getFatalOnBadPoiEntry() override { return true; }
        void destroyWaypoint(ClientWaypointObject *) override {}
    };

    CuiPoiManager::Host &host()
    {
        static NullHost nullHost;
        if (!s_host)
        {
            static bool reported = false;
            if (!reported)
            {
                reported = true;
                std::fputs("UNIMPLEMENTED: CuiPoiManager: no Host installed (CuiPoiManager::setHost)\n", stderr);
            }
            return nullHost;
        }
        return *s_host;
    }
}

void CuiPoiManager::setHost(Host *h) { s_host = h; }
CuiPoiManager::Host *CuiPoiManager::getHost() { return s_host; }

void CuiPoiManager::install()
{
    s_installed = true;
    s_fatalOnBadPoiEntry = host().getFatalOnBadPoiEntry();
}

void CuiPoiManager::remove()
{
    clearData();
    s_installed = false;
}

bool CuiPoiManager::isInstalled() { return s_installed; }
bool CuiPoiManager::isLoadedForTest() { return s_loaded; }
bool CuiPoiManager::getFatalOnBadPoiEntryForTest() { return s_fatalOnBadPoiEntry; }
const char *CuiPoiManager::getTableName() { return s_tableName.c_str(); }

void CuiPoiManager::clearData()
{
    for (std::vector<ClientWaypointObject *>::iterator i = s_poiWaypoints.begin(); i != s_poiWaypoints.end(); ++i)
        host().destroyWaypoint(*i);                          // (**vtable)(1): the virtual deleting destructor
    s_poiWaypoints.clear();
    s_loaded = false;
}

void CuiPoiManager::loadData()
{
    const DataTable *const fileTable = DataTableManager::getTable(s_tableName, true);
    if (!fileTable)
    {
        Warning("CuiPoiManager::loadData failed for data table [%s]", s_tableName.c_str());
        return;
    }

    const int numRows = fileTable->getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        const std::string &name = fileTable->getStringValue(0, row);
        const std::string &desc = fileTable->getStringValue(1, row);
        const std::string &planet = fileTable->getStringValue(2, row);
        const std::string &appearance = fileTable->getStringValue(3, row);
        const float x = fileTable->getFloatValue(4, row);
        const float y = fileTable->getFloatValue(5, row);
        const float z = fileTable->getFloatValue(6, row);

        ClientWaypointObject *const waypoint =
            host().createClientWaypoint(StringId(name).localize(), planet, Vector(x, y, z), std::string("yellow"), false, appearance.c_str(), true);
        if (waypoint)
        {
            host().setDescription(*waypoint, StringId(desc));
            s_poiWaypoints.push_back(waypoint);
        }
    }

    s_loaded = true;
}

const std::vector<ClientWaypointObject *> &CuiPoiManager::getData()
{
    if (!s_loaded)
        loadData();
    return s_poiWaypoints;
}
