// TravelManager.h -- planet-to-planet shuttle fares, datatables/travel/travel.iff.
//
#ifndef SWG_SHARED_GAME_DATA_TRAVELMANAGER_H
#define SWG_SHARED_GAME_DATA_TRAVELMANAGER_H

#include <set>
#include <string>
#include <vector>

class TravelManager
{
public:
    struct Route { int planet1; int planet2; int cost; };   // planet1 <= planet2 except for the persisted-swap quirk

    static void install();
    static void remove();
    static bool isInstalled();
    static int getNumberOfPlanets();
    static bool getPlanetName(int planetIndex, std::string &planetName);
    static bool getPlanetIndex(const std::string &planetName, int &planetIndex);
    static bool getPlanetSingleHopCost(const std::string &planetName1, const std::string &planetName2, int &planetCost);
    static bool getAdjacentPlanets(const std::string &planetName, std::set<std::string> &planetList);
    static void load(const std::string &fileName);
    static const std::vector<Route> &getRoutes();                                           // test support
    static bool getReportFlag();
};

#endif
