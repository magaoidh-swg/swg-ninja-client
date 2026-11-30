// dpvs.dll: the exported API of the database part (ReferenceCount, the create functions, the setters
// Commander and its accessors, Frustum)
// DpvsPublic.cpp
//
#include "DpvsCamera.h"
#include "DpvsLibrary.h"
#include "DpvsObjects.h"
#include "DpvsMath.h"

namespace dpvs
{
    namespace
    {
        // ReferenceCount::setName (export; the destructors call it with 0)
        void setName(PublicObject *self, const char *name)
        {
            enter();
            g_names.set(reinterpret_cast<uptr>(self), name);
            leave();
        }
        void operatorDelete(void *p) { std::free(p); }        // the C runtime's operator delete; the library never passes flags & 1
    }

    // the base part of every handle's destructor
    void publicBaseDestructor(PublicObject *self, u32 flags)
    {
        self->vtable = &kReferenceCountVtable;
        setName(self, nullptr);
        if (flags & 1)
            operatorDelete(self);
    }

    // slot 1 of the ReferenceCount and Camera tables
    void publicDestroy(PublicObject *self)
    {
        if (!self)
            return;
        enter();
        self->vtable->deletingDestructor(self, 0);
        release(self);
        leave();
    }

    // slot 1 of the tables of the handles with an embedded implementation
    void publicDestroyEmbedded(PublicObject *self)
    {
        enter();
        void *const imp = implementationOf<void>(self);
        (*reinterpret_cast<const BaseVtable *const *>(imp))->deletingDestructor(imp, 0);
        self->vtable->deletingDestructor(self, 0);
        release(self);
        leave();
    }

    // Camera::~Camera (protected virtual export) and its deleting destructor
    void publicCameraDeletingDestructor(PublicObject *self, u32 flags)
    {
        self->vtable = &kCameraVtable;
        enter();
        ImpCamera **const slot = reinterpret_cast<ImpCamera **>(reinterpret_cast<u8 *>(self) + sizeof(PublicObject));
        ImpCamera *const camera = *slot;
        if (camera)
        {
            destroyCameraImplementation(camera);
            release(camera);
        }
        *slot = nullptr;
        leave();
        self->vtable = &kReferenceCountVtable;
        setName(self, nullptr);
        if (flags & 1)
            operatorDelete(self);
    }

    const PublicVtable kReferenceCountVtable = {&publicBaseDestructor, &publicDestroy};
    const PublicVtable kCameraVtable = {&publicCameraDeletingDestructor, &publicDestroy};
    const PublicVtable kCellVtable = {&publicBaseDestructor, &publicDestroyEmbedded};
    const PublicVtable kMeshModelVtable = {&publicBaseDestructor, &publicDestroyEmbedded};
    const PublicVtable kObbModelVtable = {&publicBaseDestructor, &publicDestroyEmbedded};
    const PublicVtable kSphereModelVtable = {&publicBaseDestructor, &publicDestroyEmbedded};
    const PublicVtable kObjectVtable = {&publicBaseDestructor, &publicDestroyEmbedded};
    const PublicVtable kRegionOfInfluenceVtable = {&publicBaseDestructor, &publicDestroyEmbedded};
    const PublicVtable kPhysicalPortalVtable = {&publicBaseDestructor, &publicDestroyEmbedded};
    DPVS_REGISTER_TABLE(kReferenceCountVtable, 0x61a3a704);
    DPVS_REGISTER_TABLE(kCameraVtable, 0x61a3a70c);
    DPVS_REGISTER_TABLE(kCellVtable, 0x61a3a714);
    DPVS_REGISTER_TABLE(kMeshModelVtable, 0x61a3a71c);
    DPVS_REGISTER_TABLE(kObbModelVtable, 0x61a3a724);
    DPVS_REGISTER_TABLE(kSphereModelVtable, 0x61a3a72c);
    DPVS_REGISTER_TABLE(kObjectVtable, 0x61a3a734);
    DPVS_REGISTER_TABLE(kRegionOfInfluenceVtable, 0x61a3a73c);
    DPVS_REGISTER_TABLE(kPhysicalPortalVtable, 0x61a3a744);

