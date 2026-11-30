// BuildingInteriorLayouts.h -- the interior layout (.ilf) of a client building template, and the BuildingObject hooks that use it.
//
#ifndef SWG_CLIENT_GAME_SNAPSHOT_BUILDINGINTERIORLAYOUTS_H
#define SWG_CLIENT_GAME_SNAPSHOT_BUILDINGINTERIORLAYOUTS_H

class InteriorLayoutReaderWriter;
class Object;
class ObjectTemplate;

namespace BuildingInteriorLayouts
{
    // the reader of the building template (never null for a building template; null for anything else)
    const InteriorLayoutReaderWriter *get(const ObjectTemplate *objectTemplate);
    // CreatureBuildingExternals::buildingGetInteriorLayout / buildingAddInteriorLayout
    const void *getInteriorLayout(const Object &building);
    void addInteriorLayout(Object &building);
    void install();
    void clear();                 // drops every cached reader (tests, scene teardown)
    int getNumberOfCachedLayouts();
}

#endif
