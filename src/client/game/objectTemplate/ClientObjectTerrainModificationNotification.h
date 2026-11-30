// ClientObjectTerrainModificationNotification.h -- the object notification that keeps the terrain modification layer of a client object (a flattening / road / lake
// layer carried by e.g. structures) in sync with the object's position and heading.
//
//   static initialiser: constructs ms_instance = ClientObjectTerrainModificationNotification::ClientObjectTerrainModificationNotification
//            (ObjectNotification ctor + vptr) and registers its destructor with atexit
//   install: InstallTimer "ClientObjectTerrainModificationNotification::install" (profiling only)
//            DebugFlags::registerFlag("ClientGame", "reportBuildingObjectTerrainModificationNotification", report routine (empty in the retail build), 0)
//   getInstance, setTerrainAppearance (stores the ProceduralTerrainAppearance)
//   vtable: [0] getPriority [1] addToWorld [2] removeFromWorld [3] positionChanged [4] rotationChanged
//                     [5] positionAndRotationChanged [6..8] base [9] deleting destructor
//   updateTerrain(object, updateOldExtent, updateNewExtent)
// ms_numberOfInstances counts the objects in the world (addToWorld ++, removeFromWorld --).
// The terrain side (ProceduralTerrainAppearance: addLayer, removeLayer, generateHeight_expensive, prepareGenerator, invalidateRegion = vtable
// slot 0x168; TerrainModificationHelper; TerrainGenerator::Layer::calculateExtent with the extent flag at +0x52 and the rectangle at
// +0x54) belongs to the terrain packages and is reached through TerrainHooks (default: UNIMPLEMENTED log, nothing happens).
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTERRAINMODIFICATIONNOTIFICATION_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTERRAINMODIFICATIONNOTIFICATION_H

#include "ObjectNotification.h"
#include "Rectangle2d.h"
#include "Vector2d.h"

class ConfigFile;
class Object;

class ClientObjectTerrainModificationNotification : public ObjectNotification
{
public:
    struct TerrainHooks
    {
        // ProceduralTerrainAppearance (opaque here)
        void (*addLayer)(void *terrainAppearance, void *layer);
        void (*removeLayer)(void *terrainAppearance, void *layer);
        float (*generateHeightExpensive)(void *terrainAppearance, const Vector2d &position);   // float10 result, stored as float by the caller
        void (*prepareGenerator)(void *terrainAppearance);
        void (*invalidateRegion)(void *terrainAppearance, const Rectangle2d &extent); // vtable +0x168
        // TerrainGenerator::Layer (opaque here)
        void (*layerCalculateExtent)(void *layer);
        bool (*layerGetExtent)(const void *layer, Rectangle2d &extent);               // the use-extent flag (+0x52) and the rectangle (+0x54 .. +0x60); false = no extent
        void (*layerSetPosition)(void *layer, const Vector2d &position);              // TerrainModificationHelper
        void (*layerSetRotation)(void *layer, float rotation);
        void (*layerSetHeight)(void *layer, float height);
    };
    static TerrainHooks &terrainHooks();
    static void resetTerrainHooks();

    static void install();                                       // the debug flag only; the profiling timer is not implemented
    static void remove();                                        // unregisters the debug flag
    static ClientObjectTerrainModificationNotification &getInstance();
    static void setTerrainAppearance(void *terrainAppearance);
    static void *getTerrainAppearance();
    static int getNumberOfInstances();
    static bool getDebugReport();

    ClientObjectTerrainModificationNotification();
    virtual ~ClientObjectTerrainModificationNotification();

    virtual void addToWorld(Object &object) const;
    virtual void removeFromWorld(Object &object) const;
    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual void rotationChanged(Object &object, bool dueToParentChange) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;

    void updateTerrain(Object &object, bool updateOldExtent, bool updateNewExtent) const;

private:
    ClientObjectTerrainModificationNotification(const ClientObjectTerrainModificationNotification &);
    ClientObjectTerrainModificationNotification &operator=(const ClientObjectTerrainModificationNotification &);
};

#endif