    namespace
    {
        // the common tail of the create functions: the handle's header (the implementation was constructed first)
        template <typename T> T *finishHandle(void *memory, const PublicVtable &vtable)
        {
            PublicObject *const handle = static_cast<PublicObject *>(memory);
            if (handle)
            {
                handle->referenceCount = 1;
                handle->userPointer = nullptr;
                handle->vtable = &vtable;
            }
            return reinterpret_cast<T *>(handle);
        }
        PublicObject *handleFrom(const void *p) { return const_cast<PublicObject *>(static_cast<const PublicObject *>(p)); }
    }
}

using namespace dpvs;

// ---- ReferenceCount -------------------------------------------------------------------------------------------------------------------------------------------------------------

void DPVS::ReferenceCount::addReference()
{
    enter();
    PublicObject *const self = handleFrom(this);
    const u32 c = self->referenceCount;
    self->referenceCount = ((static_cast<u32>(static_cast<i32>(c << 1) >> 1) + 1u) ^ c) & 0x7fffffffu ^ c;
    leave();
}

bool DPVS::ReferenceCount::release() const
{
    if (!this)
        return true;
    enter();
    PublicObject *const self = handleFrom(this);
    const u32 c = self->referenceCount;
    const u32 n = ((static_cast<u32>(static_cast<i32>(c << 1) >> 1) - 1u) ^ c) & 0x7fffffffu ^ c;
    self->referenceCount = n;
    if (static_cast<i32>(n << 1) < 1)
    {
        self->vtable->destroy(self);
        leave();
        return true;
    }
    leave();
    return false;
}

void DPVS::ReferenceCount::autoRelease()
{
    enter();
    PublicObject *const self = handleFrom(this);
    if (self && !(self->referenceCount & 0x80000000u))
    {
        const u32 c = self->referenceCount | 0x80000000u;
        self->referenceCount = ((static_cast<u32>(static_cast<i32>(c << 1) >> 1) - 1u) ^ c) & 0x7fffffffu ^ c;
    }
    leave();
}

void DPVS::ReferenceCount::setUserPointer(void *p)
{
    enter();
    handleFrom(this)->userPointer = p;
    leave();
}

void *DPVS::ReferenceCount::getUserPointer() const
{
    enter();
    void *const p = handleFrom(this)->userPointer;
    leave();
    return p;
}

// ---- creation ----------------------------------------------------------------------------------------------------------------------------------------------------------------------

// the sizes of the blocks the create functions allocate: the handle and its implementation (by sizeof, the original's sizes on x86, asserted;
// x64 allocates its own layouts)
namespace
{
    using namespace dpvs;
    // the requests are the original's sizes on both builds (the allocator's geometry is scaled on x64, DpvsInternal.h)
    constexpr u32 kCellSize = 0x178;
    constexpr u32 kObjectSize = 0xd8;
    constexpr u32 kPortalSize = 0xec;
    constexpr u32 kCameraHandleSize = 0x14;
    constexpr u32 kMeshModelSize = 0x80;
    constexpr u32 kModelSize = 0x58;
    SWG_ORIGINAL_LAYOUT(sizeof(PublicObject) + sizeof(ImpCell) == kCellSize && sizeof(PublicObject) + sizeof(ImpObject) == kObjectSize &&
                            sizeof(PublicObject) + sizeof(ImpPhysicalPortal) == kPortalSize && sizeof(PublicObject) + sizeof(ImpCamera *) == kCameraHandleSize &&
                            sizeof(PublicObject) + sizeof(ImpMeshModel) == kMeshModelSize && sizeof(PublicObject) + sizeof(ImpModel) == kModelSize,
                        "the create functions' block sizes");
    SWG_PORTABLE_LAYOUT(sizeof(PublicObject) + sizeof(ImpCell) <= kCellSize * kMemoryScale && sizeof(PublicObject) + sizeof(ImpObject) <= kObjectSize * kMemoryScale &&
                      sizeof(PublicObject) + sizeof(ImpPhysicalPortal) <= kPortalSize * kMemoryScale &&
                      sizeof(PublicObject) + sizeof(ImpCamera *) <= kCameraHandleSize * kMemoryScale &&
                      sizeof(PublicObject) + sizeof(ImpMeshModel) <= kMeshModelSize * kMemoryScale && sizeof(PublicObject) + sizeof(ImpModel) <= kModelSize * kMemoryScale,
                  "the objects fit their blocks");
}

