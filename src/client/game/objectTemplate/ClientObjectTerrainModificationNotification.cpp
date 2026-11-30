// ClientObjectTerrainModificationNotification.cpp -- see ClientObjectTerrainModificationNotification.h.
#include "ClientObjectTerrainModificationNotification.h"

#include "ClientObject.h"
#include "DebugFlags.h"
#include "Fatal.h"
#include "Object.h"
#include "Vector.h"

#include <set>
#include <string>

namespace
{
    void *s_terrainAppearance = nullptr;
    int s_numberOfInstances = 0;
    bool s_debugReport = false;
    std::set<std::string> s_reported;

    void unimplemented(const char *what)
    {
        if (s_reported.insert(what).second)
            FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
    }

    void defaultAddLayer(void *, void *) { unimplemented("ProceduralTerrainAppearance::addLayer: the terrain modification layer is not added (original)"); }
    void defaultRemoveLayer(void *, void *) { unimplemented("ProceduralTerrainAppearance::removeLayer: the terrain modification layer is not removed (original)"); }
    float defaultGenerateHeight(void *, const Vector2d &) { unimplemented("ProceduralTerrainAppearance::generateHeight_expensive: height 0 (original)"); return 0.0f; }
    void defaultPrepareGenerator(void *) { unimplemented("ProceduralTerrainAppearance::prepareGenerator: not run (original)"); }
    void defaultInvalidateRegion(void *, const Rectangle2d &) { unimplemented("ProceduralTerrainAppearance::invalidateRegion (vtable +0x168): the terrain is not rebuilt (original)"); }
    void defaultLayerCalculateExtent(void *) { unimplemented("TerrainGenerator::Layer::calculateExtent: not available (original)"); }
    bool defaultLayerGetExtent(const void *, Rectangle2d &) { unimplemented("TerrainGenerator::Layer extent (+0x52 / +0x54): not available, no region is invalidated (original)"); return false; }
    void defaultLayerSetPosition(void *, const Vector2d &) { unimplemented("TerrainModificationHelper::setPosition: not available (original)"); }
    void defaultLayerSetRotation(void *, float) { unimplemented("TerrainModificationHelper::setRotation: not available (original)"); }
    void defaultLayerSetHeight(void *, float) { unimplemented("TerrainModificationHelper::setHeight: not available (original)"); }

    ClientObjectTerrainModificationNotification::TerrainHooks makeDefaultHooks()
    {
        ClientObjectTerrainModificationNotification::TerrainHooks h = {};
        h.addLayer = &defaultAddLayer;
        h.removeLayer = &defaultRemoveLayer;
        h.generateHeightExpensive = &defaultGenerateHeight;
        h.prepareGenerator = &defaultPrepareGenerator;
        h.invalidateRegion = &defaultInvalidateRegion;
        h.layerCalculateExtent = &defaultLayerCalculateExtent;
        h.layerGetExtent = &defaultLayerGetExtent;
        h.layerSetPosition = &defaultLayerSetPosition;
        h.layerSetRotation = &defaultLayerSetRotation;
        h.layerSetHeight = &defaultLayerSetHeight;
        return h;
    }
    ClientObjectTerrainModificationNotification::TerrainHooks s_hooks = makeDefaultHooks();

    // fpatan(frameK.x, frameK.z) = Vector::theta() of the object's z axis in world space (the x87 instruction itself: its result is not subject to the precision control)
    float thetaOfFrameK(const Transform &o2w)
    {
        const float y = o2w.matrix[0][2];       // +8
        const float x = o2w.matrix[2][2];       // +0x28
        float result = 0.0f;
        __asm
        {
            fld dword ptr [y]
            fld dword ptr [x]
            fpatan
            fstp dword ptr [result]
        }
        return result;
    }

    void *layerOf(Object &object)
    {
        ClientObject *const clientObject = object.asClientObject();      // vtable +0x44
        return clientObject ? clientObject->getLayer() : nullptr;
    }
}

ClientObjectTerrainModificationNotification::TerrainHooks &ClientObjectTerrainModificationNotification::terrainHooks() { return s_hooks; }
void ClientObjectTerrainModificationNotification::resetTerrainHooks() { s_hooks = makeDefaultHooks(); }

