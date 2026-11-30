// SnapshotTestSupport.h -- TEST-ONLY.  A recording WorldSnapshot::Engine: fake objects and templates that log every operation the snapshot code performs on them.
//
// The unit test drives WorldSnapshot against it.  The fake object keeps the memory layout the original reads and writes
// behind the vtable (the transform copied into +0x50 .. +0x7f, the vtable at +0) and every operation is logged with identities that do not depend on addresses
// (creation serial numbers, template names, network ids).
#ifndef SWG_TESTS_SNAPSHOT_SNAPSHOTTESTSUPPORT_H
#define SWG_TESTS_SNAPSHOT_SNAPSHOTTESTSUPPORT_H

#include "WorldSnapshot.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace snaptest
{
    // optional vtables given to the fake templates and objects (null in the unit test)
    inline const void *&objectVtable() { static const void *v = nullptr; return v; }
    inline const void *&templateVtable() { static const void *v = nullptr; return v; }
    inline const void *&autoDeltaVtable() { static const void *v = nullptr; return v; }

    struct FakeTemplate
    {
        const void *vtable;            // +0 (templateVtable(), null in the unit test)
        const char *portalFilePointer = nullptr;   // what the original reads behind the result of getPortalLayoutFilename (its first dword)
        std::string name;
        std::string portalLayoutFile;  // what getPortalLayoutFileName answers
        bool extractOk = false;        // extractPortalLayoutCrc succeeds
        uint32_t portalCrc = 0;        // ... with this value
        bool isCell = false;           // setCellIfCellObject is true for its objects
        bool hasPortal = false;        // getPortalProperty != 0 for its objects
        uint32_t tag = 0x53544154;     // getId ('STAT'); 'CCLT' = 0x43434c54 cell, 'SBOT' = 0x53424f54 building
        bool loadable = true;
        int refs = 0;
    };

    // memory layout the original code touches: vtable at +0, the object to parent transform at +0x50 (12 floats; position at +0x5c / +0x6c / +0x7c), for cell
    // objects the AutoDeltaVariable<int> of the cell number at +0x288 (vptr) with the current value at +0x294
    struct FakeObject
    {
        const void *vtable;            // +0
        unsigned char raw[0x2c0 - 4];  // +4 .. +0x2bf  (the transform lives in here)
        int *cellValuePointer() { return reinterpret_cast<int *>(raw + (0x294 - 4)); }
        int networkIdWords[2] = { 0, 0 };   // what the original reads behind the result of Object::getNetworkId (lo, hi)
        int serial = 0;                // host data (>= 0x100)
        int id = 0;
        bool idSet = false;
        bool inWorld = false;
        bool destroyed = false;
        bool cachedOnly = true;
        bool clientCached = false;
        bool isCell = false;
        bool hasPortal = false;
        int cellIndex = -1;               // the last cell number a cell object was given
        int containedBy = 0;
        std::string templateName;
    };
    static_assert(offsetof(FakeObject, serial) >= 0x2c0, "the host fields stay behind the area the original code uses");

    struct FakeCell
    {
        const void *pad;               // +0
        FakeObject *owner;             // +4
    };

    class RecordingEngine : public WorldSnapshot::Engine
    {
    public:
        std::vector<std::string> log;
        std::map<std::string, FakeTemplate *> templates;           // by name
        std::map<uint32_t, FakeTemplate *> templatesByCrc;
        std::map<int, FakeObject *> world;                         // by network id (set by setNetworkId, removed by destroyObject)
        std::vector<FakeObject *> all;                             // every object ever made, in creation order
        std::vector<const CellProperty *> visibleCells;
        FakeCell worldCell = { nullptr, nullptr };
        bool singlePlayer = false, ignorePob = false, preload = true;
        float splitTime = 0.0f;                                    // answer of the preload stopwatch
        int64_t counter = 0;
        std::vector<float> splitSequence;                          // consumed first; then splitTime
        size_t splitIndex = 0;
        bool logQueries = true;                                    // find / inWorld / cachedOnly ... are logged as well

        virtual ~RecordingEngine()
        {
            for (size_t i = 0; i < all.size(); ++i)
                delete all[i];
            for (std::map<std::string, FakeTemplate *>::iterator i = templates.begin(); i != templates.end(); ++i)
                delete i->second;
        }

        FakeTemplate &addTemplate(const std::string &name, uint32_t crc, uint32_t tag = 0x53544154)
        {
            FakeTemplate *t = new FakeTemplate;
            t->vtable = templateVtable();
            t->name = name;
            t->tag = tag;
            templates[name] = t;
            if (crc)
                templatesByCrc[crc] = t;
            return *t;
        }
        FakeTemplate *templateByName(const char *name) const
        {
            std::map<std::string, FakeTemplate *>::const_iterator i = templates.find(name);
            return i == templates.end() ? nullptr : i->second;
        }

        bool logEnabled = true;                                    // off when no log is wanted (the queries are not formatted)
        void note(const char *format, ...)
        {
            if (!logEnabled)
                return;
            char buffer[512];
            va_list args;
            va_start(args, format);
            std::vsnprintf(buffer, sizeof(buffer), format, args);
            va_end(args);
            log.push_back(buffer);
        }
        static FakeObject *obj(const Object *o) { return reinterpret_cast<FakeObject *>(const_cast<Object *>(o)); }
        static FakeTemplate *tmpl(const ObjectTemplate *t) { return reinterpret_cast<FakeTemplate *>(const_cast<ObjectTemplate *>(t)); }
        static Object *asObject(FakeObject *o) { return reinterpret_cast<Object *>(o); }
        static const ObjectTemplate *asTemplate(FakeTemplate *t) { return reinterpret_cast<const ObjectTemplate *>(t); }

        // ---- Engine -------------------------------------------------------------------------------------------------------------------------
        virtual Object *findObject(int id)
        {
            std::map<int, FakeObject *>::iterator i = world.find(id);
            FakeObject *o = i == world.end() ? nullptr : i->second;
            if (logQueries)
            {
                if (o)
                    note("find %d -> #%d", id, o->serial);
                else
                    note("find %d -> none", id);
            }
            return asObject(o);
        }
        virtual bool isInWorld(const Object *o)
        {
            const bool r = obj(o)->inWorld;
            if (logQueries)
                note("isInWorld #%d -> %d", obj(o)->serial, r ? 1 : 0);
            return r;
        }
        virtual void addToWorld(Object *o) { obj(o)->inWorld = true; note("addToWorld #%d", obj(o)->serial); }
        virtual void removeFromWorld(Object *o) { obj(o)->inWorld = false; note("removeFromWorld #%d", obj(o)->serial); }
        virtual void destroyObject(Object *o)
        {
            FakeObject *f = obj(o);
            note("destroy #%d", f->serial);
            f->destroyed = true;
            f->inWorld = false;
            if (f->idSet)
            {
                std::map<int, FakeObject *>::iterator i = world.find(f->id);
                if (i != world.end() && i->second == f)
                    world.erase(i);
            }
        }
        virtual bool isClientCachedOnly(Object *o)
        {
            const bool r = obj(o)->cachedOnly;
            if (logQueries)
                note("cachedOnly #%d -> %d", obj(o)->serial, r ? 1 : 0);
            return r;
        }

        virtual const ObjectTemplate *fetchTemplate(const char *name)
        {
            FakeTemplate *t = templateByName(name);
            if (t && !t->loadable)
                t = nullptr;
            note("fetch %s -> %d", name, t ? 1 : 0);
            if (t)
                ++t->refs;
            return asTemplate(t);
        }
        virtual uint32_t fetchTemplateTag(uint32_t crc)
        {
            std::map<uint32_t, FakeTemplate *>::iterator i = templatesByCrc.find(crc);
            const uint32_t tag = (i == templatesByCrc.end() || !i->second->loadable) ? 0 : i->second->tag;
            note("tag %08x -> %08x", crc, tag);
            return tag;
        }
        virtual bool lookUpTemplateName(uint32_t crc, std::string &name)
        {
            std::map<uint32_t, FakeTemplate *>::iterator i = templatesByCrc.find(crc);
            name = i == templatesByCrc.end() ? std::string() : i->second->name;
            note("lookUp %08x -> %s", crc, name.c_str());
            return i != templatesByCrc.end();
        }
        virtual void preloadTemplate(const ObjectTemplate *t) { note("preload %s", tmpl(t)->name.c_str()); }
        virtual void releaseTemplate(const ObjectTemplate *t) { --tmpl(t)->refs; note("release %s", tmpl(t)->name.c_str()); }
        virtual const char *getPortalLayoutFileName(const ObjectTemplate *t)
        {
            note("pobFile %s", tmpl(t)->name.c_str());
            tmpl(t)->portalFilePointer = tmpl(t)->portalLayoutFile.c_str();
            return tmpl(t)->portalFilePointer;
        }
        virtual bool extractPortalLayoutCrc(const char *fileName, uint32_t &crc)
        {
            // the file name identifies the template that owns it
            for (std::map<std::string, FakeTemplate *>::iterator i = templates.begin(); i != templates.end(); ++i)
                if (i->second->portalLayoutFile == fileName && i->second->extractOk)
                {
                    crc = i->second->portalCrc;
                    note("extract %s -> %08x", fileName, crc);
                    return true;
                }
            note("extract %s -> none", fileName);
            return false;
        }
        virtual Object *createObjectFromTemplate(const ObjectTemplate *t)
        {
            FakeObject *o = new FakeObject;
            std::memset(o->raw, 0, sizeof(o->raw));
            o->vtable = objectVtable();
            *reinterpret_cast<const void **>(o->raw + (0x288 - 4)) = autoDeltaVtable();
            *o->cellValuePointer() = -1;
            o->serial = static_cast<int>(all.size());
            o->templateName = tmpl(t)->name;
            o->isCell = tmpl(t)->isCell;
            o->hasPortal = tmpl(t)->hasPortal;
            all.push_back(o);
            note("createObject %s -> #%d", o->templateName.c_str(), o->serial);
            return asObject(o);
        }
        virtual void setClientCached(Object *o) { obj(o)->clientCached = true; note("setClientCached #%d", obj(o)->serial); }
        // the position behind the transform copy (what the original passes to positionAndRotationChanged): +0x5c / +0x6c / +0x7c
        void noteTransform(FakeObject *f)
        {
            const float *m = reinterpret_cast<const float *>(f->raw + (0x50 - 4));
            note("setTransform #%d %.3f %.3f %.3f", f->serial, m[3], m[7], m[11]);
        }
        virtual void setTransform(Object *o, const Transform &t)
        {
            std::memcpy(obj(o)->raw + (0x50 - 4), &t, sizeof(Transform));
            noteTransform(obj(o));
        }
        virtual void setNetworkId(Object *o, int id)
        {
            FakeObject *f = obj(o);
            f->id = id;
            f->idSet = true;
            world[id] = f;
            note("setNetworkId #%d %d", f->serial, id);
        }
        virtual void createDefaultController(Object *o) { note("createDefaultController #%d", obj(o)->serial); }
        virtual void addObjectNotifications(Object *o) { note("addObjectNotifications #%d", obj(o)->serial); }
        virtual void beginBaselines(Object *o) { note("beginBaselines #%d", obj(o)->serial); }
        virtual void setContainedBy(Object *o, int containerId) { obj(o)->containedBy = containerId; note("setContainedBy #%d %d", obj(o)->serial, containerId); }
        virtual bool hasPortalProperty(Object *o)
        {
            note("hasPortal #%d -> %d", obj(o)->serial, obj(o)->hasPortal ? 1 : 0);
            return obj(o)->hasPortal;
        }
        bool castToCell(FakeObject *f)
        {
            note("dynamicCast #%d -> %d", f->serial, f->isCell ? 1 : 0);
            return f->isCell;
        }
        virtual bool setCellIfCellObject(Object *o, int cellIndex)
        {
            FakeObject *f = obj(o);
            if (!castToCell(f))
                return false;
            if (cellIndex != *f->cellValuePointer())
                autoDeltaSet(f, cellIndex);
            return true;
        }
        // the AutoDeltaVariable<int>::set of the cell number (the original reaches it through the vtable at +0x288)
        void autoDeltaSet(FakeObject *f, int value)
        {
            note("cellSet #%d %d", f->serial, value);
            *f->cellValuePointer() = value;
            f->cellIndex = value;
        }
        virtual void addPortalCrossingNotification(Object *o) { note("portalCrossing #%d", obj(o)->serial); }
        virtual void endBaselines(Object *o) { note("endBaselines #%d", obj(o)->serial); }

        virtual const std::vector<const CellProperty *> &getVisibleCells()
        {
            if (logQueries)
                note("visibleCells %d", static_cast<int>(visibleCells.size()));
            return visibleCells;
        }
        virtual const CellProperty *getWorldCellProperty() { return reinterpret_cast<const CellProperty *>(&worldCell); }
        virtual Object *getCellOwner(const CellProperty *cell) { return asObject(reinterpret_cast<const FakeCell *>(cell)->owner); }
        virtual int getNetworkIdInt(const Object *o)
        {
            if (logQueries)
                note("networkId #%d -> %d", obj(o)->serial, obj(o)->id);
            obj(o)->networkIdWords[0] = obj(o)->id;
            obj(o)->networkIdWords[1] = obj(o)->id >> 31;
            return obj(o)->id;
        }
        virtual bool getSinglePlayer() { return singlePlayer; }
        virtual bool getIgnorePobChanges() { return ignorePob; }
        virtual bool getPreloadWorldSnapshot() { return preload; }
        virtual float getPreloadSplitTime(int64_t)
        {
            const float v = splitIndex < splitSequence.size() ? splitSequence[splitIndex++] : splitTime;
            note("splitTime -> %g", v);
            return v;
        }
        virtual int64_t getCounter() { return ++counter; }
    };
}

#endif