DPVS::Cell *DPVS::Cell::create()
{
    enter();
    void *const p = allocate(kCellSize);
    if (p)
        constructCell(implementationOf<ImpCell>(p));
    Cell *const result = finishHandle<Cell>(p, kCellVtable);
    leave();
    return result;
}

DPVS::Object *DPVS::Object::create(Model *model)
{
    enter();
    if (!model)
    {
        leave();
        return nullptr;
    }
    void *const p = allocate(kObjectSize);
    if (p)
        constructObject(implementationOf<ImpObject>(p), handleFrom(model));
    Object *const result = finishHandle<Object>(p, kObjectVtable);
    leave();
    return result;
}

DPVS::RegionOfInfluence *DPVS::RegionOfInfluence::create(Model *model)
{
    enter();
    if (!model)
    {
        leave();
        return nullptr;
    }
    void *const p = allocate(kObjectSize);
    if (p)
        constructRegionOfInfluence(implementationOf<ImpObject>(p), handleFrom(model));
    RegionOfInfluence *const result = finishHandle<RegionOfInfluence>(p, kRegionOfInfluenceVtable);
    leave();
    return result;
}

DPVS::PhysicalPortal *DPVS::PhysicalPortal::create(Model *model, Cell *targetCell)
{
    enter();
    if (!model)
    {
        leave();
        return nullptr;
    }
    void *const p = allocate(kPortalSize);
    if (p)
        constructPhysicalPortal(implementationOf<ImpPhysicalPortal>(p), handleFrom(model), handleFrom(targetCell));
    PhysicalPortal *const result = finishHandle<PhysicalPortal>(p, kPhysicalPortalVtable);
    leave();
    return result;
}

DPVS::Camera *DPVS::Camera::create()
{
    enter();
    ImpCamera *camera = static_cast<ImpCamera *>(allocate(originalSize<ImpCamera>()));
    if (camera)
        constructCamera(camera);
    PublicObject *const handle = static_cast<PublicObject *>(allocate(kCameraHandleSize));
    if (!handle)
    {
        leave();
        return nullptr;
    }
    handle->referenceCount = 1;
    handle->userPointer = nullptr;
    *reinterpret_cast<ImpCamera **>(reinterpret_cast<u8 *>(handle) + sizeof(PublicObject)) = camera;
    handle->vtable = &kCameraVtable;
    enter();
    attachCameraHandle(cameraOf(handle), handle);
    leave();
    leave();
    return reinterpret_cast<Camera *>(handle);
}

DPVS::MeshModel *DPVS::MeshModel::create(const Vector3 *vertices, const Vector3i *triangles, int vertexCount, int triangleCount, bool backfaceCulling)
{
    enter();
    if (vertices && triangles && vertexCount > 0 && triangleCount > 0)
    {
        void *const p = allocate(kMeshModelSize);
        if (p)
            constructMeshModel(implementationOf<ImpMeshModel>(p), &vertices->x, &triangles->i, vertexCount, triangleCount, backfaceCulling);
        MeshModel *const result = finishHandle<MeshModel>(p, kMeshModelVtable);
        leave();
        return result;
    }
    leave();
    return nullptr;
}

// the only create function without the mutex
DPVS::OBBModel *DPVS::OBBModel::create(const Vector3 &min, const Vector3 &max)
{
    float box[6] = {min.x, min.y, min.z, max.x, max.y, max.z};
    fixDegenerateBox(box);
    Matrix3x4 m = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
    boxToMatrix(m, box);
    void *const p = allocate(kModelSize);
    if (p)
        constructObbModel(implementationOf<ImpModel>(p), m);
    return finishHandle<OBBModel>(p, kObbModelVtable);
}

DPVS::SphereModel *DPVS::SphereModel::create(const Vector3 &center, float radius)
{
    enter();
    void *const p = allocate(kModelSize);
    if (p)
        constructSphereModel(implementationOf<ImpModel>(p), &center.x, radius);
    SphereModel *const result = finishHandle<SphereModel>(p, kSphereModelVtable);
    leave();
    return result;
}

// ---- Model, Cell ---------------------------------------------------------------------------------------------------------------------------------------------------------------------

