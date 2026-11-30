// SetupSharedPathfinding.cpp -- see SetupSharedPathfinding.h.
#include "SetupSharedPathfinding.h"

#include "ConfigFile.h"
#include "Fatal.h"
#include "Pathfinding.h"
#include "FloorMesh.h"
#include "PortalPropertyTemplate.h"
#include "SimplePathGraph.h"

#include <set>

bool ConfigSharedPathfinding::ms_autoCreateBuildingPathNodes = false;
bool ConfigSharedPathfinding::ms_useCityRegions = true;
bool ConfigSharedPathfinding::ms_jitterCityWaypoints = false;
float ConfigSharedPathfinding::ms_cornerCutDistance = 10.0f;
bool ConfigSharedPathfinding::ms_enableDirtyBoxes = false;
bool ConfigSharedPathfinding::ms_enablePathScrubber = false;

void ConfigSharedPathfinding::install(const ConfigFile &config)
{
    ms_autoCreateBuildingPathNodes = config.getKeyBool("SharedPathfinding", "autoCreateBuildingPathNodes", 0, false);
    ms_useCityRegions = config.getKeyBool("SharedPathfinding", "useCityRegions", 0, true);
    ms_jitterCityWaypoints = config.getKeyBool("SharedPathfinding", "jitterCityWaypoints", 0, false);
    ms_cornerCutDistance = config.getKeyFloat("SharedPathfinding", "cornerCutDistance", 0, 10.0f);
    ms_enableDirtyBoxes = config.getKeyBool("SharedPathfinding", "enableDirtyBoxes", 0, false);
    ms_enablePathScrubber = config.getKeyBool("SharedPathfinding", "enablePathScrubber", 0, false);
    // UNIMPLEMENTED: DebugFlags::registerFlag for the five bool keys (the DebugFlags registry, src/shared/diagnostics/DebugFlags.h, is not called here)
}

void SetupSharedPathfinding::install(const ConfigFile &config)
{
    ConfigSharedPathfinding::install(config);
    Pathfinding::install();
    PortalPropertyTemplate::setExpandBuildingGraphHook(&SetupSharedPathfinding::expandBuildingGraphHook);
}

// the path graph of the cell is the one of its floor mesh
BaseClass *SetupSharedPathfinding::expandBuildingGraphHook(const PortalPropertyTemplate &portalPropertyTemplate, BaseClass *baseBuildingGraph)
{
    const CellPathGraphLookup lookup = [&portalPropertyTemplate](int cellIndex) -> const PathGraph * {
        if (cellIndex < 0 || cellIndex >= portalPropertyTemplate.getNumberOfCells())
            return nullptr;
        const FloorMesh *const floorMesh = portalPropertyTemplate.getCell(cellIndex).getFloorMesh();
        return floorMesh ? static_cast<const PathGraph *>(floorMesh->getPathGraph()) : nullptr;
    };
    return expandBuildingGraph(lookup, baseBuildingGraph);
}

// index of the neighbour of `node` with the given type and key, -1 if there is none
int SetupSharedPathfinding::findNeighbor(PathNode *node, int neighborType, int neighborKey)
{
    const int nodeIndex = node->getIndex();
    PathGraph *graph = node->getGraph();
    const int neighborCount = graph->getEdgeCount(nodeIndex);
    for (int i = 0; i < neighborCount; ++i)
    {
        PathNode *neighbor = graph->getNeighbor(nodeIndex, i);
        if (neighbor->getType() == neighborType && neighbor->getKey() == neighborKey)
            return neighbor->getIndex();
    }
    return -1;
}

// add a BuildingCellPart node for every part of every cell graph of the building
BaseClass *SetupSharedPathfinding::expandBuildingGraph(const CellPathGraphLookup &lookup, BaseClass *baseBuildingGraph)
{
    if (baseBuildingGraph == nullptr)
        return nullptr;

    SimplePathGraph *buildingGraph = static_cast<SimplePathGraph *>(baseBuildingGraph);
    SimplePathGraph::NodeList *newBuildingNodes = new SimplePathGraph::NodeList(buildingGraph->getNodes());
    SimplePathGraph::EdgeList *newBuildingEdges = new SimplePathGraph::EdgeList(buildingGraph->getEdges());

    const int buildingNodeCount = buildingGraph->getNodeCount();
    for (int iBuildingNode = 0; iBuildingNode < buildingNodeCount; ++iBuildingNode)
    {
        PathNode *buildingCellNode = buildingGraph->getNode(iBuildingNode);
        if (buildingCellNode->getType() != PNT_BuildingCell)
            continue;

        const PathGraph *cellGraph = lookup ? lookup(buildingCellNode->getKey()) : nullptr;
        if (cellGraph == nullptr)
            continue;

        const int cellPartCount = cellGraph->getPartCount();
        for (int i = 0; i < cellPartCount; ++i)
        {
            const int partNodeIndex = static_cast<int>(newBuildingNodes->size());
            newBuildingNodes->resize(newBuildingNodes->size() + 1);
            PathNode &partNode = newBuildingNodes->back();
            partNode.setType(PNT_BuildingCellPart);
            partNode.setPosition_p(buildingCellNode->getPosition_p());
            partNode.setKey(buildingCellNode->getKey());
            partNode.setId(i);

            // the portals of the cell that have a portal node in this part of the cell graph
            std::set<int> portalIds;
            for (int j = 0; j < cellGraph->getNodeCount(); ++j)
            {
                const PathNode *cellNode = cellGraph->getNode(j);
                if (cellNode->getPartId() == i && cellNode->getType() == PNT_CellPortal)
                    portalIds.insert(cellNode->getKey());
            }

            // link the part to the BuildingPortal (or BuildingEntrance) neighbour of the cell node for each portal id
            for (std::set<int>::iterator it = portalIds.begin(); it != portalIds.end(); ++it)
            {
                const int portalId = *it;
                int portalNodeIndex = findNeighbor(buildingCellNode, PNT_BuildingPortal, portalId);
                if (portalNodeIndex == -1)
                    portalNodeIndex = findNeighbor(buildingCellNode, PNT_BuildingEntrance, portalId);
                if (portalNodeIndex != -1)
                {
                    newBuildingEdges->push_back(PathEdge(partNodeIndex, portalNodeIndex));
                    newBuildingEdges->push_back(PathEdge(portalNodeIndex, partNodeIndex));
                }
            }

            // and from the cell node to its part node
            newBuildingEdges->push_back(PathEdge(iBuildingNode, partNodeIndex));
        }
    }

    SimplePathGraph *newBuildingGraph = new SimplePathGraph(newBuildingNodes, newBuildingEdges, PGT_None);
    newBuildingGraph->setType(PGT_Building);
    return newBuildingGraph;
}
