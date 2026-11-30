// ObjectExternals.h -- the seams between sharedObject core (this library) and the neighbouring libraries that are NOT part of it.
//
#ifndef SWG_SHARED_OBJECT_OBJECTEXTERNALS_H
#define SWG_SHARED_OBJECT_OBJECTEXTERNALS_H

#include <cstdint>
#include <vector>

class Object;
class Property;
class CellProperty;
class ContainedByProperty;
class Extent;
class Sphere;
class Vector;
class CrcString;
class Iff;
class BaseClass;
class CustomizationData;
class FloorMesh;
class ObjectTemplate;

namespace ObjectExternals
{
    struct Hooks
    {
        // ---- CellProperty (sharedObject/portal) ----------------------------------------------------------------------
        // returns the static CellProperty::ms_worldCellProperty (NULL until CellProperty::install ran).
        CellProperty *(*getWorldCellProperty)();
        // CellProperty::getOwner: *(cell + 4).  Used by detachFromObject and setParentCell.
        Object *(*cellPropertyGetOwner)(const CellProperty *cell);

        // ---- NetworkIdManager (sharedObject/object) -------------------------------------------------------------------
        void (*networkIdManagerAddObject)(Object *object);
        void (*networkIdManagerRemoveObject)(Object *object);

        // ---- AlterScheduler ---------------------------------------------------------------------------------------------
        void (*alterSchedulerRemoveObject)(Object *object);      // removes the object from every alter list
        void (*alterSchedulerSchedule)(Object *object);          // AlterScheduler::schedule for the topmost world parent
        void (*alterSchedulerSyncChild)(Object *object);         // copies the scheduler time into a scheduled child
        // initialises the new ScheduleData's schedule-time-map iterator to ms_scheduleTimeMap.end
        void (*alterSchedulerInitializeScheduleData)(Object *object);

        // ---- World (bound by installWorldHooks) ---------------------------------------------------------------------------
        bool (*worldIsInstalled)();                          // World::isInstalled
        bool (*worldExistsInWorld)(const Object *object);    // World::existsInWorld (the ms_objectSet std::set lookup)

        // ---- containers / properties --------------------------------------------------------------------------------
        // ContainedByProperty::getContainedBy (Watcher<Object>::getPointer at property + 0x10)
        Object *(*containedByPropertyGetContainedBy)(const ContainedByProperty *property);
        // vtable slot 8 (+0x20) of the property cached at Object+0x88 (cell/portal/slotted/volume), called by Object::alter
        void (*containerPropertyAlter)(Property *property, float time);

        // CustomizationDataProperty (shared customization data), used by Appearance::setOwner
        // CustomizationDataProperty::getCustomizationData: returns the property's CustomizationData with an added reference
        CustomizationData *(*fetchCustomizationDataFromProperty)(Property *customizationDataProperty);
        // reached through the singleton: a new CustomizationData for the owner, reference count 0; NULL when the customization
        // data package is not installed
        CustomizationData *(*customizationDataCreate)(Object *owner);
        // add a reference: the first dword of a CustomizationData is its reference count
        void (*customizationDataFetch)(CustomizationData *data);
        // CustomizationData::release
        void (*releaseCustomizationData)(CustomizationData *data);

        // ---- Extent / ExtentList (shared-collision-extents milestone 1) -------------------------------------------------
        const Extent *(*extentFetch)(const Extent *extent);                  // add a reference, returns the extent
        void (*extentRelease)(const Extent *extent);                         // drops a reference, deletes at <1
        const Extent *(*extentCreateFromIff)(Iff &iff);                      // ExtentList::create(Iff&) + fetch
        void (*extentValidate)(const Extent *extent);                        // vtable slot 16 (+0x40) after loadCollisionExtents
        const Sphere *(*extentGetSphere)(const Extent *extent);              // Appearance::getSphere reads extent + 8
        void (*extentMergeIntoBox)(const Extent *extent, void *axialBoxOut); // Extent::vt[7] (+0x1c): fills an AxialBox (Object::getTangibleExtent)

