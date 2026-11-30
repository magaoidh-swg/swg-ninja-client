// SetupSharedPathfinding.h -- install of the sharedPathfinding library and the building graph expansion.
#ifndef SWG_SHARED_PATHFINDING_SETUPSHAREDPATHFINDING_H
#define SWG_SHARED_PATHFINDING_SETUPSHAREDPATHFINDING_H

#include <functional>

class BaseClass;
class ConfigFile;
class PathGraph;
class PathNode;
class PortalPropertyTemplate;

class ConfigSharedPathfinding
{
public:
    static void install(const ConfigFile &config);
    static bool getAutoCreateBuildingPathNodes() { return ms_autoCreateBuildingPathNodes; }
    static bool getUseCityRegions() { return ms_useCityRegions; }
    static bool getJitterCityWaypoints() { return ms_jitterCityWaypoints; }
    static float getCornerCutDistance() { return ms_cornerCutDistance; }
    static bool getEnableDirtyBoxes() { return ms_enableDirtyBoxes; }
    static bool getEnablePathScrubber() { return ms_enablePathScrubber; }

private:
    static bool ms_autoCreateBuildingPathNodes;
    static bool ms_useCityRegions;
    static bool ms_jitterCityWaypoints;
    static float ms_cornerCutDistance;
    static bool ms_enableDirtyBoxes;
    static bool ms_enablePathScrubber;
};

class SetupSharedPathfinding
{
public:
    // returns the path graph of the floor mesh of building cell `cellIndex`, or null (no floor mesh / no graph)
    typedef std::function<const PathGraph *(int cellIndex)> CellPathGraphLookup;

    static void install(const ConfigFile &config);
    static void remove() {}

    static int findNeighbor(PathNode *node, int neighborType, int neighborKey);
    static BaseClass *expandBuildingGraph(const CellPathGraphLookup &lookup, BaseClass *baseBuildingGraph);
    // as PortalPropertyTemplate::ExpandBuildingGraphHookFunction
    static BaseClass *expandBuildingGraphHook(const PortalPropertyTemplate &portalPropertyTemplate, BaseClass *baseBuildingGraph);
};

#endif
