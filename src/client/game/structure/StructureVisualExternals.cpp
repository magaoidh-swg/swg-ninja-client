// StructureVisualExternals.cpp -- see StructureVisualExternals.h.
#include "StructureVisualExternals.h"

#include "AppearanceTemplateList.h"
#include "ObjectExternals.h"

namespace
{
    bool defaultTerrainIsAvailable()
    {
        // the unbound seam, not a missing terrain: say so instead of silently skipping the terrain following
        ObjectExternals::unimplemented("TerrainObject::getConstInstance is not bound: the structure outline objects ignore the terrain");
        return false;
    }
    float defaultTerrainGetChunkWidth()
    {
        ObjectExternals::unimplemented("TerrainObject::getChunkWidthInMeters: the structure outline has no lot size");
        return 0.0f;
    }
    bool defaultTerrainGetHeight(const Vector &, float &)
    {
        ObjectExternals::unimplemented("TerrainObject::getHeight: the structure outline does not follow the terrain");
        return false;
    }
    Appearance *defaultCreateAppearance(const char *fileName) { return AppearanceTemplateList::createAppearance(fileName); }
    void defaultAddObjectNotifications(Object &)
    {
        ObjectExternals::unimplemented("RenderWorld::addObjectNotifications: the structure outline objects are not given render notifications");
    }
    Appearance *defaultCreateRibbonAppearance(const std::vector<Vector> &, float, const float[4], bool)
    {
        ObjectExternals::unimplemented("RibbonAppearance: the structure outline has no ribbon");
        return 0;
    }
    void defaultGetRibbonPoints(const Appearance &, std::vector<Vector> &) {}
    void defaultSetRibbonPoints(Appearance &, const std::vector<Vector> &) {}

    StructureVisualExternals::Hooks makeDefaults()
    {
        StructureVisualExternals::Hooks h;
        h.terrainIsAvailable = &defaultTerrainIsAvailable;
        h.terrainGetChunkWidth = &defaultTerrainGetChunkWidth;
        h.terrainGetHeight = &defaultTerrainGetHeight;
        h.createAppearance = &defaultCreateAppearance;
        h.renderWorldAddObjectNotifications = &defaultAddObjectNotifications;
        h.createRibbonAppearance = &defaultCreateRibbonAppearance;
        h.getRibbonPoints = &defaultGetRibbonPoints;
        h.setRibbonPoints = &defaultSetRibbonPoints;
        return h;
    }

    StructureVisualExternals::Hooks &storage()
    {
        static StructureVisualExternals::Hooks s_hooks = makeDefaults();
        return s_hooks;
    }
}

StructureVisualExternals::Hooks &StructureVisualExternals::hooks() { return storage(); }
void StructureVisualExternals::resetHooks() { storage() = makeDefaults(); }