        // ---- FloorMeshList (portal/collision) -----------------------------------------------------------------------------
        const FloorMesh *(*floorMeshFetch)(const char *name);
        void (*floorMeshRelease)(const FloorMesh *floor);                    // FloorMesh vt[2] at floor+0x18

        // ---- Floor (sharedCollision / floor manager) and sphere polygon overlap, used by CellProperty and Portal ------------------------------------
        // FloorManager::createFloor(floorName, owner, NULL, false); NULL when the floor cannot be loaded or the floor package is absent
        void *(*floorCreate)(const char *floorName, Object *owner);
        // Floor::dropTest: the floor point below/near position (cell space); false when there is none or no floor package
        bool (*floorDropTest)(void *floor, const Vector &position, Vector &outPoint);
        void (*floorDestroy)(void *floor);                           // Floor vtable slot 0 (deleting dtor)
        // Overlap3d::TestSpherePoly: sphere against a convex polygon with the given plane (point + unit normal)
        bool (*overlapSpherePolygon)(const Sphere &sphere, const std::vector<Vector> &polygon, const Vector &planePoint, const Vector &planeNormal);

        // ---- building path graph ------------------------------------------------------------------------------------------------------
        // FloorManager::getPathGraphFactory and, when it is not NULL, the factory called with the iff positioned at the PGRF form of a portal layout
        // PortalPropertyTemplate.  False (the default) means that no factory is installed: the form is skipped like the original does
        bool (*createPathGraph)(Iff &iff, BaseClass *&pathGraph);
        void (*destroyPathGraph)(BaseClass *pathGraph);                      // the deleting destructor (vtable slot 0)

        // ---- terrain / lot manager used by World (sharedTerrain, sharedObject/lot: out of this package) -----------------------------------
        // TerrainObject::getInstance != NULL
        bool (*terrainIsInstalled)();
        // TerrainObject::placeObject(object, alignToTerrain, useTemplateSnap)
        void (*terrainPlaceObject)(Object *object, bool alignToTerrain, bool snap);
        // SharedObjectTemplate::getSnapToTerrain through an ObjectTemplate virtual; false when the template is not a shared object template
        bool (*objectTemplateSnapsToTerrain)(const ObjectTemplate *objectTemplate);
        // new LotManager(16384.0f, 8.0f) and its destruction; NULL when the hook is not installed
        void *(*lotManagerCreate)(float a, float b);
        void (*lotManagerDestroy)(void *lotManager);

        // ---- AsynchronousLoader (sharedFile) --------------------------------------------------------------------------------
        bool (*asynchronousLoaderIsEnabled)();

        // ---- CrashReportInformation (sharedDebug, src/shared/crashReport) ------------------------------------------------------
        // CrashReportInformation::addDynamicText: registers the POINTER of a caller-owned buffer that the caller keeps rewriting
        void (*crashReportAddDynamicText)(const char *text);
    };

    // the hook table (mutable; defaults installed on first use)
    Hooks &hooks();
    // restore every default (test support)
    void resetHooks();
    // point the Extent / ExtentList hooks at src/shared/collision (ObjectCollisionHooks.cpp); ExtentList::install must have run first
    void installCollisionExtentHooks();
    // point the NetworkIdManager / ContainedByProperty / container alter hooks at the classes of this library (ObjectContainerHooks.cpp)
    void installContainerHooks();
    // worldIsInstalled / worldExistsInWorld -> World::isInstalled / World::existsInWorld (ObjectContainerHooks.cpp)
    void installWorldHooks();
    // alterSchedulerRemoveObject / Schedule / SyncChild / InitializeScheduleData -> AlterScheduler (ObjectContainerHooks.cpp)
    void installAlterSchedulerHooks();
    // all of the above (container, network id manager, world, alter scheduler)
    void installSharedObjectHooks();
    // log "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    // whether a text has been logged already (test support)
    bool wasUnimplementedLogged(const char *what);
}

#endif
