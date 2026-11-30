// ObjectExternals.cpp -- default (UNIMPLEMENTED) implementations of the seams, see ObjectExternals.h.
#include "ObjectExternals.h"
#include "CrashReportInformation.h"
#include "Iff.h"
#include "Sphere.h"
#include "SpherePolygonOverlap.h"
#include "Vector.h"
#include "UtilityDiag.h"

#include <mutex>
#include <set>
#include <string>

namespace
{
    std::mutex s_lock;
    std::set<std::string> s_logged;

    using ObjectExternals::unimplemented;

    CellProperty *defaultGetWorldCellProperty() { return nullptr; }   // returns the (zero) static before CellProperty::install
    Object *defaultCellPropertyGetOwner(const CellProperty *)
    {
        unimplemented("CellProperty::getOwner (*(cell+4)); CellProperty is reconstructed by the portal/cell package");
        return nullptr;
    }
    void defaultNetworkIdManagerAdd(Object *)
    {
        unimplemented("NetworkIdManager::addObject: object is not registered by network id");
    }
    void defaultNetworkIdManagerRemove(Object *)
    {
        unimplemented("NetworkIdManager::removeObject");
    }
    void defaultAlterSchedulerRemove(Object *)
    {
        unimplemented("AlterScheduler::remove");
    }
    void defaultAlterSchedulerSchedule(Object *)
    {
        unimplemented("AlterScheduler::schedule: Object::scheduleForAlter does not reach the scheduler");
    }
    void defaultAlterSchedulerSyncChild(Object *)
    {
        unimplemented("AlterScheduler child time sync");
    }
    void defaultAlterSchedulerInitializeScheduleData(Object *)
    {
        unimplemented("AlterScheduler schedule-time-map iterator initialisation");
    }
    bool defaultAlterSchedulerIsInstalled() { return false; }   // false until AlterScheduler::install has run
    bool defaultAlterSchedulerContainsObject(const Object *) { return false; }
    Object *defaultContainedByGetContainedBy(const ContainedByProperty *)
    {
        unimplemented("ContainedByProperty::getContainedBy");
        return nullptr;
    }
    void defaultContainerPropertyAlter(Property *, float)
    {
        unimplemented("container property alter (vtable slot 8 of the property cached at Object+0x88)");
    }
    CustomizationData *defaultFetchCustomizationDataFromProperty(Property *)
    {
        unimplemented("CustomizationDataProperty::getCustomizationData for Appearance::setOwner");
        return nullptr;
    }
    CustomizationData *defaultCustomizationDataCreate(Object *)
    {
        unimplemented("CustomizationData::create: CustomizationDataProperty has no customization data");
        return nullptr;
    }
    void defaultCustomizationDataFetch(CustomizationData *) {}   // only called with a pointer obtained from the create hook
    void defaultReleaseCustomizationData(CustomizationData *) {}   // only ever called with a non-NULL pointer obtained from the fetch hook
    const Extent *defaultExtentFetch(const Extent *extent)
    {
        if (extent) unimplemented("ExtentList::fetch: reference not counted");
        return extent;
    }
    void defaultExtentRelease(const Extent *extent)
    {
        if (extent) unimplemented("ExtentList::release");
    }
    const Extent *defaultExtentCreateFromIff(Iff &iff)
    {
        // ExtentList::create with an empty binding map: nothing at the end of the form, otherwise the current form is looked up in the extent
        // bindings (none are registered without the extent package), so NULL is returned and the form is NOT consumed - exactly what the original does.
        if (iff.atEndOfForm())
            return nullptr;
        unimplemented("ExtentList::create(Iff): no extent bindings registered (shared-collision-extents milestone 1); the extent form is left unread");
        return nullptr;
    }
    void defaultExtentValidate(const Extent *) {}
    const Sphere *defaultExtentGetSphere(const Extent *extent)
    {
        if (extent) unimplemented("Extent::getSphere (extent + 8)");
        return nullptr;
    }
    void defaultExtentMerge(const Extent *extent, void *)
    {
        if (extent) unimplemented("Extent -> AxialBox (Extent vtable slot 7)");
    }
    const FloorMesh *defaultFloorMeshFetch(const char *)
    {
        unimplemented("FloorMeshList::fetch: AppearanceTemplate::preloadAssets does not load the floor");
        return nullptr;
    }
    void defaultFloorMeshRelease(const FloorMesh *) {}
    void *defaultFloorCreate(const char *, Object *)
    {
        unimplemented("FloorManager::createFloor: cells have no floor");
        return nullptr;
    }
    void defaultFloorDestroy(void *) {}
    bool defaultFloorDropTest(void *, const Vector &, Vector &)
    {
        unimplemented("Floor::dropTest: PortalProperty::findContainingCell finds no cell");
        return false;
    }
    bool defaultOverlapSpherePolygon(const Sphere &sphere, const std::vector<Vector> &polygon, const Vector &planePoint, const Vector &planeNormal)
    {
        return SpherePolygonOverlap::testSpherePoly(sphere, polygon, planePoint, planeNormal);
    }
    bool defaultTerrainIsInstalled() { return false; }   // TerrainObject::getInstance() is NULL without a terrain
    void defaultTerrainPlaceObject(Object *, bool, bool) { unimplemented("TerrainObject::placeObject: object is not snapped to the terrain"); }
    bool defaultObjectTemplateSnapsToTerrain(const ObjectTemplate *)
    {
        unimplemented("SharedObjectTemplate::getSnapToTerrain");
        return false;
    }
    void *defaultLotManagerCreate(float, float)
    {
        unimplemented("LotManager: World::getLotManager answers NULL");
        return nullptr;
    }
    void defaultLotManagerDestroy(void *) {}
    bool defaultAsynchronousLoaderIsEnabled() { return false; }   // AsynchronousLoader is not installed in this reconstruction
    // CrashReportInformation::addDynamicText, reconstructed: the buffer's pointer joins the crash report lines
    // AppearanceTemplate, MeshAppearanceTemplate, ShadowVolume register their static "last created" buffers this way
    void defaultCrashReportAddStaticText(const char *text)
    {
        CrashReportInformation::addDynamicText(text);
    }