void ClientObjectTerrainModificationNotification::install()
{
    DebugFlags::registerFlag(s_debugReport, "ClientGame", "reportBuildingObjectTerrainModificationNotification");   // report routine is empty in the retail build
}

void ClientObjectTerrainModificationNotification::remove() { DebugFlags::unregisterFlag(s_debugReport); }

ClientObjectTerrainModificationNotification &ClientObjectTerrainModificationNotification::getInstance()
{
    static ClientObjectTerrainModificationNotification s_instance;                                            // constructed
    return s_instance;
}

void ClientObjectTerrainModificationNotification::setTerrainAppearance(void *terrainAppearance) { s_terrainAppearance = terrainAppearance; }
void *ClientObjectTerrainModificationNotification::getTerrainAppearance() { return s_terrainAppearance; }
int ClientObjectTerrainModificationNotification::getNumberOfInstances() { return s_numberOfInstances; }
bool ClientObjectTerrainModificationNotification::getDebugReport() { return s_debugReport; }

ClientObjectTerrainModificationNotification::ClientObjectTerrainModificationNotification() : ObjectNotification() {}
ClientObjectTerrainModificationNotification::~ClientObjectTerrainModificationNotification() {}

void ClientObjectTerrainModificationNotification::addToWorld(Object &object) const
{
    ++s_numberOfInstances;
    // the original dereferences unconditionally; a scene whose terrain is gone (ClientWorld::remove deletes the world's objects after the terrain object
    // went, GroundScene::~GroundScene clears the pointer first) has nothing to modify
    if (!s_terrainAppearance)
        return;
    s_hooks.addLayer(s_terrainAppearance, layerOf(object));        // insert the layer into the terrain system
    updateTerrain(object, false, true);
}

void ClientObjectTerrainModificationNotification::removeFromWorld(Object &object) const
{
    --s_numberOfInstances;
    if (!s_terrainAppearance)
        return;
    s_hooks.removeLayer(s_terrainAppearance, layerOf(object));     // remove the layer from the terrain system
    updateTerrain(object, true, false);
}

bool ClientObjectTerrainModificationNotification::positionChanged(Object &object, bool, const Vector &) const
{
    if (object.isInWorld())
        updateTerrain(object, true, true);
    return true;
}

void ClientObjectTerrainModificationNotification::rotationChanged(Object &object, bool) const
{
    if (object.isInWorld())
        updateTerrain(object, false, false);
}

bool ClientObjectTerrainModificationNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    if (object.isInWorld())
        updateTerrain(object, true, true);
    return true;
}

void ClientObjectTerrainModificationNotification::updateTerrain(Object &object, bool updateOldExtent, bool updateNewExtent) const
{
    if (!s_terrainAppearance)
        return;
    void *const layer = layerOf(object);
    const Transform &o2w = object.getTransform_o2w();
    const Vector2d position2d(o2w.matrix[0][3], o2w.matrix[2][3]);

    //-- the extent of the layer before the update
    s_hooks.layerCalculateExtent(layer);
    Rectangle2d oldExtent;
    bool hasOldExtent = false;
    if (updateOldExtent)
        hasOldExtent = s_hooks.layerGetExtent(layer, oldExtent);

    //-- the new position, heading and height of the layer
    s_hooks.layerSetPosition(layer, position2d);
    s_hooks.layerSetRotation(layer, thetaOfFrameK(o2w));
    s_hooks.layerSetHeight(layer, s_hooks.generateHeightExpensive(s_terrainAppearance, position2d));

    //-- prepare the terrain and take the extent after the update
    s_hooks.prepareGenerator(s_terrainAppearance);
    s_hooks.layerCalculateExtent(layer);
    Rectangle2d newExtent;
    bool hasNewExtent = false;
    if (updateNewExtent)
        hasNewExtent = s_hooks.layerGetExtent(layer, newExtent);

    //-- tell the terrain system the old and new extent regions have changed
    if (hasOldExtent)
        s_hooks.invalidateRegion(s_terrainAppearance, oldExtent);
    if (hasNewExtent)
        s_hooks.invalidateRegion(s_terrainAppearance, newExtent);
}