void DPVS::Model::set(Property property, bool value)
{
    enter();
    modelSet(implementationOf<ImpModel>(this), static_cast<int>(property), value);
    leave();
}

void DPVS::Cell::set(Property property, bool value)
{
    enter();
    cellSet(implementationOf<ImpCell>(this), static_cast<int>(property), value);
    leave();
}

void DPVS::Cell::setCellToWorldMatrix(const Matrix4x4 &matrix)
{
    enter();
    Matrix3x4 m;
    fromApplicationMatrix(m, &matrix.m[0][0]);
    cellSetMatrix(implementationOf<ImpCell>(this), m);
    leave();
}

// ---- Object --------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void DPVS::Object::set(Property property, bool value)
{
    enter();
    objectSet(implementationOf<ImpObject>(this), static_cast<int>(property), value);
    leave();
}

bool DPVS::Object::test(Property property) const
{
    enter();
    const bool r = objectTest(implementationOf<ImpObject>(const_cast<Object *>(this)), static_cast<int>(property));
    leave();
    return r;
}

void DPVS::Object::setTestModel(Model *model)
{
    enter();
    if (model)
        objectSetTestModel(implementationOf<ImpObject>(this), handleFrom(model));
    leave();
}

void DPVS::Object::setWriteModel(Model *model)
{
    enter();
    objectSetWriteModel(implementationOf<ImpObject>(this), handleFrom(model));
    leave();
}

void DPVS::Object::setVisibilityParent(Object *parent)
{
    enter();
    objectSetVisibilityParent(implementationOf<ImpObject>(this), parent ? implementationOf<ImpObject>(parent) : nullptr);
    leave();
}

void DPVS::Object::setCell(Cell *cell)
{
    enter();
    objectSetCell(implementationOf<ImpObject>(this), handleFrom(cell));
    leave();
}

DPVS::Cell *DPVS::Object::getCell() const
{
    enter();
    Cell *const cell = reinterpret_cast<Cell *>(implementationOf<ImpObject>(const_cast<Object *>(this))->cell);
    leave();
    return cell;
}

void DPVS::Object::setObjectToCellMatrix(const Matrix4x4 &matrix)
{
    enter();
    Matrix3x4 m;
    fromApplicationMatrix(m, &matrix.m[0][0]);
    objectSetMatrix(implementationOf<ImpObject>(this), m);
    leave();
}

DPVS::Cell *DPVS::PhysicalPortal::getTargetCell() const
{
    enter();
    Cell *const cell = reinterpret_cast<Cell *>(implementationOf<ImpPhysicalPortal>(const_cast<PhysicalPortal *>(this))->targetCell);
    leave();
    return cell;
}

// ---- Camera --------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void DPVS::Camera::setPixelCenter(float x, float y)
{
    enter();
    if (!(x > -1.0f))                  // below or equal or unordered
        x = -1.0f;
    else if (!(x < 1.0f))
        x = 1.0f;
    if (!(y > -1.0f))
        y = -1.0f;
    else if (!(y < 1.0f))
        y = 1.0f;
    cameraSetPixelCenter(cameraOf(handleFrom(this)), x, y);
    leave();
}

void DPVS::Camera::setObjectMinimumCoverage(float a, float b, float c)
{
    enter();
    if (!(c > 0.0f))
        c = 0.0f;
    else if (!(c < 1.0f))
        c = 1.0f;
    cameraSetObjectMinimumCoverage(cameraOf(handleFrom(this)), a, b, c);
    leave();
}

void DPVS::Camera::setParameters(int width, int height, unsigned int flags, float pixelAspectX, float pixelAspectY)
{
    enter();
    if (width < 1)
        width = 0;
    else if (width > 0x3fff)
        width = 0x4000;
    if (height < 1)
        height = 0;
    else if (height > 0x3fff)
        height = 0x4000;
    // the constants are the floats 0.001 and 1000 (fcomp dword)
    if (!(pixelAspectX > 0.001f))
        pixelAspectX = 0.001f;
    else if (!(pixelAspectX < 1000.0f))
        pixelAspectX = 1000.0f;
    if (!(pixelAspectY > 0.001f))
        pixelAspectY = 0.001f;
    else if (!(pixelAspectY < 1000.0f))
        pixelAspectY = 1000.0f;
    cameraSetParameters(cameraOf(handleFrom(this)), width, height, flags, pixelAspectX, pixelAspectY);
    leave();
}

