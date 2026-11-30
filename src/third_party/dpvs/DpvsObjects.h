// dpvs.dll: the layouts of the library's objects (public handles, cells, objects, models, cameras)
// DpvsObjects.h
//
//
// Every object the application creates is a PUBLIC HANDLE {vtable, database id, reference count, user pointer} (0x10 bytes) followed by its implementation
// (cells, objects, models: embedded at +0x10; cameras: a pointer at +0x10 to a separately allocated ImpCamera).  The library's internal code works with the
// implementations; handle = implementation - 0x10.
#ifndef SWG_THIRD_PARTY_DPVS_DPVSOBJECTS_H
#define SWG_THIRD_PARTY_DPVS_DPVSOBJECTS_H

#include "DpvsInternal.h"

namespace dpvs
{
    struct Matrix3x4
    {
        float m[12];                       // row major: m[4 * row + column], translation in column 3
    };
    struct Matrix4x4f
    {
        float m[16];
    };

    // ---- public handles --------------------------------------------------------------------------------------------------------------------------------------------------
    struct PublicObject;
    struct PublicVtable
    {
        void (*deletingDestructor)(PublicObject *self, u32 flags);    // slot 0
        void (*destroy)(PublicObject *self);                           // slot 1 (ReferenceCount::release when the count reaches 0)
    };
    struct PublicObject
    {
        const PublicVtable *vtable;        // +0x00
        u32 databaseId;                    // +0x04: written by the database when the object is inserted (not initialised by create)
        u32 referenceCount;                // +0x08: bit 31 = auto release pending
        void *userPointer;                 // +0x0c
    };
    SWG_ORIGINAL_LAYOUT(sizeof(PublicObject) == 0x10, "public handle");

    template <typename Imp> inline Imp *implementationOf(void *handle) { return reinterpret_cast<Imp *>(static_cast<u8 *>(handle) + sizeof(PublicObject)); }
    inline PublicObject *handleOf(void *implementation) { return reinterpret_cast<PublicObject *>(static_cast<u8 *>(implementation) - sizeof(PublicObject)); }

    extern const PublicVtable kReferenceCountVtable;
    extern const PublicVtable kCameraVtable;
    extern const PublicVtable kCellVtable;
    extern const PublicVtable kMeshModelVtable;
    extern const PublicVtable kObbModelVtable;
    extern const PublicVtable kSphereModelVtable;
    extern const PublicVtable kObjectVtable;
    extern const PublicVtable kRegionOfInfluenceVtable;
    extern const PublicVtable kPhysicalPortalVtable;

    void publicBaseDestructor(PublicObject *self, u32 flags);
    void publicDestroy(PublicObject *self);
    void publicDestroyEmbedded(PublicObject *self);
    void publicCameraDeletingDestructor(PublicObject *self, u32 flags);

