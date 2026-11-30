// dpvs.dll: the functions of the visibility query shared between the files of the reconstruction
// DpvsVisibility.h
//
#ifndef SWG_THIRD_PARTY_DPVS_DPVSVISIBILITY_H
#define SWG_THIRD_PARTY_DPVS_DPVSVISIBILITY_H

#include "DpvsQuery.h"
#include "DpvsDatabase.h"
#include "DpvsLibrary.h"

namespace dpvs
{
    // ---- the plain growable arrays (no header: allocate(n * 4), released as they are) ----------------------------------------------------------------------------
    template <typename T> void reservePlain(T *&data, u32 &capacity, u32 index)
    {
        if (capacity > index)
            return;
        const u32 grown = capacity + 8 + index;
        if (grown == capacity)
            return;
        T *fresh = nullptr;
        if (grown != 0)
        {
            fresh = static_cast<T *>(allocate(grown * originalSize<T>()));
            if (data)
            {
                const u32 keep = grown <= capacity ? grown : capacity;
                for (u32 i = 0; i < keep; ++i)
                    fresh[i] = data[i];
            }
        }
        release(data);
        data = fresh;
        capacity = grown;
    }
    // the inlined "count one more item at the current level"
    void spanAppend(SpanList &list, void *item);

    // ---- statistics of the query ----------------------------------------------------------------------------------------------------------------------------------------
    extern i32 g_statisticsDepth;
    void saveStatistics();                 // the copy (0x7c words)
    void restoreStatistics();
    extern i32 g_boundsWork;               // the vertices bounded this query

    // ---- objects ----------------------------------------------------------------------------------------------------------------------------------------------------------
    ImpObject *firstObject();
    bool cellTest(PublicObject *cell, int property);   // Cell::test
    Matrix3x4 *objectToCamera(ImpObject *object, ImpCamera *camera);   // a 64-entry cache of the products
    void multiply3x4(Matrix3x4 &out, const Matrix3x4 &a, const Matrix3x4 &b);   // b * a
    float *eyeInObject(float out[3], const Matrix3x4 &matrix);
    const Matrix3x4 *modelBox(ImpModel *model);              // updates the model now and then
    void objectBounds(ImpObject *object, float out[6]);      // the object's box in the cell
    void objectBoundsExact(ImpObject *object);              // the exact box into +0x50
    void cellUpdate(ImpCell *cell);                          // the dirty objects of the cell brought up to date
    bool objectModelTest(ImpObject *object, ImpCamera *camera);
    void objectSamplePointUpdate(ImpObject *object);         // a new sample point (+0x90)
    const float *objectSphere(ImpObject *object, float out[4]);   // the bounding sphere in the cell

    // ---- the cell's database (DpvsTraversal.cpp) --------------------------------------------------------------------------------------------------------------------------
    bool databaseQuery(DatabaseHandle *handle);
    void databaseUpdateObject(DatabaseHandle *handle, ImpObject *object);
    i32 databaseAge(DatabaseHandle *handle, ImpObject *object);
    void databaseInsertQueued(DatabaseRoot *root, ImpObject *object, u32 mask);

    // ---- the per-object decisions of the query (DpvsObjectQuery.cpp) ------------------------------------------------------------------------------------------------
    void objectVisible(CameraQuery *q, u32 mask);            // the object g_view.object
    bool objectTestVisible(CameraQuery *q, bool wasVisible);
    bool objectOccluded(CameraQuery *q, bool wasVisible);    // the occlusion part: false when the object is hidden
    void portalVisible(CameraQuery *q, u32 mask);
    void occlusionFlush(CameraQuery *q);

    // ---- portals (DpvsPortal.cpp, DpvsCamera.cpp) --------------------------------------------------------------------------------------------------------------------
    bool objectScreenRect(ImpObject *object, float rect[4]);
    bool meshScreenRectangle(ImpModel *self, void *rect);                       // MeshModel slot 2
    bool boxModelScreenRect(ImpModel *self, float *rect);                       // box models' slot 2
    bool portalCameraThrough(ImpObject *portal, void **portalKey, void **otherKey, Matrix3x4 *cameraToTarget, ImpCell *target);
    ImpCamera *copyCamera(ImpCamera *self, const ImpCamera *from);              // a query camera made from another
    bool cameraLookThrough(ImpCamera *self, const float rect[4]);               // the frustum of the rectangle

    // ---- the commands of the visible objects (DpvsEmit.cpp) ---------------------------------------------------------------------------------------------------------
    void emitObjects(void **holder, DPVS::Commander *commander, ImpObject **objects, void **regions, i32 objectCount, i32 regionCount, const float axis[3]);

    // ---- the camera (DpvsCamera.cpp) ------------------------------------------------------------------------------------------------------------------------------------
    bool cameraPrepare(ImpCamera *camera);

    // ---- the query list (DpvsCamera.cpp / DpvsQuery.cpp) ----------------------------------------------------------------------------------------------------------
    void resetQueryList(QueryList *list);
    void listAdvance(QueryList *list);
    bool listAllowsPair(const QueryList *list, const void *portal, const void *other);
    bool listAllowsCell(const QueryList *list, const void *cell, u8 flags);

    // ---- the mesh cache's frame (DpvsModel.cpp) -------------------------------------------------------------------------------------------------------------------------
    void meshCacheBeginFrame(MeshCache *cache);
    void meshCacheEndFrame();

    // ---- occlusion (the coverage buffer and the occluder state) --------------------------------------------------------------------------------------------------------
    void coverageBeginFrame(void *coverage);
    void coverageEndQuery(void *coverage, ImpCamera *camera); // a camera turns the depth test on
    void occluderStateBegin(void *occluders, ImpCamera *camera);
    void occluderStateEnd(void *occluders);
    void occlusionLevelChange(CameraQuery *q, i32 delta);
    void occlusionPortalBegin(CameraQuery *q, u8 keep, u8 hasCell, u8 property5);
    void occluderWrite(void *occluders);                     // the object g_view.object
}

#endif
