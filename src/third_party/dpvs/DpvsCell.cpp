// dpvs.dll: ImpCell (the implementation of DPVS::Cell)
// DpvsCell.cpp
//
#include "DpvsDatabase.h"
#include "DpvsLibrary.h"
#include "DpvsMath.h"

namespace dpvs
{
    namespace
    {
        ImpCell *g_cells = nullptr;        // the list of every cell

        void cellBaseDeletingDestructor(ImpCell *self, u32 flags);
        void cellDeletingDestructor(ImpCell *self, u32 flags);

        const CellVtable kCellBaseVtable = {&cellBaseDeletingDestructor};
        const CellVtable kImpCellVtable = {&cellDeletingDestructor};
        DPVS_REGISTER_TABLE(kCellBaseVtable, 0x61a39194);
        DPVS_REGISTER_TABLE(kImpCellVtable, 0x61a39190);

        void cellBaseDeletingDestructor(ImpCell *self, u32 flags)
        {
            self->vtable = &kCellBaseVtable;
            if (flags & 1)
                std::free(self);
        }

        void destroyCell(ImpCell *self)
        {
            self->vtable = &kImpCellVtable;
            // the portals that lead into this cell lose their target
            const i32 portals = self->portals.count;
            uptr *list = portals > 0 ? static_cast<uptr *>(allocate(static_cast<u32>(portals) * originalSize<uptr>())) : nullptr;
            self->portals.copyValues(list);
            for (i32 i = 0; i < portals; ++i)
                portalSetTargetCell(reinterpret_cast<ImpPhysicalPortal *>(list[i]), nullptr);
            release(list);
            // the cameras in this cell leave it
            const i32 cameras = self->cameras.count;
            list = cameras > 0 ? static_cast<uptr *>(allocate(static_cast<u32>(cameras) * originalSize<uptr>())) : nullptr;
            self->cameras.copyValues(list);
            for (i32 i = 0; i < cameras; ++i)
            {
                DPVS::Camera *const camera = reinterpret_cast<DPVS::Camera *>(list[i]);
                camera->setCell(nullptr);
                camera->addReference();
                camera->release();
            }
            release(list);
            // and so do the objects
            while (self->objects)
            {
                ImpObject *const object = self->objects;
                objectSetCell(object, nullptr);
                DPVS::Object *const handle = reinterpret_cast<DPVS::Object *>(handleOf(object));
                handle->addReference();
                handle->release();
            }
            DatabaseHandle *const database = self->database;
            if (database)
            {
                destroyDatabase(database);
                release(database);
            }
            self->database = nullptr;
            if (!self->previous)
                g_cells = self->next;
            else
                self->previous->next = self->next;
            if (self->next)
                self->next->previous = self->previous;
            --g_counts.cells;
            if (self->portals.buckets != self->portals.inlineBuckets && self->portals.buckets)
            {
                release(self->portals.buckets);
                if (self->portals.entries)
                    release(reinterpret_cast<u8 *>(self->portals.entries) - 0x10);
            }
            if (self->cameras.buckets != self->cameras.inlineBuckets && self->cameras.buckets)
            {
                release(self->cameras.buckets);
                if (self->cameras.entries)
                    release(reinterpret_cast<u8 *>(self->cameras.entries) - 0x10);
            }
            self->vtable = &kCellBaseVtable;
        }

        void cellDeletingDestructor(ImpCell *self, u32 flags)
        {
            destroyCell(self);
            if (flags & 1)
                std::free(self);
        }

        void setIdentity(Matrix3x4 &m)
        {
            static const Matrix3x4 identity = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
            m = identity;
        }
    }

    void constructCell(ImpCell *self)
    {
        self->dirtyHead = nullptr;
        self->dirtyTail = nullptr;
        self->vtable = &kCellBaseVtable;
        self->previous = nullptr;
        self->next = nullptr;
        self->objects = nullptr;
        DatabaseHandle *database = static_cast<DatabaseHandle *>(allocate(originalSize<DatabaseHandle>()));
        if (database)
            constructDatabase(database);
        self->database = database;
        self->cameras.construct();
        self->portals.construct();
        setIdentity(self->cellToWorld);
        setIdentity(self->worldToCell);
        self->flags = static_cast<u8>((self->flags & 0xfd) | 1);
        self->vtable = &kImpCellVtable;
        ++g_counts.cells;
        if (g_cells)
            g_cells->previous = self;
        self->next = g_cells;
        g_cells = self;
    }

    void cellSet(ImpCell *self, int property, bool value)
    {
        if (property == 0)
            self->flags = static_cast<u8>(((self->flags ^ static_cast<u8>(value)) & 1) ^ self->flags);
        else if (property == 1)
            self->flags = static_cast<u8>(((static_cast<u8>(value) & 1) << 1) | (self->flags & 0xfd));
    }

    void cellSetMatrix(ImpCell *self, const Matrix3x4 &m)
    {
        self->cellToWorld = m;
        inverse3x4(self->worldToCell, self->cellToWorld);
    }

    void cellAddObject(ImpCell *self, PublicObject *object)
    {
        ImpObject *const imp = implementationOf<ImpObject>(object);
        imp->cellPrevious = nullptr;
        imp->cellNext = self->objects;
        if (self->objects)
            self->objects->cellPrevious = imp;
        self->objects = imp;
    }

    void cellUpdateObject(ImpCell *self, PublicObject *object, bool insert)
    {
        ImpObject *const imp = implementationOf<ImpObject>(object);
        databaseRemove(self->database, imp);
        if (insert)
            databaseInsert(self->database, imp);
    }

    void cellRemoveObject(ImpCell *self, PublicObject *object)
    {
        ImpObject *const imp = implementationOf<ImpObject>(object);
        if (!imp->cellPrevious)
            self->objects = imp->cellNext;
        else
            imp->cellPrevious->cellNext = imp->cellNext;
        if (imp->cellNext)
            imp->cellNext->cellPrevious = imp->cellPrevious;
        imp->cellPrevious = nullptr;
        imp->cellNext = nullptr;
        databaseRemove(self->database, imp);
    }
}
