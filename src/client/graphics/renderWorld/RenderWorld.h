// RenderWorld.h -- RenderWorld, the world draw: DPVS visibility per cell, visible appearances rendered into ShaderPrimitiveSorter.
//
// What the original does:
//   * install: DPVS::Library::init(matrix format 1, RenderWorldServices), a RenderWorldCommander, one DPVS::Camera (pixel centre 0/0, minimum object
//     coverage from ConfigClientGraphics), a unit sphere model (the "infinite" model of the global objects), the hooks into sharedObject (Object's in-world DPVS
//     object hooks, CellProperty's DPVS cell hooks, Portal's DPVS portal hooks) and the DPVS cell of the world cell.
//   * Object notifications: CellNotification (priority 0, on cell objects: keeps DPVS::Cell's cell-to-world matrix) and OcclusionNotification (priority 5, on everything
//     else with DPVS objects: keeps the DPVS objects' cell and object-to-cell matrices).
//   * drawScene: the scene camera becomes the DPVS camera (cell, camera-to-cell matrix from the object-to-cell transform, frustum from the near plane and
//     the far z of the camera's frustum vertices, parameters), the "pre scene" object lists are rendered into the world cell (sky), then
//     DPVS::Camera::resolveVisibility(RenderWorldCommander) calls back with the visible cells / portals / instances; the commander pushes and pops the sorter cells and
//     renders the visible appearances (Appearance::setTransform_w, render / preRender, setRenderedThisFrame).
#ifndef SWG_CLIENT_GRAPHICS_RENDERWORLD_RENDERWORLD_H
#define SWG_CLIENT_GRAPHICS_RENDERWORLD_RENDERWORLD_H

#include "DPVS.h"
#include "ObjectNotification.h"
#include "Vector.h"

#include <string>
#include <vector>

class AxialBox;
class Camera;
class CellProperty;
class IndexedTriangleList;
class Object;
class Portal;
class Sphere;
class Transform;

class RenderWorld
{
public:
    typedef std::vector<const CellProperty *> CellPropertyList;

    // RTTI "RenderWorld::CellNotification" (vtable, instance constructed by the static initialiser): installed on the objects that carry a
    // CellProperty; keeps the DPVS cell's cell-to-world matrix (the object's world transform, unit scale) and the cell of the DPVS objects.  Priority 0 (inherited).
    class CellNotification : public ObjectNotification
    {
    public:
        CellNotification();
        virtual ~CellNotification();
        virtual void addToWorld(Object &object) const;
        virtual void removeFromWorld(Object &object) const;
        virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
        virtual void rotationChanged(Object &object, bool dueToParentChange) const;
        virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    };

    // RTTI "RenderWorld::OcclusionNotification" (vtable, instance, static initialiser): installed on the objects that own DPVS objects
    // keeps their cell and object-to-cell matrices.  Priority 5.
    class OcclusionNotification : public ObjectNotification
    {
    public:
        OcclusionNotification();
        virtual ~OcclusionNotification();
        virtual int getPriority() const;
        virtual void addToWorld(Object &object) const;
        virtual void removeFromWorld(Object &object) const;
        virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
        virtual void rotationChanged(Object &object, bool dueToParentChange) const;
        virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
        virtual void cellChanged(Object &object, bool dueToParentChange) const;
        virtual void extentChanged(Object &object) const;
    };

    static const ObjectNotification &getCellNotification();
    static const ObjectNotification &getOcclusionNotification();

    // ---- lifetime --------------------------------------------------------------------------------------------------------------------------------------------------
    static void install();                                                  // needs dpvs.dll loaded: DpvsBridge::load
    static void remove();                                                   // ExitChain "RenderWorld::Remove"
    static bool isInstalled();

    // ---- the frame -------------------------------------------------------------------------------------------------------------------------------------------------
    static void drawScene(const Camera &camera);
    static void setClearDepthAndStencilBeforeResolve(bool enable);
    static void setDpvsCameraFlag(bool flag);                               // inferred name: bit 1 of the DPVS camera flags is set when clear
    static int  getCurrentCameraViewportX0();
    static int  getCurrentCameraViewportY0();
    static void getCurrentCameraPosition_w(Vector &position);

    // ---- cells made visible by the last DPVS traversal ------------------------------------------------------------------------------------------------------------
    static void addVisibleCell(const CellProperty *cell);
    static void removeVisibleCell(const CellProperty *cell);                // CellProperty::setDeleteVisibleCellProperty hook
    static void clearVisibleCells();
    static const CellPropertyList &getVisibleCells();

