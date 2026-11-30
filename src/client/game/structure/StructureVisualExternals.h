// StructureVisualExternals.h -- the seams between the structure outline objects of this library (ClientPathObject, ClientBattlefieldMarkerOutlineObject,
// ClientStructureFootprintObject) and the neighbouring libraries that are NOT part of it.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_STRUCTUREVISUALEXTERNALS_H
#define SWG_CLIENT_GAME_STRUCTURE_STRUCTUREVISUALEXTERNALS_H

#include "Vector.h"

#include <vector>

class Appearance;
class Object;

namespace StructureVisualExternals
{
    struct Hooks
    {
        // TerrainObject::getConstInstance != NULL
        bool (*terrainIsAvailable)();
        // TerrainObject::getChunkWidthInMeters (the terrain appearance's slot 0xe8): the edge length of a lot
        float (*terrainGetChunkWidth)();
        // TerrainObject::getHeight(position_w, height) (the terrain appearance's slot 0xb8, with a one-position cache): writes `height` and answers true when the
        // terrain has a height there; false leaves `height` untouched
        bool (*terrainGetHeight)(const Vector &position_w, float &height);
        // AppearanceTemplateList::createAppearance(const char *); the default calls the shared object library
        Appearance *(*createAppearance)(const char *fileName);
        // RenderWorld::addObjectNotifications
        void (*renderWorldAddObjectNotifications)(Object &object);
        // RibbonAppearance: operator new + constructor (points, width, color a/r/g/b, closed) -- the appearance that draws a polyline on the ground
        Appearance *(*createRibbonAppearance)(const std::vector<Vector> &points, float width, const float argb[4], bool closed);
        // the RibbonAppearance point list: get, and set (which then rebuilds the ribbon geometry)
        void (*getRibbonPoints)(const Appearance &ribbon, std::vector<Vector> &points);
        void (*setRibbonPoints)(Appearance &ribbon, const std::vector<Vector> &points);
    };

    Hooks &hooks();
    void resetHooks();
}

#endif