    // ---- models ----------------------------------------------------------------------------------------------------------------------------------------------------------
    struct ImpModel;
    // what slot 5 writes: the 8 bytes {vertices, count} of the caller on x86 (a pointer field, so x64 keeps the whole pointer)
    struct ModelVertices
    {
        const float *vertices;
        i32 count;
    };
    struct ModelVtable
    {
        void (*deletingDestructor)(ImpModel *self, u32 flags);        // slot 0
        bool (*slot1)(ImpModel *self, const void *argument);           // slot 1
        bool (*slot2)(ImpModel *self, void *argument);                 // slot 2: the pixel rectangle of the model (returns a result)
        float (*getCost)(ImpModel *self);                              // slot 3 (the object's cost estimate)
        void *(*getGeometry)(ImpModel *self);                          // slot 4
        void (*getCounts)(ImpModel *self, ModelVertices *out);         // slot 5: the vertices of a mesh (none for the boxes)
        bool (*slot6)(ImpModel *self, void *argument);                 // slot 6: the silhouette of the model's box (returns a result)
        // slot 7: the silhouette of the model as an occluder {polygon buffer, depth range (written), objectToCamera, camera}
        bool (*slot7)(ImpModel *self, void *polygon, float *range, const Matrix3x4 *objectToCamera, ImpCamera *camera);
        void (*update)(ImpModel *self);                                // slot 8
    };
    struct ImpModel
    {
        const ModelVtable *vtable;         // +0x00
        Matrix3x4 obb;                     // +0x04: the model's box (axes scaled by the half extents, centre in the translation)
        float sphere[4];                   // +0x34: centre, radius
        u8 flags;                          // +0x44: 1 Model::set(1), 2 mesh, 4 box from the constructor, 8 Model::set(2)
        u8 pad45[3];
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ImpModel) == 0x48, "ImpModel (OBBModel / SphereModel 0x58 with the handle)");

    // the mesh geometry, at ImpMeshModel +0x4c
    struct MeshGeometry
    {
        i32 vertexCount;                   // +0x00
        float *vertices;                   // +0x04 (allocated with a 0x10-byte header holding the count)
        i32 triangleCount;                 // +0x08
        void *triangles;                   // +0x0c: Vector3i, or packed (2, 3, 4 or 6 bytes per triangle) once `packed`
        u8 packed;                         // +0x10
        u8 pad11[3];
        void construct();
        void set(i32 vertices, i32 triangles, const void *vertexData, const void *triangleData);
        void pack();
        void unpack();
        void clear();
    };
    SWG_ORIGINAL_LAYOUT(sizeof(MeshGeometry) == 0x14, "MeshGeometry");

    // the derived data of a mesh (0x1c bytes, MeshCacheEntry::derived): its distinct triangle planes, the edges between planes (each
    // {vertex, vertex, plane, plane or 0xffff}, sorted by the plane pair), the plane of each triangle, in one allocation
    struct MeshEdge
    {
        u16 v0;
        u16 v1;
        u16 p0;
        u16 p1;
    };
    SWG_ORIGINAL_LAYOUT(sizeof(MeshEdge) == 8, "MeshEdge");
    struct MeshCacheBlock;
    struct MeshDerived
    {
        i32 planeCount;                    // +0x00
        float *planes;                     // +0x04 (4 floats each)
        i32 edgeCount;                     // +0x08
        MeshEdge *edges;                   // +0x0c
        MeshCacheBlock *blocks;            // +0x10: the mesh's blocks in the mesh cache (the occlusion part of the query)
        u16 *trianglePlanes;               // +0x14
        void *storage;                     // +0x18: planes, edges and triangle planes
    };
    SWG_ORIGINAL_LAYOUT(sizeof(MeshDerived) == 0x1c, "MeshDerived 0x1c");
    DPVS_ORIGINAL_SIZE(MeshDerived, 0x1c);
    extern i32 g_meshMemory;

    // the cache entry base of a mesh (ImpMeshModel +0x48): the derived data of the mesh, kept under the mesh cache's budget
    struct MeshCacheEntryVtable
    {
        void (*deletingDestructor)(void *self, u32 flags);
    };
    struct MeshCacheEntry
    {
        const MeshCacheEntryVtable *vtable;   // +0x00 (mesh +0x48)
        MeshGeometry geometry;                // +0x04 (mesh +0x4c)
        void *derived;                        // +0x18 (mesh +0x60): the cached data
        MeshCacheEntry *lruPrevious;          // +0x1c (mesh +0x64)
        MeshCacheEntry *lruNext;              // +0x20 (mesh +0x68)
        u8 flags;                             // +0x24 (mesh +0x6c): kMeshEntry... below
        u8 pad25[3];
    };
    SWG_ORIGINAL_LAYOUT(sizeof(MeshCacheEntry) == 0x28, "MeshCacheEntry");
    // MeshCacheEntry::flags
    constexpr u8 kMeshEntryPlanar = 1;              // the mesh lies in one plane: the back-face test reads one plane only
    constexpr u8 kMeshEntryInDerivedList = 2;       // in the list of the entries holding derived data (lruPrevious / lruNext)
    // the two below are set by the constructor and cleared by once a pass over the mesh found nothing to merge
    constexpr u8 kMeshEntryWeldPlanes = 4;          // the triangles' planes are welded to distinct planes
    constexpr u8 kMeshEntryDropCoplanarEdges = 8;   // the edges between coplanar triangles are dropped

    struct ImpMeshModel
    {
        ImpModel model;                    // +0x00
        MeshCacheEntry cache;              // +0x48
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ImpMeshModel) == 0x70, "ImpMeshModel (MeshModel 0x80 with the handle)");

    void constructObbModel(ImpModel *self, const Matrix3x4 &box);
    void constructSphereModel(ImpModel *self, const float center[3], float radius);
    void constructMeshModel(ImpMeshModel *self, const float *vertices, const i32 *triangles, i32 vertexCount, i32 triangleCount, bool backfaceCulling);
    void modelSet(ImpModel *self, int property, bool value);                            // Model::set (the body)

    // ---- objects (Object, RegionOfInfluence, PhysicalPortal) ---------------------------------------------------------------------------------------------------------
    struct ImpObject;
    struct ObjectVtable
    {
        void (*deletingDestructor)(ImpObject *self, u32 flags);
        // slot 1 of a physical portal's table: the keys of its path record and the current camera's matrix in the target cell; the
        // tables of objects and regions have no such slot here (0: the query never asks them)
        bool (*cameraThrough)(ImpObject *self, void **portalKey, void **otherKey, Matrix3x4 *cameraToTarget, ImpCell *target);
    };
    // the visibility parent link (0x10 bytes): an entry in the parent's child list
    struct VisibilityLink
    {
        ImpObject *parent;                 // +0x00
        ImpObject *child;                  // +0x04
        VisibilityLink *previous;          // +0x08
        VisibilityLink *next;              // +0x0c
    };
    DPVS_ORIGINAL_SIZE(VisibilityLink, 0x10);
    struct DatabaseLink;
    struct ImpObject
    {
        const ObjectVtable *vtable;        // +0x00
        u32 databaseMask;                  // +0x04: the database's visibility word of the object (0, -1 or a mask)
        u32 clipMask;                      // +0x08: the clip planes its box crossed when a query last emitted it as visible (written)
        u32 flags;                         // +0x0c (bits below)
        ImpModel *model;                   // +0x10: the test model
        float cost;                        // +0x14
        float writeCost;                   // +0x18: the estimated cost of writing it as an occluder (moves it toward each measured write)
        ImpModel *writeModel;              // +0x1c
        Matrix3x4 objectToCell;            // +0x20
        u32 cellBox[6];                    // +0x50: the object's box in the cell (6 floats: minimum, maximum)
        VisibilityLink *parentLink;        // +0x68
        VisibilityLink *children;          // +0x6c
        u32 hiddenStamp;                   // +0x70: the object stamp of the camera that last found it hidden
        float created;                     // +0x74: the library time at construction
        u32 occlusionWords[9];             // +0x78: 0 .. 5 the occluder bookkeeping (objectBenefit .. objectWrittenFrame, DpvsOcclusion.h), 6 .. 8 objectSamplePoint
        PublicObject *cell;                // +0x9c: the PUBLIC cell handle
        ImpObject *cellPrevious;           // +0xa0: the cell's object list
        ImpObject *cellNext;               // +0xa4
        ImpObject *globalPrevious;         // +0xa8: the list of every object
        ImpObject *globalNext;             // +0xac
        DatabaseLink *links;               // +0xb0: the database's links of this object
        ImpObject *dirtyPrevious;          // +0xb4: the cell's list of objects to update
        ImpObject *dirtyNext;              // +0xb8
        float dirtyTime;                   // +0xbc
        float *motion;                     // +0xc0: when flags & 0x100000 (0x20-byte block)
        u32 fc4;                           // +0xc4
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ImpObject) == 0xc8, "ImpObject (Object / RegionOfInfluence 0xd8 with the handle)");
    constexpr u32 kObjectNewSamplePoint = 4u;   // ImpObject::flags bit 2: the sample point has to be picked again
    // +0x90 .. +0x98 (occlusionWords[6 .. 8]) the object's sample point in the cell (a random point of its mesh, else its position), the point the
    // refined plane test projects first; ImpObject::flags bit 2 (kObjectNewSamplePoint): pick a new one
    inline float *objectSamplePoint(ImpObject *o) { return reinterpret_cast<float *>(&o->occlusionWords[6]); }
    // ImpObject::flags:  0x1 has a visibility parent, 0x8 in the cell's dirty list, 0x10 / 0x20 / 0x40 / 0x80 (enabled: Object::set(0)), 0x200 / 0x400 ... Object::set
    // (bits 9 .. 21), 0x10000 orthogonal matrix, 0x100000 motion block, 0x400000 portal or region type, 0x800000 .. 0x2000000 the type (2 region, 3 portal),
    // 0x80000000 not in the database.

    struct ImpPhysicalPortal
    {
        ImpObject object;                  // +0x00
        PublicObject *fc8;                 // +0xc8 (released by the destructor)
        PublicObject *targetCell;          // +0xcc: the PUBLIC target cell (PhysicalPortal::getTargetCell)
        i32 id;                            // +0xd0
        float weight;                      // +0xd4 (1.0): the factor of the portal in a path's quality
        PointerSet *set;                   // +0xd8 (0x74 bytes)
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ImpPhysicalPortal) == 0xdc, "ImpPhysicalPortal (PhysicalPortal 0xec with the handle)");

    extern const ObjectVtable kImpObjectVtable;
    extern const ObjectVtable kImpPhysicalPortalVtable;
    extern const ObjectVtable kImpRegionOfInfluenceVtable;

    void constructObject(ImpObject *self, PublicObject *model);                         // the public model handle
    void constructRegionOfInfluence(ImpObject *self, PublicObject *model);
    void constructPhysicalPortal(ImpPhysicalPortal *self, PublicObject *model, PublicObject *targetCell);
    void objectSet(ImpObject *self, int property, bool value);                          // Object::set (the body)
    bool objectTest(const ImpObject *self, int property);                               // Object::test (the body)
    void objectSetTestModel(ImpObject *self, PublicObject *model);
    void objectSetWriteModel(ImpObject *self, PublicObject *model);
    void objectSetVisibilityParent(ImpObject *self, ImpObject *parent);
    void objectSetCell(ImpObject *self, PublicObject *cell);
    void objectSetMatrix(ImpObject *self, const Matrix3x4 &m);
    void portalSetTargetCell(ImpPhysicalPortal *self, PublicObject *cell);

    // ---- cells --------------------------------------------------------------------------------------------------------------------------------------------------------
    struct DatabaseHandle;
    struct ImpCell;
    struct CellVtable
    {
        void (*deletingDestructor)(ImpCell *self, u32 flags);
    };
    struct ImpCell
    {
        const CellVtable *vtable;          // +0x00
        ImpObject *dirtyHead;              // +0x04: the objects to update (ImpObject::dirtyNext)
        ImpObject *dirtyTail;              // +0x08
        ImpCell *previous;                 // +0x0c: the list of every cell
        ImpCell *next;                     // +0x10
        ImpObject *objects;                // +0x14: the objects in this cell (ImpObject::cellNext)
        DatabaseHandle *database;          // +0x18
        PointerSet cameras;                // +0x1c: the PUBLIC camera handles in this cell
        PointerSet portals;                // +0x90: the portals (ImpPhysicalPortal) that lead into this cell
        Matrix3x4 cellToWorld;             // +0x104
        Matrix3x4 worldToCell;             // +0x134
        u8 flags;                          // +0x164: 1 Cell::set(0), 2 Cell::set(1)
        u8 pad165[3];
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ImpCell) == 0x168, "ImpCell (Cell 0x178 with the handle)");
    SWG_ORIGINAL_LAYOUT(offsetof(ImpCell, cameras) == 0x1c && offsetof(ImpCell, portals) == 0x90 && offsetof(ImpCell, cellToWorld) == 0x104, "ImpCell fields");

    void constructCell(ImpCell *self);
    void cellSet(ImpCell *self, int property, bool value);
    void cellSetMatrix(ImpCell *self, const Matrix3x4 &m);
    void cellAddObject(ImpCell *self, PublicObject *object);
    void cellUpdateObject(ImpCell *self, PublicObject *object, bool insert);
    void cellRemoveObject(ImpCell *self, PublicObject *object);

    // ---- cameras ------------------------------------------------------------------------------------------------------------------------------------------------------
    struct ImpCamera;
    struct CameraQuery;                    // the camera's visibility query state (0x1f8 bytes)
    struct CameraVtable
    {
        void (*deletingDestructor)(ImpCamera *self, u32 flags);
    };
    void constructCamera(ImpCamera *self);
    ImpCamera *cameraOf(PublicObject *handle);                                          // the pointer at handle +0x10
    void cameraSetCell(ImpCamera *self, PublicObject *cell);
    void cameraSetPixelCenter(ImpCamera *self, float x, float y);                       // setPixelCenter
    void cameraSetParameters(ImpCamera *self, i32 width, i32 height, u32 flags, float aspectX, float aspectY);
    void cameraSetFrustum(ImpCamera *self, const u32 frustum[7], bool type);
    void cameraSetObjectMinimumCoverage(ImpCamera *self, float a, float b, float c);
    void cameraSetMatrix(ImpCamera *self, const Matrix3x4 &m);
    void attachCameraHandle(ImpCamera *self, PublicObject *handle);                     // Camera::create: +0x2e0 = handle
    void destroyCameraImplementation(ImpCamera *self);                                  // the deleting destructor (flags 0) of ~Camera

    // ---- matrices -------------------------------------------------------------------------------------------------------------------------------------------------------
    void fromApplicationMatrix(Matrix3x4 &out, const float in[16]);
}

#endif