    // ---- object notifications (sharedObject::Object::addNotification) ----------------------------------------------------------------------------------------------------
    static void addObjectNotifications(Object &object);                     // OcclusionNotification unless the object already has the CellNotification
    static void addCellNotifications(Object &object);                       // CellNotification

    // ---- objects that are rendered before the DPVS result (sky); lists are ObjectLists (inferred names) -------------------------------------------------------------------
    static void addPreSceneObject(Object &object);                          // rendered as they are
    static void addPreSceneCameraObject(Object &object);                    // moved to the camera position while they are rendered
    static void removePreSceneObject(Object &object);                       // from both lists
    static void addPreSceneLight(Object &light);                            // regions of influence enabled while the pre scene objects are rendered
    static void removePreSceneLight(Object &light);

    // ---- DPVS models and objects (used by the appearances) -------------------------------------------------------------------------------------------------------------
    static DPVS::Model *getInfiniteModel();                                 // adds a reference to the unit sphere model
    static DPVS::Model *createSphereModel(float radius);
    static DPVS::Model *createSphereModel(const Sphere &sphere);
    static DPVS::Model *createObbModel(const AxialBox &box);
    static DPVS::Model *createMeshModel(const IndexedTriangleList &list, bool backfaceCulling);
    static DPVS::Object *createObject(void *userPointer, DPVS::Model *model);
    static DPVS::Object *createObject(void *userPointer, float radius);
    static DPVS::Object *createObject(void *userPointer, const AxialBox &box);
    static DPVS::Object *createObject(void *userPointer, DPVS::Model *testModel, DPVS::Model *writeModel);
    static DPVS::Object *createGlobalObject(void *userPointer);                                   // infinite model, property 7
    static DPVS::RegionOfInfluence *createRegionOfInfluence(void *userPointer, DPVS::Model *model);
    static DPVS::RegionOfInfluence *createRegionOfInfluence(void *userPointer, float radius);
    static DPVS::RegionOfInfluence *createRegionOfInfluence(void *userPointer);

    // ---- DPVS object bookkeeping ---------------------------------------------------------------------------------------------------------------------------------------
    static void addDpvsObjectToWorld(DPVS::Object *dpvsObject, Object *owner);    // argument order swapped relative to the hook
    static void removeDpvsObjectFromWorld(DPVS::Object *dpvsObject);
    static bool isDpvsObjectInWorld(DPVS::Object *dpvsObject);
    static void hideObjectAndChildren(Object *object);                            // DPVS objects disabled for this frame
    static void hideDpvsObject(DPVS::Object *dpvsObject);                         // re-enabled at the end of drawScene

    // ---- the transform handed to DPVS ----------------------------------------------------------------------------------------------------------------------------------
    // Fatal "matrix element NN is invalid for [ptr=..]" / "scale.x is invalid" on a NaN; rows are the rows of the transform, columns 0..2 times the scale
    // translation in column 3, the fourth row is (0, 0, 0, 1).
    static void transformToDpvsMatrix(const Transform &transform, const Vector &scale, DPVS::Matrix4x4 &matrix, const Object &object);
    // "[ptr=%p, id=%s, ot=%s, at=%s]" (object, network id, object template name, appearance template name)
    static std::string getObjectDebugString(const Object &object);

    // ---- sharedObject hooks (installed by install()) ---------------------------------------------------------------------------------------------------------------------
    static void inWorldAddDpvsObject(Object *object, DPVS::Object *dpvsObject);
    static void inWorldRemoveDpvsObject(DPVS::Object *dpvsObject);
    static void leakedDpvsObject(DPVS::Object *dpvsObject);                       // disables a DPVS object nobody owns any more
    static DPVS::Cell *createDpvsCell(CellProperty *owner);
    static void destroyDpvsCell(DPVS::Cell *cell);
    static DPVS::Object *createDpvsPortal(Portal *portal);
    static void destroyDpvsPortal(DPVS::Object *portal);
    static void portalClosedStateChanged(Portal &portal);

    // ---- the objects renderWorld::drawScene hands to DPVS (test / diagnostics support) ------------------------------------------------------------------------------------
    static DPVS::Camera *getDpvsCamera();
    static DPVS::Commander *getDpvsCommander();

    // ---- recursive render of an object tree, used for the pre scene lists -----------------------------------------------------------------------------------------------
    static void renderObjectTree(Object &object);

private:
    RenderWorld();
    static void moveObjectByCameraPosition(Object &object, bool add);             // the two loops
};

#endif
