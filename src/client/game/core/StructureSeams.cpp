// StructureSeams.cpp -- see StructureSeams.h
#include "StructureSeams.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "Colors.h"
#include "Object.h"
#include "RenderWorld.h"
#include "RibbonAppearance.h"
#include "StructureVisualExternals.h"
#include "TerrainObject.h"

namespace
{
    bool terrainIsAvailable() { return TerrainObject::getConstInstance() != nullptr; }

    float terrainGetChunkWidth()
    {
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        return terrain ? terrain->getChunkWidthInMeters() : 0.0f;
    }

    bool terrainGetHeight(const Vector &position_w, float &height)
    {
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        return terrain && terrain->getHeight(position_w, height);
    }

    void addObjectNotifications(Object &object) { RenderWorld::addObjectNotifications(object); }

    // a new RibbonAppearance: point list, width, VectorArgb colour, closed flag
    Appearance *createRibbonAppearance(const std::vector<Vector> &points, float width, const float argb[4], bool closed)
    {
        return new RibbonAppearance(points, width, VectorArgb(argb[0], argb[1], argb[2], argb[3]), closed);
    }

    void getRibbonPoints(const Appearance &ribbon, std::vector<Vector> &points)
    {
        if (const RibbonAppearance *const appearance = dynamic_cast<const RibbonAppearance *>(&ribbon))
            points = appearance->getPointList();
    }

    void setRibbonPoints(Appearance &ribbon, const std::vector<Vector> &points)
    {
        if (RibbonAppearance *const appearance = dynamic_cast<RibbonAppearance *>(&ribbon))
            appearance->setPointList(points);
    }
}

void StructureSeams::bind()
{
    StructureVisualExternals::Hooks &hooks = StructureVisualExternals::hooks();
    hooks.terrainIsAvailable = &terrainIsAvailable;
    hooks.terrainGetChunkWidth = &terrainGetChunkWidth;
    hooks.terrainGetHeight = &terrainGetHeight;
    hooks.renderWorldAddObjectNotifications = &addObjectNotifications;
    hooks.createRibbonAppearance = &createRibbonAppearance;
    hooks.getRibbonPoints = &getRibbonPoints;
    hooks.setRibbonPoints = &setRibbonPoints;
}