    bool defaultCreatePathGraph(Iff &, BaseClass *&) { return false; }   // no path graph factory (FloorManager::getPathGraphFactory is NULL)
    void defaultDestroyPathGraph(BaseClass *) {}   // a graph only exists when the factory hook is bound, and the binding binds the destroyer with it

    ObjectExternals::Hooks makeDefaults()
    {
        ObjectExternals::Hooks h;
        h.getWorldCellProperty = &defaultGetWorldCellProperty;
        h.cellPropertyGetOwner = &defaultCellPropertyGetOwner;
        h.networkIdManagerAddObject = &defaultNetworkIdManagerAdd;
        h.networkIdManagerRemoveObject = &defaultNetworkIdManagerRemove;
        h.alterSchedulerRemoveObject = &defaultAlterSchedulerRemove;
        h.alterSchedulerSchedule = &defaultAlterSchedulerSchedule;
        h.alterSchedulerSyncChild = &defaultAlterSchedulerSyncChild;
        h.alterSchedulerInitializeScheduleData = &defaultAlterSchedulerInitializeScheduleData;
        h.alterSchedulerIsInstalled = &defaultAlterSchedulerIsInstalled;
        h.alterSchedulerContainsObject = &defaultAlterSchedulerContainsObject;
        h.containedByPropertyGetContainedBy = &defaultContainedByGetContainedBy;
        h.containerPropertyAlter = &defaultContainerPropertyAlter;
        h.fetchCustomizationDataFromProperty = &defaultFetchCustomizationDataFromProperty;
        h.customizationDataCreate = &defaultCustomizationDataCreate;
        h.customizationDataFetch = &defaultCustomizationDataFetch;
        h.releaseCustomizationData = &defaultReleaseCustomizationData;
        h.extentFetch = &defaultExtentFetch;
        h.extentRelease = &defaultExtentRelease;
        h.extentCreateFromIff = &defaultExtentCreateFromIff;
        h.extentValidate = &defaultExtentValidate;
        h.extentGetSphere = &defaultExtentGetSphere;
        h.extentMergeIntoBox = &defaultExtentMerge;
        h.floorMeshFetch = &defaultFloorMeshFetch;
        h.floorMeshRelease = &defaultFloorMeshRelease;
        h.floorCreate = &defaultFloorCreate;
        h.floorDestroy = &defaultFloorDestroy;
        h.floorDropTest = &defaultFloorDropTest;
        h.overlapSpherePolygon = &defaultOverlapSpherePolygon;
        h.createPathGraph = &defaultCreatePathGraph;
        h.destroyPathGraph = &defaultDestroyPathGraph;
        h.terrainIsInstalled = &defaultTerrainIsInstalled;
        h.terrainPlaceObject = &defaultTerrainPlaceObject;
        h.objectTemplateSnapsToTerrain = &defaultObjectTemplateSnapsToTerrain;
        h.lotManagerCreate = &defaultLotManagerCreate;
        h.lotManagerDestroy = &defaultLotManagerDestroy;
        h.asynchronousLoaderIsEnabled = &defaultAsynchronousLoaderIsEnabled;
        h.crashReportAddStaticText = &defaultCrashReportAddStaticText;
        return h;
    }

    ObjectExternals::Hooks s_hooks = makeDefaults();
}

ObjectExternals::Hooks &ObjectExternals::hooks() { return s_hooks; }

void ObjectExternals::resetHooks() { s_hooks = makeDefaults(); }

void ObjectExternals::unimplemented(const char *what)
{
    {
        std::lock_guard<std::mutex> guard(s_lock);
        if (!s_logged.insert(what).second)
            return;
    }
    UtilityDiag::unimplemented(what);
}

bool ObjectExternals::wasUnimplementedLogged(const char *what)
{
    std::lock_guard<std::mutex> guard(s_lock);
    return s_logged.count(what) != 0;
}
