// PathfindingEnums.h -- sharedPathfinding enumerations.
#ifndef SWG_SHARED_PATHFINDING_PATHFINDINGENUMS_H
#define SWG_SHARED_PATHFINDING_PATHFINDINGENUMS_H

enum PathGraphType
{
    PGT_Cell,
    PGT_Building,
    PGT_City,
    PGT_None
};

enum PathNodeType
{
    PNT_CellPortal = 0,
    PNT_CellWaypoint = 1,
    PNT_CellPOI = 2,
    PNT_BuildingEntrance = 3,
    PNT_BuildingCell = 4,
    PNT_BuildingPortal = 5,
    PNT_CityBuildingEntrance = 6,
    PNT_CityWaypoint = 7,
    PNT_CityPOI = 8,
    PNT_CityBuilding = 9,
    PNT_CityEntrance = 10,
    PNT_BuildingCellPart = 11,
    PNT_Invalid = 12
};

enum PathBuildResult
{
    PBR_OK,
    PBR_Unreachable,
    PBR_Incomplete
};

#endif
