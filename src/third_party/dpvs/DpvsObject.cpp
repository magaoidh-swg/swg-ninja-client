// dpvs.dll: ImpObject, the region of influence and the physical portal
// DpvsObject.cpp
//
#include "DpvsDatabase.h"
#include "DpvsLibrary.h"
#include "DpvsMath.h"
#include "DpvsVisibility.h"

#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    namespace
    {
        ImpObject *g_objects = nullptr;    // the list of every object
        i32 g_portalIds = 0;

        ImpCell *cellImplementation(PublicObject *cell) { return implementationOf<ImpCell>(cell); }

        void releaseHandle(void *implementation) { reinterpret_cast<DPVS::ReferenceCount *>(handleOf(implementation))->release(); }
        void addReferenceHandle(PublicObject *handle) { reinterpret_cast<DPVS::ReferenceCount *>(handle)->addReference(); }

        // the object out of its cell's dirty list
        void unlinkDirty(ImpObject *self, PublicObject *cell)
        {
            ImpCell *const c = cellImplementation(cell);
            if (!self->dirtyPrevious)
                c->dirtyHead = self->dirtyNext;
            else
                self->dirtyPrevious->dirtyNext = self->dirtyNext;
            if (!self->dirtyNext)
                c->dirtyTail = self->dirtyPrevious;
            else
                self->dirtyNext->dirtyPrevious = self->dirtyPrevious;
            self->dirtyPrevious = nullptr;
            self->dirtyNext = nullptr;
            self->flags &= ~8u;
        }

        // moves the object to the front of the cell's dirty list
        void markDirty(ImpObject *self)
        {
            PublicObject *const cell = self->cell;
            if (!cell)
                return;
            if (self->flags & 8)
                unlinkDirty(self, cell);
            self->flags |= 8;
            ImpCell *const c = cellImplementation(cell);
            ImpObject *const head = c->dirtyHead;
            self->dirtyNext = head;
            self->dirtyPrevious = nullptr;
            if (head)
                head->dirtyPrevious = self;
            else
                c->dirtyTail = self;
            c->dirtyHead = self;
            self->dirtyTime = g_currentTime;
            self->flags = (((self->flags & 0x10u) | 2u) << 1) | (self->flags & 0xffffffdfu);
        }

        void setCost(ImpObject *self, float cost)
        {
            if (cost > 23000.0f)
                self->cost = cost;
            else
                self->cost = 23000.0f;
        }

        // the type in bits 23-25; types 3 and 4 also set bit 22
        void setType(ImpObject *self, u32 type)
        {
            const u32 f = self->flags;
            const u32 t = (type & 7u) << 23;
            self->flags = t | (f & 0xfc7fffffu);
            if (type != 3 && type != 4)
                self->flags = t | (f & 0xfc3fffffu);
            else
                self->flags = t | (f & 0xfc3fffffu) | 0x400000u;
        }

        void setVisible(ImpObject *self, u8 visible)
        {
            const u32 f = self->flags;
            if (visible == static_cast<u8>((f >> 6) & 1))
                return;
            const u32 n = ((visible & 1u) << 6) | (f & 0xffffffbfu);
            self->flags = n;
            if (self->cell)
                cellUpdateObject(cellImplementation(self->cell), handleOf(self), ((n >> 6) & 1u) != 0);
            markDirty(self);
            if (self->flags & 0x40)
                self->flags |= 0x20;
        }

        // visible = enabled, and the visibility parent (if any) visible; the children follow
        void updateVisibility(ImpObject *self)
        {
            u8 want = static_cast<u8>((self->flags >> 7) & 1);
            if (self->parentLink && self->parentLink->parent && !(self->parentLink->parent->flags & 0x40))
                want = 0;
            if (static_cast<u8>((self->flags >> 6) & 1) == want)
                return;
            setVisible(self, want);
            for (VisibilityLink *l = self->children; l; l = l->next)
                updateVisibility(l->child);
        }

        void setEnabled(ImpObject *self, u8 enabled)
        {
            self->flags = ((enabled & 1u) << 7) | (self->flags & 0xffffff7fu);
            updateVisibility(self);
        }

        // Object::set(7): bit 19; not for portal and region types (bit 22)
        void setUnbounded(ImpObject *self, u8 value)
        {
            const u32 f = self->flags;
            if (static_cast<u8>((f >> 19) & 1) == value || ((f >> 22) & 1))
                return;
            const u32 n = ((value & 1u) << 19) | (f & 0xfff7ffffu);
            self->flags = n;
            if (self->cell)
                cellUpdateObject(cellImplementation(self->cell), handleOf(self), ((n >> 6) & 1u) != 0);
            markDirty(self);
            if (self->flags & 0x40)
                self->flags |= 0x20;
        }

        // bit 17 = the write model is a mesh (+0x44 & 2) and bit 18 is set
        void updateWriteFlag(ImpObject *self)
        {
            if (self->writeModel && (self->writeModel->flags & 2) && (self->flags & 0x40000))
                self->flags |= 0x20000;
            else
                self->flags &= 0xfffdffffu;
        }

        void clearChildren(ImpObject *self)
        {
            while (self->children)
                objectSetVisibilityParent(self->children->child, nullptr);
        }

        void destroyObject(ImpObject *self);
        void objectDeletingDestructor(ImpObject *self, u32 flags);
        void regionDeletingDestructor(ImpObject *self, u32 flags);
        void portalDeletingDestructor(ImpObject *self, u32 flags);
    }

    const ObjectVtable kImpObjectVtable = {&objectDeletingDestructor, nullptr};
    const ObjectVtable kImpPhysicalPortalVtable = {&portalDeletingDestructor, &portalCameraThrough};
    const ObjectVtable kImpRegionOfInfluenceVtable = {&regionDeletingDestructor, nullptr};
    DPVS_REGISTER_TABLE(kImpObjectVtable, 0x61a392a0);
    DPVS_REGISTER_TABLE(kImpPhysicalPortalVtable, 0x61a392b0);
    DPVS_REGISTER_TABLE(kImpRegionOfInfluenceVtable, 0x61a392b8);

    namespace
    {
        void destroyObject(ImpObject *self)
        {
            self->vtable = &kImpObjectVtable;
            if (self->children)
                clearChildren(self);
            if (self->flags & 1)
                objectSetVisibilityParent(self, nullptr);
            PublicObject *const cell = self->cell;
            if (cell)
            {
                if (self->flags & 8)
                    unlinkDirty(self, cell);
                cellRemoveObject(cellImplementation(cell), handleOf(self));
            }
            self->cell = nullptr;
            if (self->globalNext)
                self->globalNext->globalPrevious = self->globalPrevious;
            if (!self->globalPrevious)
                g_objects = self->globalNext;
            else
                self->globalPrevious->globalNext = self->globalNext;
            --g_counts.objects;
            if (self->flags & 0x100000)
            {
                if (self->motion)
                    release(self->motion);
                self->motion = nullptr;
                self->flags &= 0xffefffffu;
            }
            releaseHandle(self->model);
            if (self->writeModel)
                releaseHandle(self->writeModel);
        }

        void objectDeletingDestructor(ImpObject *self, u32 flags)
        {
            destroyObject(self);
            if (flags & 1)
                std::free(self);
        }

        void destroyRegion(ImpObject *self)
        {
            self->vtable = &kImpRegionOfInfluenceVtable;
            --g_counts.regions;
            destroyObject(self);
        }
        void regionDeletingDestructor(ImpObject *self, u32 flags)
        {
            destroyRegion(self);
            if (flags & 1)
                std::free(self);
        }

        void destroyPortal(ImpPhysicalPortal *self)
        {
            self->object.vtable = &kImpPhysicalPortalVtable;
            --g_counts.portals;
            portalSetTargetCell(self, nullptr);
            PointerSet *const set = self->set;
            const i32 n = set->count;
            uptr *const list = n > 0 ? static_cast<uptr *>(allocate(static_cast<u32>(n) * originalSize<uptr>())) : nullptr;
            set->copyValues(list);
            if (n > 0)
                unimplemented(0x61a0ced0, "the objects of a physical portal's own set");
            PointerSet *const s = self->set;
            if (s)
            {
                if (s->buckets != s->inlineBuckets && s->buckets)
                {
                    release(s->buckets);
                    if (s->entries)
                        release(reinterpret_cast<u8 *>(s->entries) - 0x10);
                }
                release(s);
            }
            release(list);
            if (self->fc8)
                reinterpret_cast<DPVS::ReferenceCount *>(self->fc8)->release();
            destroyObject(&self->object);
        }
        void portalDeletingDestructor(ImpObject *self, u32 flags)
        {
            destroyPortal(reinterpret_cast<ImpPhysicalPortal *>(self));
            if (flags & 1)
                std::free(self);
        }
    }

    // the list of every object (the query's frame counter clears their stamps)
    ImpObject *firstObject() { return g_objects; }

    void constructObject(ImpObject *self, PublicObject *model)
    {
        self->databaseMask = 0;
        self->clipMask = 0;
        self->model = nullptr;
        self->writeModel = nullptr;
        self->flags = (self->flags & 0x808507f6u) | 0x8507f6u;
        self->cost = 46000.0f;
        self->writeCost = 46000.0f;
        std::memset(self->cellBox, 0, sizeof(self->cellBox));
        self->parentLink = nullptr;
        self->children = nullptr;
        self->hiddenStamp = 0;
        self->created = g_currentTime;
        std::memset(self->occlusionWords, 0, sizeof(self->occlusionWords));
        self->cell = nullptr;
        self->cellPrevious = nullptr;
        self->cellNext = nullptr;
        self->globalPrevious = nullptr;
        self->globalNext = nullptr;
        self->links = nullptr;
        self->dirtyPrevious = nullptr;
        self->dirtyNext = nullptr;
        self->dirtyTime = 0.0f;
        self->motion = nullptr;
        self->vtable = &kImpObjectVtable;
        handleOf(self)->databaseId = 0;
        static const Matrix3x4 identity = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
        self->objectToCell = identity;
        ++g_counts.objects;
        if (g_objects)
            g_objects->globalPrevious = self;
        self->globalNext = g_objects;
        g_objects = self;
        objectSetTestModel(self, model);
        setCost(self, self->model->vtable->getCost(self->model));
    }

    void constructRegionOfInfluence(ImpObject *self, PublicObject *model)
    {
        constructObject(self, model);
        self->vtable = &kImpRegionOfInfluenceVtable;
        setType(self, 2);
        self->flags &= 0xfffffdffu;
        setCost(self, 10000.0f);
        ++g_counts.regions;
    }

    void constructPhysicalPortal(ImpPhysicalPortal *self, PublicObject *model, PublicObject *targetCell)
    {
        constructObject(&self->object, model);
        self->fc8 = nullptr;
        self->targetCell = nullptr;
        self->id = g_portalIds++;
        self->weight = 1.0f;
        PointerSet *set = static_cast<PointerSet *>(allocate(originalSize<PointerSet>()));
        if (set)
            set->construct();
        self->set = set;
        self->object.vtable = &kImpPhysicalPortalVtable;
        setType(&self->object, 3);
        portalSetTargetCell(self, targetCell);
        setCost(&self->object, 1e7f);
        ++g_counts.portals;
    }

    void portalSetTargetCell(ImpPhysicalPortal *self, PublicObject *cell)
    {
        if (self->targetCell)
            implementationOf<ImpCell>(self->targetCell)->portals.remove(reinterpret_cast<uptr>(self));
        self->targetCell = cell;
        if (cell)
            implementationOf<ImpCell>(cell)->portals.insert(reinterpret_cast<uptr>(self));
    }

    void objectSetTestModel(ImpObject *self, PublicObject *model)
    {
        ImpModel *const imp = implementationOf<ImpModel>(model);
        if (self->model == imp)
            return;
        addReferenceHandle(model);
        if (self->model)
            releaseHandle(self->model);
        self->model = imp;
        markDirty(self);
        self->flags |= 0x20;
    }

    void objectSetWriteModel(ImpObject *self, PublicObject *model)
    {
        ImpModel *const imp = model ? implementationOf<ImpModel>(model) : nullptr;
        if (self->writeModel == imp)
            return;
        if (imp)
            addReferenceHandle(model);
        if (self->writeModel)
            releaseHandle(self->writeModel);
        self->writeModel = imp;
        updateWriteFlag(self);
    }

    void objectSetVisibilityParent(ImpObject *self, ImpObject *parent)
    {
        VisibilityLink *link = self->parentLink;
        if (link && link->parent == parent)
            return;
        if (link)
        {
            if (!link->previous)
                link->parent->children = link->next;
            else
                link->previous->next = link->next;
            if (link->next)
                link->next->previous = link->previous;
            release(link);
            self->parentLink = nullptr;
            self->flags &= 0xfffffffeu;
        }
        if (parent)
        {
            link = static_cast<VisibilityLink *>(allocate(originalSize<VisibilityLink>()));
            self->parentLink = link;
            self->flags |= 1;
            link->parent = parent;
            link->child = self;
            link->previous = nullptr;
            link->next = parent->children;
            if (parent->children)
                parent->children->previous = link;
            parent->children = link;
        }
        updateVisibility(self);
    }

    void objectSetCell(ImpObject *self, PublicObject *cell)
    {
        PublicObject *const old = self->cell;
        if (cell == old)
            return;
        if (old && (self->flags & 8))
            unlinkDirty(self, old);
        self->cell = cell;
        if (old)
            cellRemoveObject(cellImplementation(old), handleOf(self));
        if (self->cell)
        {
            cellAddObject(cellImplementation(self->cell), handleOf(self));
            cellUpdateObject(cellImplementation(self->cell), handleOf(self), ((self->flags >> 6) & 1u) != 0);
        }
        markDirty(self);
        self->flags |= 0x20;
    }

    void objectSetMatrix(ImpObject *self, const Matrix3x4 &m)
    {
        ++g_stats.objectMatrixSets;
        const bool uniform = isUniformScale(m);
        if (self->flags & 0x100000)
        {
            const X87::Rounder q;
            float *const motion = self->motion;
            const double now = g_currentTime;
            const double elapsed = q(now - motion[1]);
            const float elapsedF = static_cast<float>(elapsed);
            if (!(elapsed < static_cast<double>(0.3f)) && elapsed == elapsed)
            {
                const double x = m.m[3];
                const float y = m.m[7];
                const float z = m.m[11];
                const double dx = q(x - motion[2]);
                const float dy = static_cast<float>(q(static_cast<double>(y) - motion[3]));
                const float dz = static_cast<float>(q(static_cast<double>(z) - motion[4]));
                const double inverse = q(1.0 / elapsedF);
                const float inverseF = static_cast<float>(inverse);
                const double vx = q(dx * inverse);
                motion[6] = static_cast<float>(q(static_cast<double>(dy) * inverseF));
                motion[7] = static_cast<float>(q(static_cast<double>(dz) * inverseF));
                motion[5] = static_cast<float>(vx);
                motion[2] = static_cast<float>(x);
                motion[3] = y;
                motion[4] = z;
                motion[1] = static_cast<float>(now);
            }
        }
        const u32 *const a = reinterpret_cast<const u32 *>(m.m);
        const u32 *const b = reinterpret_cast<const u32 *>(self->objectToCell.m);
        for (int i = 0; i < 12; ++i)
            if (a[i] != b[i])
            {
                std::memcpy(self->objectToCell.m, m.m, sizeof(self->objectToCell.m));
                self->flags = ((uniform ? 1u : 0u) << 16) | (self->flags & 0xfffeffffu);
                markDirty(self);
                return;
            }
    }

    // the body of Object::set
    void objectSet(ImpObject *self, int property, bool value)
    {
        const u32 v = value ? 1u : 0u;
        switch (property)
        {
        case 0:
            setEnabled(self, static_cast<u8>(v));
            break;
        case 1:
            self->flags = (v << 10) | (self->flags & 0xfffffbffu);
            break;
        case 2:
            self->flags = (v << 9) | (self->flags & 0xfffffdffu);
            break;
        case 3:
            self->flags = (v << 12) | (self->flags & 0xffffefffu);
            break;
        case 4:
            self->flags = (v << 13) | (self->flags & 0xffffdfffu);
            break;
        case 5:
            self->flags = (v << 11) | (self->flags & 0xfffff7ffu);
            break;
        case 6:
            self->flags = (v << 21) | (self->flags & 0xffdfffffu);
            break;
        case 7:
            setUnbounded(self, static_cast<u8>(v));
            break;
        case 8:
            self->flags = (v << 18) | (self->flags & 0xfffbffffu);
            updateWriteFlag(self);
            break;
        case 9:
            self->flags = (v << 14) | (self->flags & 0xffffbfffu);
            break;
        default:
            break;
        }
    }

    // the body of Object::test
    bool objectTest(const ImpObject *self, int property)
    {
        const u32 f = self->flags;
        switch (property)
        {
        case 0:
            return ((f >> 7) & 1) != 0;
        case 1:
            return ((f >> 10) & 1) != 0;
        case 2:
            return ((f >> 9) & 1) != 0;
        case 3:
            return ((f >> 12) & 1) != 0;
        case 4:
            return ((f >> 13) & 1) != 0;
        case 5:
            return ((f >> 11) & 1) != 0;
        case 6:
            return ((f >> 21) & 1) != 0;
        case 7:
            return ((f >> 19) & 1) != 0;
        case 8:
            return ((f >> 18) & 1) != 0;
        case 9:
            return ((f >> 14) & 1) != 0;
        default:
            return false;
        }
    }
}
