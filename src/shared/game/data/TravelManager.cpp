// TravelManager.cpp -- see TravelManager.h.
#include "TravelManager.h"

#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "UtilityDiag.h"

#include <algorithm>

namespace
{
    std::vector<std::string> s_planetNames;
    std::vector<TravelManager::Route> s_routes;
    bool s_installed = false;
    bool s_reportFlag = false;
    void removeAtExit() { TravelManager::remove(); }
}

void TravelManager::install()
{
    s_installed = true;
    load("datatables/travel/travel.iff");
    // DebugFlags::registerFlag(&s_reportFlag, "SharedGame", "reportTravelManager"): the debug flag system is not reconstructed;
    // the flag keeps its default (false) and gates nothing in the binary's release build.
    ExitChain::add(removeAtExit, "TravelManagerNamespace::remove");
}

void TravelManager::remove()
{
    s_installed = false;
}

bool TravelManager::isInstalled() { return s_installed; }
bool TravelManager::getReportFlag() { return s_reportFlag; }
const std::vector<TravelManager::Route> &TravelManager::getRoutes() { return s_routes; }

int TravelManager::getNumberOfPlanets() { return static_cast<int>(s_planetNames.size()); }

bool TravelManager::getPlanetName(int planetIndex, std::string &planetName)
{
    if (planetIndex < 0 || planetIndex >= getNumberOfPlanets())
        return false;
    planetName = s_planetNames[static_cast<size_t>(planetIndex)];
    return true;
}

bool TravelManager::getPlanetIndex(const std::string &planetName, int &planetIndex)
{
    for (size_t i = 0; i < s_planetNames.size(); ++i)
    {
        if (s_planetNames[i] == planetName)
        {
            planetIndex = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

bool TravelManager::getPlanetSingleHopCost(const std::string &planetName1, const std::string &planetName2, int &planetCost)
{
    int index1 = 0, index2 = 0;
    if (!getPlanetIndex(planetName1, index1) || !getPlanetIndex(planetName2, index2))
        return false;
    if (index2 < index1)
        std::swap(index1, index2);
    for (size_t i = 0; i < s_routes.size(); ++i)
    {
        if (s_routes[i].planet1 == index1 && s_routes[i].planet2 == index2)
        {
            planetCost = s_routes[i].cost;
            return true;
        }
    }
    return false;
}

bool TravelManager::getAdjacentPlanets(const std::string &planetName, std::set<std::string> &planetList)
{
    int index = 0;
    if (!getPlanetIndex(planetName, index))
        return false;
    planetList.clear();
    planetList.insert(planetName);
    for (size_t i = 0; i < s_routes.size(); ++i)
    {
        if (s_routes[i].planet1 == index)
            planetList.insert(s_planetNames[static_cast<size_t>(s_routes[i].planet2)]);
        if (s_routes[i].planet2 == index)
            planetList.insert(s_planetNames[static_cast<size_t>(s_routes[i].planet1)]);
    }
    return true;
}

void TravelManager::load(const std::string &fileName)
{
    s_planetNames.clear();
    s_routes.clear();

    Iff iff;
    if (!IffSource::open(fileName, iff, true))
        return;
    DataTable table;
    table.load(iff);

    const int columns = table.getNumColumns();
    for (int column = 1; column < columns; ++column)
        s_planetNames.push_back(table.getColumnName(column));

    // Both planet indices live in function-scope stack slots ([ebp-0x24] / [ebp-0x20]) that the binary never re-initialises
    // writes them only on a match, so a row planet that is not a column name keeps the PREVIOUS row's (possibly swapped) index. The
    // binary leaves them uninitialised before the first row; 0 stands in for that indeterminate value.
    int planetIndex1 = 0;
    int planetIndex2 = 0;
    const int rows = table.getNumRows();
    for (int row = 0; row < rows; ++row)
    {
        const std::string planetName1 = table.getStringValue(0, row);
        getPlanetIndex(planetName1, planetIndex1);               // result unchecked in the binary
        for (int column = 1; column < columns; ++column)
        {
            const int cost = table.getIntValue(column, row);
            if (cost == 0)
                continue;
            const std::string &planetName2 = table.getColumnName(column);
            getPlanetIndex(planetName2, planetIndex2);
            int existing = 0;
            if (!getPlanetSingleHopCost(planetName1, planetName2, existing))
            {
                if (planetIndex2 < planetIndex1)
                    std::swap(planetIndex1, planetIndex2);        // writes back to the row's planet1 (persisting quirk, see header)
                Route route;
                route.planet1 = planetIndex1;
                route.planet2 = planetIndex2;
                route.cost = cost;
                s_routes.push_back(route);
            }
        }
    }
}