void DPVS::Camera::setFrustum(const Frustum &frustum)
{
    enter();
    u32 f[7];
    std::memcpy(f, &frustum, sizeof(f));
    float zNear, zFar;
    std::memcpy(&zNear, &f[4], 4);
    std::memcpy(&zFar, &f[5], 4);
    if (!(zNear > 1e-10f))
        zNear = 1e-10f;
    else if (!(zNear < 1e20f))
        zNear = 1e20f;
    if (!(zFar > 1e-10f))
        zFar = 1e-10f;
    else if (!(zFar < 1e20f))
        zFar = 1e20f;
    std::memcpy(&f[4], &zNear, 4);
    std::memcpy(&f[5], &zFar, 4);
    cameraSetFrustum(cameraOf(handleFrom(this)), f, f[6] != 0);
    leave();
}

void DPVS::Camera::setCameraToCellMatrix(const Matrix4x4 &matrix)
{
    enter();
    Matrix3x4 m;
    fromApplicationMatrix(m, &matrix.m[0][0]);
    cameraSetMatrix(cameraOf(handleFrom(this)), m);
    leave();
}

void DPVS::Camera::setCell(Cell *cell)
{
    enter();
    cameraSetCell(cameraOf(handleFrom(this)), handleFrom(cell));
    leave();
}

// Camera::resolveVisibility and Commander::Viewer::getScissor: DpvsQuery.cpp

// ---- Frustum, Commander ---------------------------------------------------------------------------------------------------------------------------------------------------------------

DPVS::Frustum::Frustum() : left(0), right(0), top(0), bottom(0), zNear(0), zFar(0), type(0) {}

DPVS::Commander::Commander() : m_implementation(nullptr)
{
    enter();
    ImpCommanderHeader *const c = static_cast<ImpCommanderHeader *>(allocate(originalSize<ImpCommanderHeader>()));
    if (!c)
    {
        m_implementation = nullptr;
        leave();
        return;
    }
    c->viewer = nullptr;
    c->f04 = 0;
    for (float &v : c->color)
        v = 0.0f;
    c->debugMask = 1;
    c->bufferMask = 1;
    c->buffer = nullptr;
    c->f24 = 0;
    c->f28 = 0;
    c->commander = this;
    c->instanceObject = nullptr;
    for (auto &pair : c->line2d)
        pair[0] = pair[1] = 0.0f;
    for (auto &triple : c->line3d)
        triple[0] = triple[1] = triple[2] = 0.0f;
    c->cell = nullptr;
    c->previous = nullptr;
    c->next = g_commanders;
    if (g_commanders)
        g_commanders->previous = c;
    g_commanders = c;
    m_implementation = c;
    leave();
}

DPVS::Commander::~Commander()
{
    enter();
    ImpCommanderHeader *const c = static_cast<ImpCommanderHeader *>(m_implementation);
    if (c)
    {
        if (!c->previous)
            g_commanders = c->next;
        else
            c->previous->next = c->next;
        if (c->next)
            c->next->previous = c->previous;
        c->previous = nullptr;
        c->next = nullptr;
        commanderImplementation(c->commander) = nullptr;
        c->instanceObject = nullptr;
        release(c);
    }
    leave();
}

const DPVS::Commander::Viewer *DPVS::Commander::getViewer() const
{
    return static_cast<const Viewer *>(static_cast<const ImpCommanderHeader *>(m_implementation)->viewer);
}

const DPVS::Commander::Instance *DPVS::Commander::getInstance() const
{
    ImpCommanderHeader *const c = static_cast<ImpCommanderHeader *>(m_implementation);
    return c->instanceObject ? reinterpret_cast<const Instance *>(&c->instanceObject) : nullptr;
}

DPVS::Cell *DPVS::Commander::getCell() const { return static_cast<Cell *>(static_cast<const ImpCommanderHeader *>(m_implementation)->cell); }

DPVS::Object *DPVS::Commander::Instance::getObject() const
{
    void *const imp = *reinterpret_cast<void *const *>(this);
    return imp ? reinterpret_cast<Object *>(handleOf(imp)) : nullptr;
}

