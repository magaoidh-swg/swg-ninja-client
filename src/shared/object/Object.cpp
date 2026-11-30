// Object.cpp -- see Object.h.
//
// Numerical fidelity: the original runs the x87 at 53 bit precision.  Where a function has its own inlined arithmetic (not a call to a
// Transform member) the operations are written in the exact order of the machine code, evaluated in double and rounded to float only where the
// original stored a float (the same convention as src/shared/math).
#include "Object.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "AlterResult.h"
#include "ConfigSharedObject.h"
#include "Controller.h"
#include "Dynamics.h"
#include "FastAlters.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "ObjectTemplate.h"
#include "Property.h"
#include "ScheduleData.h"
#include "Sphere.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <map>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    // ---- file statics (the original's globals) ----
    Object::InWorldAddDpvsObjectHookFunction s_inWorldAddDpvsObjectHook;
    Object::InWorldRemoveDpvsObjectHookFunction s_inWorldRemoveDpvsObjectHook;
    Object::LeakedDpvsObjectHookFunction s_leakedDpvsObjectHook;
    bool s_reportPropertySearchStatistics;
    bool s_objectsAlterChildrenAndContents;
    bool s_validateObjectPosition;
    bool s_logObjectDelete;
    bool s_disallowObjectDelete;
    MemoryBlockManager *s_transformMemoryBlockManager;
    std::map<PropertyId, unsigned> s_propertySearchCounts;                       // std::map<PropertyId, int>
    unsigned s_totalPropertySearches;

    // [ClientImprovements] fastAlters (new code): the counters of the last property ids searched (std::map nodes stay where they are until
    // clearPropertySearchStatistics, which forgets them); main thread only
    struct SearchCounterCacheEntry
    {
        PropertyId id = 0;
        unsigned *count = nullptr;
    };
    const unsigned kSearchCounterCacheSize = 8;
    SearchCounterCacheEntry s_searchCounterCache[kSearchCounterCacheSize];
    unsigned s_searchCounterCacheNext = 0;

    void forgetSearchCounterCache()
    {
        for (unsigned i = 0; i < kSearchCounterCacheSize; ++i)
            s_searchCounterCache[i] = SearchCounterCacheEntry();
        s_searchCounterCacheNext = 0;
    }


    // the pool of property lists (a vector of PropertyList *; static init)
    // Every Object takes its property list from the pool and gives it back: a list given back is CLEARED and kept (the storage stays allocated)
    // while the pool holds at most 256 lists; beyond that it is destroyed.  Keeping the list alive matters for a reader that
    // comes late: the terrain's chunk worker thread builds a chunk while the TerrainObject is destroyed and gives it its owner (via
    // Appearance::setOwner -> Object::getProperty); ~Object gives the property list back BEFORE it deletes the appearance (whose
    // destructor stops the worker).  The late reader then finds a valid, empty list instead of freed memory.  Main thread only, no lock (as the
    // original).
    // The vector is never destroyed (an Object that a static destructor deletes at exit still finds it; the original's atexit entry frees the pool's vector)
    std::vector<Object::PropertyList *> &propertyListPool()
    {
        static std::vector<Object::PropertyList *> *const pool = new std::vector<Object::PropertyList *>;
        return *pool;
    }

    // an empty pool is filled with 256 new (empty) lists first; the last list of the pool is taken
    Object::PropertyList *acquirePropertyList()
    {
        std::vector<Object::PropertyList *> &pool = propertyListPool();
        if (pool.empty())
            for (int i = 0; i < 256; ++i)
                pool.push_back(new Object::PropertyList);
        Object::PropertyList *const list = pool.back();
        pool.pop_back();
        return list;
    }

    // With more than 255 lists in the pool the list is destroyed and freed; otherwise it is cleared (end := begin, the storage kept) and pushed
    void releasePropertyList(Object::PropertyList *list)
    {
        std::vector<Object::PropertyList *> &pool = propertyListPool();
        if (pool.size() > 255)
        {
            delete list;
            return;
        }
        list->clear();
        pool.push_back(list);
    }

    // allocate a world transform (identity) from the block manager
    Transform *allocateWorldTransform()
    {
        if (!s_transformMemoryBlockManager)
            Fatal("Object::install has not been called");
        void *const memory = s_transformMemoryBlockManager->allocate(false);
        if (!memory)
            return nullptr;
        return new (memory) Transform;   // 1,0,0,0 / 0,1,0,0 / 0,0,1,0
    }

    void freeWorldTransform(Transform *transform)
    {
        s_transformMemoryBlockManager->free(transform);
    }

    // the compiler emitted copy of Transform::rotate_p2l(Vector) that Object::attachToObject_w / addChildObject_p call
    // (z row is summed (m22*z + m02*x) + m12*y, y row (m21*z + m01*x) + m11*y, x row (m20*z + m10*y) + m00*x)
    Vector rotate_p2l_571cb0(const Transform &t, const Vector &v)
    {
        const float (*m)[4] = t.matrix;
        const X87::Rounder r;   // every x87 operation rounds to the precision control of the process (24 bit in the retail client, identity at 53 bit)
        const float z = F(r(r(r(D(m[2][2]) * v.z) + r(D(m[0][2]) * v.x)) + r(D(m[1][2]) * v.y)));
        const float y = F(r(r(r(D(m[2][1]) * v.z) + r(D(m[0][1]) * v.x)) + r(D(m[1][1]) * v.y)));
        const float x = F(r(r(r(D(m[2][0]) * v.z) + r(D(m[1][0]) * v.y)) + r(D(v.x) * m[0][0])));
        return Vector(x, y, z);
    }

    // style helper used by Object::alter
    using AlterResult_incorporate = void (*)(float &, float);
}

// ======================================================================================================================================
// Object::NotificationList / NotificationListManager

class Object::NotificationList
{
public:
    typedef std::vector<const ObjectNotification *> List;

    NotificationList() {}

    // the list `base` with `notification` added (sorted by (priority, address)) or removed
    NotificationList(const NotificationList &base, const ObjectNotification *notification, bool add)
    {
        if (!add)
        {
            m_list.reserve(base.m_list.size() - 1);
            for (List::const_iterator i = base.m_list.begin(); i != base.m_list.end(); ++i)
                if (*i != notification)
                    m_list.push_back(*i);
        }
        else
        {
            m_list.reserve(base.m_list.size() + 1);
            const int priority = notification->getPriority();
            bool inserted = false;
            for (List::const_iterator i = base.m_list.begin(); i != base.m_list.end(); ++i)
            {
                const ObjectNotification *const existing = *i;
                if (!inserted)
                {
                    const int existingPriority = existing->getPriority();
                    if (priority < existingPriority || (priority == existingPriority && notification < existing))
                    {
                        m_list.push_back(notification);
                        inserted = true;
                    }
                }
                m_list.push_back(existing);
            }
            if (!inserted)
                m_list.push_back(notification);
        }
    }

    // does `bigger` equal `smaller` with `notification` added somewhere (same relative order)?
    static bool equalsWithNotification(const List &smaller, const List &bigger, const ObjectNotification *notification)
    {
        if (smaller.size() + 1 != bigger.size())
            return false;
        bool found = false;
        size_t local = 0;
        for (size_t k = 0; k < bigger.size(); ++k)
        {
            if (bigger[k] == notification)
                found = true;
            else
            {
                if (bigger.size() - 1 <= local || bigger[k] != smaller[local])
                    return false;
                ++local;
            }
        }
        return found;
    }

    // this == base + notification ?
    bool isBasePlus(const NotificationList &base, const ObjectNotification *notification) const
    {
        return equalsWithNotification(base.m_list, m_list, notification);
    }

    bool contains(const ObjectNotification *notification) const
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            if (*i == notification)
                return true;
        return false;
    }

    void addToWorld(Object &object) const   // in order
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            (*i)->addToWorld(object);
    }
    void removeFromWorld(Object &object) const   // in reverse order
    {
        for (List::const_reverse_iterator i = m_list.rbegin(); i != m_list.rend(); ++i)
            (*i)->removeFromWorld(object);
    }
    void positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const   // stops at the first false
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            if (!(*i)->positionChanged(object, dueToParentChange, oldPosition))
                break;
    }
    void rotationChanged(Object &object, bool dueToParentChange) const
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            (*i)->rotationChanged(object, dueToParentChange);
    }
    void positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            if (!(*i)->positionAndRotationChanged(object, dueToParentChange, oldPosition))
                break;
    }
    void cellChanged(Object &object, bool dueToParentChange) const
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            (*i)->cellChanged(object, dueToParentChange);
    }
    void extentChanged(Object &object) const
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            (*i)->extentChanged(object);
    }
    void pobFixupComplete(Object &object) const
    {
        for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
            (*i)->pobFixupComplete(object);
    }

    List m_list;
};

class Object::NotificationListManager
{
public:
    // ms_notificationLists = { &ms_emptyList }; ExitChain "Object::NotificationListManager::remove"
    static void install()
    {
        ms_notificationLists.push_back(&ms_emptyList);
        ExitChain::add(&NotificationListManager::remove, "Object::NotificationListManager::remove", 0, false);
    }
    // delete every list except the first (the static empty list)
    static void remove()
    {
        while (ms_notificationLists.size() > 1)
        {
            delete ms_notificationLists.back();
            ms_notificationLists.pop_back();
        }
        if (!ms_notificationLists.empty())
            ms_notificationLists.pop_back();
    }
    static const NotificationList *getEmptyList() { return &ms_emptyList; }

    // the interned list `list + notification`
    static const NotificationList *addNotification(const NotificationList *list, const ObjectNotification *notification)
    {
        for (std::vector<NotificationList *>::const_iterator i = ms_notificationLists.begin(); i != ms_notificationLists.end(); ++i)
            if ((*i)->isBasePlus(*list, notification))
                return *i;
        NotificationList *const created = new NotificationList(*list, notification, true);
        ms_notificationLists.push_back(created);
        return created;
    }
    // the interned list `list - notification`
    static const NotificationList *removeNotification(const NotificationList *list, const ObjectNotification *notification)
    {
        for (std::vector<NotificationList *>::const_iterator i = ms_notificationLists.begin(); i != ms_notificationLists.end(); ++i)
            if (NotificationList::equalsWithNotification((*i)->m_list, list->m_list, notification))
                return *i;
        NotificationList *const created = new NotificationList(*list, notification, false);
        ms_notificationLists.push_back(created);
        return created;
    }

    static size_t getListCount() { return ms_notificationLists.size(); }

private:
    static std::vector<NotificationList *> ms_notificationLists;
    static NotificationList ms_emptyList;
};

std::vector<Object::NotificationList *> Object::NotificationListManager::ms_notificationLists;
Object::NotificationList Object::NotificationListManager::ms_emptyList;

// ======================================================================================================================================
// statics

void Object::install(bool objectsAlterChildrenAndContents)
{
    NotificationListManager::install();
    s_transformMemoryBlockManager = new MemoryBlockManager("Object::ms_transformMemoryBlockManager", true, memoryBlockElementSize<Transform>(0x30), 0, 0, 0);
    s_objectsAlterChildrenAndContents = objectsAlterChildrenAndContents;
    ExitChain::add(&Object::remove, "Object::remove", 0, false);
    // DebugFlags::registerFlag(...) x4 (objectsAlterChildrenAndContents, reportPropertySearchStatistics, logObjectDelete, validateObjectPosition):
    // the flags are not registered with DebugFlags here; they are the plain variables above (setXxx / shouldXxx).
}

void Object::remove()
{
    delete s_transformMemoryBlockManager;
    s_transformMemoryBlockManager = nullptr;
    // the original also drains its vector pools here; the pools are not reconstructed (plain std::vector allocation)
}

bool Object::isInstalled()
{
    return s_transformMemoryBlockManager != nullptr;
}

void Object::setDpvsObjectHookFunctions(InWorldAddDpvsObjectHookFunction inWorldAdd, InWorldRemoveDpvsObjectHookFunction inWorldRemove,
                                        LeakedDpvsObjectHookFunction leaked)
{
    s_inWorldAddDpvsObjectHook = inWorldAdd;
    s_inWorldRemoveDpvsObjectHook = inWorldRemove;
    s_leakedDpvsObjectHook = leaked;
}

void Object::setDisallowObjectDelete(bool disallowObjectDelete)
{
    s_disallowObjectDelete = disallowObjectDelete;
}

bool Object::shouldObjectsAlterChildrenAndContents()
{
    return s_objectsAlterChildrenAndContents;
}

void Object::setValidateObjectPosition(bool enable) { s_validateObjectPosition = enable; }
void Object::setLogObjectDelete(bool enable) { s_logObjectDelete = enable; }
void Object::setReportPropertySearchStatistics(bool enable) { s_reportPropertySearchStatistics = enable; }

unsigned Object::getPropertySearchCount(PropertyId id)
{
    std::map<PropertyId, unsigned>::const_iterator i = s_propertySearchCounts.find(id);
    return i == s_propertySearchCounts.end() ? 0u : i->second;
}

unsigned Object::getTotalPropertySearches() { return s_totalPropertySearches; }

size_t Object::getNotificationListCount() { return NotificationListManager::getListCount(); }

// the callback of the reportPropertySearchStatistics flag: forget the statistics
void Object::clearPropertySearchStatistics()
{
    s_totalPropertySearches = 0;
    s_propertySearchCounts.clear();
    forgetSearchCounterCache();   // the cached counters were the map's
}

// ======================================================================================================================================
// construction / destruction

// the member initialisation shared by the three constructors (write the same fields in the same order)
Object::Object()
: m_reserved4(0),
  m_propertyList(acquirePropertyList()),
  m_inWorld(false),
  m_active(true),
  m_kill(false),
  m_authoritative(false),
  m_childObject(false),
  m_objectToWorldDirty(true),
  m_isDestroyed(false),
  m_isAltering(false),
  m_objectTemplate(nullptr),
  m_notificationList(NotificationListManager::getEmptyList()),
  m_debugName(nullptr),
  m_reserved1c(0),
  m_networkId(NetworkId::cms_invalid),
  m_appearance(nullptr),
  m_controller(nullptr),
  m_dynamics(nullptr),
  m_attachedToObject(nullptr),
  m_attachedObjects(nullptr),
  m_dpvsObjects(nullptr),
  m_rotations(0),
  m_scale(Vector::xyz111),
  m_objectToParent(),
  m_objectToWorld(nullptr),
  m_watchedByList(),
  m_containerProperty(nullptr),
  m_collisionProperty(nullptr),
  m_spatialSubdivisionHandle(nullptr),
  m_useAlterScheduler(true),
  m_scheduleData(nullptr),
  m_containedBy(nullptr)
{
    // the layout recovered from the constructors / destructor
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_reserved4) == 0x04, "m_reserved4 is at +0x04");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_propertyList) == 0x08, "m_propertyList is at +0x08");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_objectTemplate) == 0x10, "m_objectTemplate is at +0x10");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_notificationList) == 0x14, "m_notificationList is at +0x14");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_debugName) == 0x18, "m_debugName is at +0x18");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_networkId) == 0x20, "m_networkId is at +0x20");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_appearance) == 0x28, "m_appearance is at +0x28");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_controller) == 0x2c, "m_controller is at +0x2c");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_dynamics) == 0x30, "m_dynamics is at +0x30");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_attachedToObject) == 0x34, "m_attachedToObject is at +0x34");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_attachedObjects) == 0x38, "m_attachedObjects is at +0x38");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_dpvsObjects) == 0x3c, "m_dpvsObjects is at +0x3c");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_rotations) == 0x40, "m_rotations is at +0x40");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_scale) == 0x44, "m_scale is at +0x44");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_objectToParent) == 0x50, "m_objectToParent is at +0x50");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_objectToWorld) == 0x80, "m_objectToWorld is at +0x80");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_watchedByList) == 0x84, "m_watchedByList is at +0x84");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_containerProperty) == 0x88, "m_containerProperty is at +0x88");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_collisionProperty) == 0x8c, "m_collisionProperty is at +0x8c");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_spatialSubdivisionHandle) == 0x90, "m_spatialSubdivisionHandle is at +0x90");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_useAlterScheduler) == 0x94, "m_useAlterScheduler is at +0x94");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_scheduleData) == 0x98, "m_scheduleData is at +0x98");
    SWG_ORIGINAL_LAYOUT(offsetof(Object, m_containedBy) == 0x9c, "m_containedBy is at +0x9c");
}

Object::Object(const ObjectTemplate *objectTemplate, const NetworkId &networkId)
: m_reserved4(0),
  m_propertyList(acquirePropertyList()),
  m_inWorld(false),
  m_active(true),
  m_kill(false),
  m_authoritative(false),
  m_childObject(false),
  m_objectToWorldDirty(true),
  m_isDestroyed(false),
  m_isAltering(false),
  m_objectTemplate(objectTemplate),
  m_notificationList(NotificationListManager::getEmptyList()),
  m_debugName(nullptr),
  m_reserved1c(0),
  m_networkId(networkId),
  m_appearance(nullptr),
  m_controller(nullptr),
  m_dynamics(nullptr),
  m_attachedToObject(nullptr),
  m_attachedObjects(nullptr),
  m_dpvsObjects(nullptr),
  m_rotations(0),
  m_scale(Vector::xyz111),
  m_objectToParent(),
  m_objectToWorld(nullptr),
  m_watchedByList(),
  m_containerProperty(nullptr),
  m_collisionProperty(nullptr),
  m_spatialSubdivisionHandle(nullptr),
  m_useAlterScheduler(true),
  m_scheduleData(nullptr),
  m_containedBy(nullptr)
{
    m_objectTemplate->addReference();                            // template vtable +4
    ObjectExternals::hooks().networkIdManagerAddObject(this);
}

Object::Object(const ObjectTemplate *objectTemplate)
: m_reserved4(0),
  m_propertyList(acquirePropertyList()),
  m_inWorld(false),
  m_active(true),
  m_kill(false),
  m_authoritative(false),
  m_childObject(false),
  m_objectToWorldDirty(true),
  m_isDestroyed(false),
  m_isAltering(false),
  m_objectTemplate(objectTemplate),
  m_notificationList(NotificationListManager::getEmptyList()),
  m_debugName(nullptr),
  m_reserved1c(0),
  m_networkId(NetworkId::cms_invalid),
  m_appearance(nullptr),
  m_controller(nullptr),
  m_dynamics(nullptr),
  m_attachedToObject(nullptr),
  m_attachedObjects(nullptr),
  m_dpvsObjects(nullptr),
  m_rotations(0),
  m_scale(Vector::xyz111),
  m_objectToParent(),
  m_objectToWorld(nullptr),
  m_watchedByList(),
  m_containerProperty(nullptr),
  m_collisionProperty(nullptr),
  m_spatialSubdivisionHandle(nullptr),
  m_useAlterScheduler(true),
  m_scheduleData(nullptr),
  m_containedBy(nullptr)
{
    m_objectTemplate->addReference();
    ObjectExternals::hooks().networkIdManagerAddObject(this);
}

Object::~Object()
{
    if (ConfigSharedObject::getAllowDisallowObjectDelete() && s_disallowObjectDelete)
        Fatal("Object id=[%s], template=[%s], pointer=[%p] is deleting itself when delete is not allowed",
              m_networkId.getValueString().c_str(), getObjectTemplateName(), static_cast<void *>(this));

    if (m_isAltering)
        Fatal("Object id=[%s], template=[%s], pointer=[%p] is deleting itself while it is getting altered. Unsupported, fix object.",
              m_networkId.getValueString().c_str(), getObjectTemplateName(), static_cast<void *>(this));

    if (m_inWorld)
        removeFromWorld();   // called directly, not through the vtable

    if (m_scheduleData)
    {
        ObjectExternals::hooks().alterSchedulerRemoveObject(this);
        delete m_scheduleData;
        m_scheduleData = nullptr;
    }

    m_isDestroyed = true;

    if (m_attachedToObject)
    {
        detachFromObject(DF_none);
        setParentCell(ObjectExternals::hooks().getWorldCellProperty());
        m_attachedToObject = nullptr;
    }

    // properties: deleted from the back
    while (!m_propertyList->empty())
    {
        Property *const property = m_propertyList->back();
        m_propertyList->pop_back();
        delete property;
    }
    releasePropertyList(m_propertyList);   // back to the pool (cleared, kept alive), see acquirePropertyList

    delete m_appearance;
    m_appearance = nullptr;

    if (m_attachedObjects)
    {
        while (!m_attachedObjects->empty())
        {
            Object *const attached = m_attachedObjects->back();
            if (!attached->isChildObject())
            {
                const Appearance *const attachedAppearance = attached->m_appearance;
                const AppearanceTemplate *const attachedTemplate = attachedAppearance ? attachedAppearance->getAppearanceTemplate() : nullptr;
                const std::string attachedId = attached->m_networkId.getValueString();
                const std::string thisId = m_networkId.getValueString();
                WarningStrictFatal("deleting object with non-child attached objects, parent id=[%s], objectTemplate=[%s], appearanceTemplate=[%s], "
                                   "child id=[%s], objectTemplate=[%s], appearanceTemplate=[%s])",
                                   thisId.c_str(), getObjectTemplateName(), static_cast<const char *>(nullptr), attachedId.c_str(),
                                   attached->getObjectTemplateName(), attachedTemplate ? attachedTemplate->getName() : static_cast<const char *>(nullptr));
                attached->detachFromObjectKeepCell();
            }
            else
                delete attached;
        }
        delete m_attachedObjects;
        m_attachedObjects = nullptr;
    }

    if (m_objectToWorld)
    {
        freeWorldTransform(m_objectToWorld);
        m_objectToWorld = nullptr;
    }

    if (m_objectTemplate)
        m_objectTemplate->releaseReference();   // template vtable +8
    m_objectTemplate = nullptr;
    m_notificationList = nullptr;

    if (m_dpvsObjects)
    {
        if (!m_dpvsObjects->empty())
        {
            if (s_leakedDpvsObjectHook)
                for (DpvsObjects::const_iterator i = m_dpvsObjects->begin(); i != m_dpvsObjects->end(); ++i)
                    s_leakedDpvsObjectHook(*i);
            Warning("Object still has %d DPVS objects attached", static_cast<int>(m_dpvsObjects->size()));
        }
        delete m_dpvsObjects;
        m_dpvsObjects = nullptr;
    }

    delete m_controller;
    m_controller = nullptr;
    delete m_dynamics;
    m_dynamics = nullptr;

    delete[] m_debugName;   // operator delete
    m_debugName = nullptr;

    ObjectExternals::hooks().networkIdManagerRemoveObject(this);

    m_spatialSubdivisionHandle = nullptr;
    m_containerProperty = nullptr;
    m_collisionProperty = nullptr;
    m_containedBy = nullptr;
    // m_watchedByList's destructor nulls every watcher
}

// ======================================================================================================================================
// small virtuals / accessors

bool Object::isInitialized() const { return true; }

void Object::kill() { m_kill = true; }
void Object::setRegionOfInfluenceEnabled(bool) const {}
ContainedByProperty *Object::getContainedByProperty() { return m_containedBy; }
const ContainedByProperty *Object::getContainedByProperty() const { return m_containedBy; }
void Object::containedByModified(const NetworkId &, const NetworkId &, bool) {}
void Object::arrangementModified(int, int, bool) {}
void Object::setActive(bool active) { m_active = active; }
void Object::setAuthoritative(bool authoritative) { m_authoritative = authoritative; }
ClientObject *Object::asClientObject() { return nullptr; }
const ClientObject *Object::asClientObject() const { return nullptr; }
ServerObject *Object::asServerObject() { return nullptr; }
const ServerObject *Object::asServerObject() const { return nullptr; }

const char *Object::getObjectTemplateName() const   // DataResource::getName
{
    return m_objectTemplate ? m_objectTemplate->getName() : nullptr;
}

Tag Object::getObjectType() const   // the template's getId
{
    return m_objectTemplate ? m_objectTemplate->getId() : 0;
}

void Object::setDebugName(const char *debugName)
{
    delete[] m_debugName;
    m_debugName = nullptr;
    if (debugName)
    {
        const size_t length = std::strlen(debugName) + 1;
        m_debugName = new char[length];
        std::memcpy(m_debugName, debugName, length);
    }
}

std::string Object::getDebugInformation(bool includeParent) const
{
    char buffer[512];
    const std::string id = m_networkId.getValueString();
    if (!includeParent || !m_attachedToObject)
    {
        _snprintf(buffer, 511, "[ptr=%p, id=%s, ot=%s, at=%s]", static_cast<const void *>(this), id.c_str(), getObjectTemplateName(),
                  getAppearanceTemplateName());   // string
    }
    else
    {
        const std::string parentId = m_attachedToObject->m_networkId.getValueString();
        _snprintf(buffer, 511, "[ptr=%p, id=%s, ot=%s, at=%s, child=%i, pptr=%p, pid=%s, pot=%s, pat=%s]", static_cast<const void *>(this),
                  id.c_str(), getObjectTemplateName(), getAppearanceTemplateName(), m_childObject ? 1 : 0,
                  static_cast<const void *>(m_attachedToObject), parentId.c_str(), m_attachedToObject->getObjectTemplateName(),
                  m_attachedToObject->getAppearanceTemplateName());   // string
    }
    buffer[511] = '\0';
    return std::string(buffer);
}

void Object::setNetworkId(const NetworkId &networkId)
{
    ObjectExternals::hooks().networkIdManagerRemoveObject(this);
    m_networkId = networkId;
    ObjectExternals::hooks().networkIdManagerAddObject(this);
}

const char *Object::getAppearanceTemplateName() const
{
    return m_appearance ? m_appearance->getAppearanceTemplateName() : nullptr;
}

// ======================================================================================================================================
// notifications

bool Object::hasNotification(const ObjectNotification &notification) const
{
    return m_notificationList->contains(&notification);
}

void Object::addNotification(const ObjectNotification &notification, bool)
{
    if (!m_notificationList->contains(&notification))
        m_notificationList = NotificationListManager::addNotification(m_notificationList, &notification);
}

void Object::removeNotification(const ObjectNotification &notification, bool)
{
    m_notificationList = NotificationListManager::removeNotification(m_notificationList, &notification);
}

// ======================================================================================================================================
// world membership

void Object::addToWorld()
{
    if (m_inWorld)
        return;

    setObjectToWorldDirty(true);
    m_inWorld = true;

    if (m_appearance)
        m_appearance->addToWorld();

    for (PropertyList::const_iterator i = m_propertyList->begin(); i != m_propertyList->end(); ++i)
        (*i)->addToWorld();           // vtable +8

    m_notificationList->addToWorld(*this);

    if (m_attachedObjects)
    {
        for (AttachedObjects::const_iterator i = m_attachedObjects->begin(); i != m_attachedObjects->end(); ++i)
        {
            Object *const attached = *i;
            if (attached->isChildObject() && !attached->isInWorld())
                attached->addToWorld();   // vtable +8
        }
    }
}

void Object::removeFromWorld()
{
    if (!m_inWorld)
    {
        WarningStrictFatal("Object %s not in the world", m_networkId.getValueString().c_str());   // string
        return;
    }

    setObjectToWorldDirty(true);

    for (PropertyList::const_iterator i = m_propertyList->begin(); i != m_propertyList->end(); ++i)
        (*i)->removeFromWorld();

    m_notificationList->removeFromWorld(*this);

    if (m_appearance)
        m_appearance->removeFromWorld();

    if (m_attachedObjects && !m_attachedObjects->empty())
    {
        // The original captures the end pointer once and walks the raw storage; detaching a non-child attachment erases it from
        // this very list (swap with the last element, shrink), so the walk also visits the stale slots behind the new end.  Reproduced with raw pointers.
        Object *const *position = &(*m_attachedObjects)[0];
        Object *const *const end = position + m_attachedObjects->size();
        for (; position != end; ++position)
        {
            Object *const attached = *position;
            if (!attached->isChildObject())
            {
                if (attached->isInWorld())
                    attached->detachFromObjectKeepCell();
            }
            else
                attached->removeFromWorld();
        }
    }

    m_inWorld = false;
}

// ======================================================================================================================================
// dpvs objects

void Object::addDpvsObject(DPVS::Object *dpvsObject)
{
    if (!m_dpvsObjects)
        m_dpvsObjects = new DpvsObjects;
    m_dpvsObjects->push_back(dpvsObject);
    if (s_inWorldAddDpvsObjectHook && m_inWorld)
        s_inWorldAddDpvsObjectHook(this, dpvsObject);
}

// swap-with-last removal (STLport unrolled find + overwrite with the last element)
void Object::removeDpvsObject(DPVS::Object *dpvsObject)
{
    DpvsObjects &list = *m_dpvsObjects;
    DpvsObjects::iterator found = list.end();
    for (DpvsObjects::iterator i = list.begin(); i != list.end(); ++i)
        if (*i == dpvsObject)
        {
            found = i;
            break;
        }
    if (found != list.end())
        *found = list.back();
    else
        ;   // not found: the original assigns the last element to the end() slot (out of range) and still shrinks the list by one
    list.pop_back();
    if (s_inWorldRemoveDpvsObjectHook && m_inWorld)
        s_inWorldRemoveDpvsObjectHook(dpvsObject);
}

// ======================================================================================================================================
// controller / dynamics / appearance

void Object::setDynamics(Dynamics *dynamics)
{
    if (m_dynamics != dynamics)
    {
        delete m_dynamics;
        m_dynamics = dynamics;
    }
}

void Object::setController(Controller *controller)
{
    if (m_controller != controller)
    {
        delete m_controller;
        m_controller = controller;
    }
}

void Object::setAppearance(Appearance *appearance)
{
    Appearance *const old = m_appearance;
    if (old == appearance)
        return;

    if (!old)
    {
        appearance->setTransform_w(getTransform_o2w());
    }
    else
    {
        if (appearance)
            appearance->setTransform_w(old->getTransform_w());
        if (m_inWorld)
            old->removeFromWorld();
        delete m_appearance;                               // vtable +0
    }

    m_appearance = appearance;
    if (appearance)
    {
        appearance->setOwner(this);
        m_appearance->setScale(m_scale);
        if (m_inWorld)
            m_appearance->addToWorld();
    }
}

Appearance *Object::stealAppearance()
{
    Appearance *const appearance = m_appearance;
    m_appearance = nullptr;
    if (appearance)
    {
        if (m_inWorld)
            appearance->removeFromWorld();
        appearance->setOwner(nullptr);
    }
    return appearance;
}

void Object::setAppearanceByName(const char *path)
{
    if (path && AppearanceTemplateList::fileExists(path))   // TreeFile::exists
        setAppearance(AppearanceTemplateList::createAppearance(path));
}

// appearance->getSphere (the sphere's centre is its first member) or Vector::zero
const Vector &Object::getAppearanceSphereCenter() const
{
    if (m_appearance)
    {
        const Sphere *const sphere = m_appearance->getSphere();
        if (sphere)
            return sphere->getCenter();
    }
    return Vector::zero;
}

float Object::getAppearanceSphereRadius() const
{
    if (!m_appearance)
        return 0.0f;
    const Sphere *const sphere = m_appearance->getSphere();
    return sphere ? sphere->getRadius() : 0.0f;
}

Vector Object::getAppearanceSphereCenter_w() const
{
    if (m_appearance)
    {
        const Vector &c = getAppearanceSphereCenter();
        const Transform &t = getTransform_o2w();
        const float(*m)[4] = t.matrix;
        // z row is evaluated first: ((m22*cz + m21*cy) + m20*cx) + m23 (the same shape for y and x)
        const float z = F(((D(m[2][2]) * c.z + D(m[2][1]) * c.y) + D(m[2][0]) * c.x) + m[2][3]);
        const float y = F(((D(m[1][2]) * c.z + D(m[1][1]) * c.y) + D(m[1][0]) * c.x) + m[1][3]);
        const float x = F(((D(m[0][2]) * c.z + D(m[0][1]) * c.y) + D(m[0][0]) * c.x) + m[0][3]);
        return Vector(x, y, z);
    }
    const Transform &t = getTransform_o2w();
    return Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]);
}

Sphere Object::rotateTranslate_o2w(const Sphere &sphere) const
{
    const float radius = sphere.getRadius();
    const Transform &t = getTransform_o2w();
    const float(*m)[4] = t.matrix;
    const Vector &s = sphere.getCenter();
    const float x = F(((D(m[0][1]) * s.y + D(m[0][2]) * s.z) + D(m[0][0]) * s.x) + m[0][3]);
    const float y = F(((D(m[1][1]) * s.y + D(m[1][0]) * s.x) + D(m[1][2]) * s.z) + m[1][3]);
    const float z = F(((D(m[2][1]) * s.y + D(m[2][0]) * s.x) + D(m[2][2]) * s.z) + m[2][3]);
    if (!(radius >= 0.0f))
        WarningStrictFatal("Sphere has negative radius");   // string
    return Sphere(Vector(x, y, z), radius);
}

Sphere Object::rotateTranslate_w2o(const Sphere &sphere) const
{
    const float radius = sphere.getRadius();
    const Transform &t = getTransform_o2w();
    const float(*m)[4] = t.matrix;
    const Vector &s = sphere.getCenter();
    const double dx = D(s.x) - m[0][3];
    const double dy = D(s.y) - m[1][3];
    const double dz = D(s.z) - m[2][3];
    const float x = F((dz * m[2][0] + dy * m[1][0]) + dx * m[0][0]);
    const float y = F((dz * m[2][1] + dy * m[1][1]) + dx * m[0][1]);
    const float z = F((dz * m[2][2] + dy * m[1][2]) + dx * m[0][2]);
    if (!(radius >= 0.0f))
        WarningStrictFatal("Sphere has negative radius");
    return Sphere(Vector(x, y, z), radius);
}

// ======================================================================================================================================
// parent / child / cell

// the first cell property found walking up the attached-to chain, otherwise the world cell
CellProperty *Object::getParentCell() const
{
    const Object *ancestor = m_attachedToObject;
    const CellProperty *cell = nullptr;
    if (ancestor)
    {
        do
        {
            if (cell)
                break;
            cell = ancestor->getCellProperty();
            ancestor = ancestor->m_attachedToObject;
        } while (ancestor);
        if (cell)
            return const_cast<CellProperty *>(cell);
    }
    return ObjectExternals::hooks().getWorldCellProperty();
}

bool Object::isInWorldCell() const
{
    return getParentCell() == ObjectExternals::hooks().getWorldCellProperty();
}

void Object::setParentCell(CellProperty *cellProperty)
{
    if (getParentCell() != cellProperty)
    {
        if (!isInWorldCell())
            detachFromObjectKeepCell();
        if (cellProperty != ObjectExternals::hooks().getWorldCellProperty())
            attachToObject_w(ObjectExternals::hooks().cellPropertyGetOwner(cellProperty), false);
        cellChanged(false);
    }
}

// follow the child chain up to the first object that is not a child
Object *Object::getRootParent()
{
    Object *object = this;
    while (object->m_childObject)
        object = object->m_attachedToObject;
    return object;
}

const Object *Object::getRootParent() const
{
    const Object *object = this;
    while (object->m_childObject)
        object = object->m_attachedToObject;
    return object;
}

int Object::getNumberOfAttachedObjects() const
{
    return m_attachedObjects ? static_cast<int>(m_attachedObjects->size()) : 0;
}

int Object::getNumberOfChildObjects() const
{
    return m_attachedObjects ? static_cast<int>(m_attachedObjects->size()) : 0;
}

Object *Object::getAttachedObject(int index) { return (*m_attachedObjects)[static_cast<size_t>(index)]; }
const Object *Object::getAttachedObject(int index) const { return (*m_attachedObjects)[static_cast<size_t>(index)]; }
Object *Object::getChildObject(int index) { return (*m_attachedObjects)[static_cast<size_t>(index)]; }
const Object *Object::getChildObject(int index) const { return (*m_attachedObjects)[static_cast<size_t>(index)]; }

void Object::attachToObject_p(Object *object, bool asChildObject)
{
    if (!object->m_attachedObjects)
        object->m_attachedObjects = new AttachedObjects;
    object->m_attachedObjects->push_back(this);

    if (asChildObject && m_inWorld)
        removeFromWorld();

    m_attachedToObject = object;
    m_childObject = asChildObject;
    m_objectToWorld = allocateWorldTransform();
    setObjectToWorldDirty(true);

    if (asChildObject)
    {
        if (object->isInWorld())
            addToWorld();   // vtable +8
        if (s_objectsAlterChildrenAndContents)
            ObjectExternals::hooks().alterSchedulerRemoveObject(this);
    }

    // when the World is installed and the root parent exists in it, this object has to be (re)scheduled for alter
    if (ObjectExternals::hooks().worldIsInstalled())
    {
        if (ObjectExternals::hooks().worldExistsInWorld(getRootParent()))
            scheduleForAlter();
    }
}

void Object::attachToObject_w(Object *object, bool asChildObject)
{
    // each basis vector / the position of this object in world space is expressed in the new parent's space
    const Transform &thisWorld0 = getTransform_o2w();
    const Vector col0 = rotate_p2l_571cb0(object->getTransform_o2w(), Vector(thisWorld0.matrix[0][0], thisWorld0.matrix[1][0], thisWorld0.matrix[2][0]));
    const Transform &thisWorld1 = getTransform_o2w();
    const Vector col1 = rotate_p2l_571cb0(object->getTransform_o2w(), Vector(thisWorld1.matrix[0][1], thisWorld1.matrix[1][1], thisWorld1.matrix[2][1]));
    const Transform &thisWorld2 = getTransform_o2w();
    const Vector col2 = rotate_p2l_571cb0(object->getTransform_o2w(), Vector(thisWorld2.matrix[0][2], thisWorld2.matrix[1][2], thisWorld2.matrix[2][2]));
    const Transform &thisWorld3 = getTransform_o2w();
    const Vector position = object->getTransform_o2w().rotateTranslate_p2l(Vector(thisWorld3.matrix[0][3], thisWorld3.matrix[1][3], thisWorld3.matrix[2][3]));

    m_objectToParent.matrix[0][0] = col0.x;
    m_objectToParent.matrix[1][0] = col0.y;
    m_objectToParent.matrix[2][0] = col0.z;
    m_objectToParent.matrix[0][1] = col1.x;
    m_objectToParent.matrix[1][1] = col1.y;
    m_objectToParent.matrix[2][1] = col1.z;
    m_objectToParent.matrix[0][2] = col2.x;
    m_objectToParent.matrix[1][2] = col2.y;
    m_objectToParent.matrix[2][2] = col2.z;
    m_objectToParent.matrix[0][3] = position.x;
    m_objectToParent.matrix[1][3] = position.y;
    m_objectToParent.matrix[2][3] = position.z;

    reorthonormalize();   // m_rotations = 0
    attachToObject_p(object, asChildObject);
}

void Object::detachFromObject(DetachFlags detachFlags)
{
    CellProperty *cell = nullptr;
    bool cellRelative = false;
    Transform o2c;
    const Transform *source;

    if (detachFlags == DF_parent)
    {
        cell = getParentCell();
        cellRelative = (m_attachedToObject != ObjectExternals::hooks().cellPropertyGetOwner(cell));
        if (cellRelative)
        {
            o2c = getTransform_o2c();
            source = &o2c;
        }
        else
            source = &getTransform_o2w();
    }
    else
        source = &getTransform_o2w();

    m_objectToParent = *source;
    freeWorldTransform(m_objectToWorld);
    m_objectToWorld = nullptr;
    setObjectToWorldDirty(true);

    // remove this from the attached-to object's list (find, overwrite with the last element, shrink)
    AttachedObjects &siblings = *m_attachedToObject->m_attachedObjects;
    for (AttachedObjects::iterator i = siblings.begin(); i != siblings.end(); ++i)
        if (*i == this)
        {
            *i = siblings.back();
            siblings.pop_back();
            break;
        }
    m_attachedToObject = nullptr;

    const bool wasChild = m_childObject;
    const bool inWorld = m_inWorld;
    if (wasChild && inWorld)
        removeFromWorld();
    m_childObject = false;
    if (wasChild && inWorld)
        addToWorld();        // vtable +8
    if (cellRelative)
        setParentCell(cell);
}

void Object::detachFromObjectKeepCell()
{
    detachFromObject(DF_parent);
}

void Object::addChildObject_o(Object *childObject)
{
    childObject->attachToObject_p(this, true);   // child, this, true
}

// the child's transform is given in this object's parent space
void Object::addChildObject_p(Object *childObject)
{
    Transform &child = childObject->m_objectToParent;
    const Transform &me = m_objectToParent;
    const Vector newPosition = me.rotateTranslate_p2l(Vector(child.matrix[0][3], child.matrix[1][3], child.matrix[2][3]));
    const Vector col0 = rotate_p2l_571cb0(me, Vector(child.matrix[0][0], child.matrix[1][0], child.matrix[2][0]));
    const Vector col1 = rotate_p2l_571cb0(me, Vector(child.matrix[0][1], child.matrix[1][1], child.matrix[2][1]));
    const Vector col2 = rotate_p2l_571cb0(me, Vector(child.matrix[0][2], child.matrix[1][2], child.matrix[2][2]));
    child.matrix[0][0] = col0.x; child.matrix[1][0] = col0.y; child.matrix[2][0] = col0.z;
    child.matrix[0][1] = col1.x; child.matrix[1][1] = col1.y; child.matrix[2][1] = col1.z;
    child.matrix[0][2] = col2.x; child.matrix[1][2] = col2.y; child.matrix[2][2] = col2.z;
    childObject->rotationChanged(false);

    const Vector oldPosition(child.matrix[0][3], child.matrix[1][3], child.matrix[2][3]);
    child.matrix[0][3] = newPosition.x;
    child.matrix[1][3] = newPosition.y;
    child.matrix[2][3] = newPosition.z;
    childObject->positionChanged(false, oldPosition);

    childObject->reorthonormalize();   // m_rotations = 0
    addChildObject_o(childObject);
}

// ======================================================================================================================================
// properties

void Object::addProperty(Property &property)
{
    const PropertyId id = property.getPropertyId();
    const bool inWorld = m_inWorld;
    m_propertyList->push_back(&property);

    if (id == PropertyIds::cellProperty || id == PropertyIds::portalProperty || id == PropertyIds::slottedContainer ||
        id == PropertyIds::volumeContainer)
        m_containerProperty = &property;
    else if (id == PropertyIds::containedByProperty)
        m_containedBy = reinterpret_cast<ContainedByProperty *>(&property);
    else if (id == PropertyIds::collisionProperty)
        m_collisionProperty = reinterpret_cast<CollisionProperty *>(&property);

    if (inWorld)
        property.addToWorld();   // vtable +8
}

namespace
{
    // the bookkeeping at the top: per id counter (inserted at 0 on first use) + total
    void countPropertySearch(PropertyId id)
    {
        if (FastAlters::isOnHere())
        {
            // fastAlters: the same counts; the map is searched only for an id the cache does not hold (and then inserts it as the original code would)
            for (unsigned i = 0; i < kSearchCounterCacheSize; ++i)
                if (s_searchCounterCache[i].count && s_searchCounterCache[i].id == id)
                {
                    ++*s_searchCounterCache[i].count;
                    ++s_totalPropertySearches;
                    return;
                }
            unsigned &count = s_propertySearchCounts[id];
            ++count;
            ++s_totalPropertySearches;
            SearchCounterCacheEntry &entry = s_searchCounterCache[s_searchCounterCacheNext];
            s_searchCounterCacheNext = (s_searchCounterCacheNext + 1) % kSearchCounterCacheSize;
            entry.id = id;
            entry.count = &count;
            return;
        }
        ++s_propertySearchCounts[id];
        ++s_totalPropertySearches;
    }
}

const Property *Object::getProperty(const PropertyId &id) const
{
    countPropertySearch(id);
    for (PropertyList::const_iterator i = m_propertyList->begin(); i != m_propertyList->end(); ++i)
        if ((*i)->getPropertyId() == id)
            return *i;
    return nullptr;
}

Property *Object::getProperty(const PropertyId &id)
{
    countPropertySearch(id);
    for (PropertyList::const_iterator i = m_propertyList->begin(); i != m_propertyList->end(); ++i)
        if ((*i)->getPropertyId() == id)
            return *i;
    return nullptr;
}

void Object::removeProperty(const PropertyId &id)
{
    PropertyList &list = *m_propertyList;
    PropertyList::iterator found = list.end();
    for (PropertyList::iterator i = list.begin(); i != list.end(); ++i)
        if ((*i)->getPropertyId() == id)
        {
            found = i;
            break;
        }
    if (found == list.end())
        return;

    list.erase(found);

    if (id == PropertyIds::cellProperty || id == PropertyIds::portalProperty || id == PropertyIds::slottedContainer ||
        id == PropertyIds::volumeContainer)
        m_containerProperty = nullptr;
    else if (id == PropertyIds::containedByProperty)
        m_containedBy = nullptr;
    else if (id == PropertyIds::collisionProperty)
        m_collisionProperty = nullptr;
}

Property *Object::getSlottedContainerProperty()
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::slottedContainer) ? m_containerProperty : nullptr;
}
const Property *Object::getSlottedContainerProperty() const
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::slottedContainer) ? m_containerProperty : nullptr;
}
Property *Object::getVolumeContainerProperty()
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::volumeContainer) ? m_containerProperty : nullptr;
}
const Property *Object::getVolumeContainerProperty() const
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::volumeContainer) ? m_containerProperty : nullptr;
}
CellProperty *Object::getCellProperty()
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::cellProperty) ? reinterpret_cast<CellProperty *>(m_containerProperty) : nullptr;
}
const CellProperty *Object::getCellProperty() const
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::cellProperty) ? reinterpret_cast<const CellProperty *>(m_containerProperty) : nullptr;
}
Property *Object::getPortalProperty()
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::portalProperty) ? m_containerProperty : nullptr;
}
const Property *Object::getPortalProperty() const
{
    return (m_containerProperty && m_containerProperty->getPropertyId() == PropertyIds::portalProperty) ? m_containerProperty : nullptr;
}

void Object::setSpatialSubdivisionHandle(SpatialSubdivisionHandle *handle) { m_spatialSubdivisionHandle = handle; }

// ======================================================================================================================================
// transforms

// recursive: every attached object is marked dirty, this object gets `objectToWorldDirty`
void Object::setObjectToWorldDirty(bool objectToWorldDirty) const
{
    for (int i = 0; i < getNumberOfAttachedObjects(); ++i)
        (*m_attachedObjects)[static_cast<size_t>(i)]->setObjectToWorldDirty(true);
    m_objectToWorldDirty = objectToWorldDirty;
}

const Transform &Object::getTransform_o2w() const
{
    if (m_attachedToObject)
    {
        if (m_objectToWorldDirty)
        {
            const Transform &parent = m_attachedToObject->getTransform_o2w();
            m_objectToWorld->multiply(parent, m_objectToParent);
            setObjectToWorldDirty(false);
        }
        return *m_objectToWorld;
    }
    return m_objectToParent;
}

Transform Object::getTransform_o2c() const
{
    Transform result = m_objectToParent;
    const Object *ancestor = m_attachedToObject;
    while (ancestor && !ancestor->getCellProperty())
    {
        result.multiply(ancestor->m_objectToParent, result);   // &local, parent.o2p, &local
        ancestor = ancestor->m_attachedToObject;
    }
    return result;
}

void Object::setTransform_o2w(const Transform &objectToWorldTransform)
{
    CellProperty *const cell = getParentCell();
    if (cell == ObjectExternals::hooks().getWorldCellProperty())
    {
        const Vector oldPosition(m_objectToParent.matrix[0][3], m_objectToParent.matrix[1][3], m_objectToParent.matrix[2][3]);
        m_objectToParent = objectToWorldTransform;
        positionAndRotationChanged(false, oldPosition);
        return;
    }

    Transform inverseCell;
    inverseCell.invert(ObjectExternals::hooks().cellPropertyGetOwner(cell)->getTransform_o2w());
    Transform result;
    result.multiply(inverseCell, objectToWorldTransform);
    const Vector oldPosition(m_objectToParent.matrix[0][3], m_objectToParent.matrix[1][3], m_objectToParent.matrix[2][3]);
    m_objectToParent = result;
    positionAndRotationChanged(false, oldPosition);
}

void Object::setTransform_a2w(const Transform &appearanceToWorldTransform)
{
    if (!m_appearance)
        setAppearance(new Appearance(nullptr));
    m_appearance->setTransform_w(appearanceToWorldTransform);
}

Transform &Object::getTransform_a2w()
{
    if (!m_appearance)
        setAppearance(new Appearance(nullptr));
    return const_cast<Transform &>(m_appearance->getTransform_w());   // appearance + 0x24
}

// the world position, ignoring the cached transforms: the original asks every ancestor for its (virtual) alter-independent... (see below)
Vector Object::findPosition_w() const
{
    // calls the virtual getContainedByProperty on this and then walks the contained-by chain until an object is in the world
    // finally returning that object's world position.
    const Object *object = this;
    ContainedByProperty *container = const_cast<Object *>(object)->getContainedByProperty();
    while (!object->isInWorld() && container)
    {
        Object *const containedBy = ObjectExternals::hooks().containedByPropertyGetContainedBy(container);
        if (!containedBy)
            break;
        object = containedBy;
        container = const_cast<Object *>(object)->getContainedByProperty();
    }
    return object->getTransform_o2w().getPosition_p();
}

void Object::move_p(const Vector &vectorInParentSpace)
{
    if (vectorInParentSpace.x != Vector::zero.x || vectorInParentSpace.y != Vector::zero.y || vectorInParentSpace.z != Vector::zero.z)
    {
        const Vector oldPosition(m_objectToParent.matrix[0][3], m_objectToParent.matrix[1][3], m_objectToParent.matrix[2][3]);
        m_objectToParent.matrix[0][3] = F(D(m_objectToParent.matrix[0][3]) + vectorInParentSpace.x);
        m_objectToParent.matrix[1][3] = F(D(vectorInParentSpace.y) + m_objectToParent.matrix[1][3]);
        m_objectToParent.matrix[2][3] = F(D(vectorInParentSpace.z) + m_objectToParent.matrix[2][3]);
        positionChanged(false, oldPosition);
    }
}

void Object::setScale(const Vector &scale)
{
    m_scale = scale;
    if (m_appearance)
        m_appearance->setScale(scale);
    if (m_inWorld)
        extentChanged();
}

void Object::setRecursiveScale(const Vector &scale)
{
    setScale(scale);
    const int count = getNumberOfChildObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const child = getChildObject(i);
        if (child)
            child->setRecursiveScale(scale);
    }
}

Vector Object::rotate_p2w(const Vector &v) const
{
    if (m_attachedToObject)
        return m_attachedToObject->rotate_o2w(v);
    return v;
}

Vector Object::rotateTranslate_p2w(const Vector &v) const
{
    if (m_attachedToObject)
        return m_attachedToObject->rotateTranslate_o2w(v);
    return v;
}

Vector Object::rotate_w2p(const Vector &v) const
{
    if (m_attachedToObject)
        return m_attachedToObject->rotate_w2o(v);
    return v;
}

Vector Object::rotateTranslate_w2p(const Vector &v) const
{
    if (m_attachedToObject)
        return m_attachedToObject->rotateTranslate_w2o(v);
    return v;
}

// ======================================================================================================================================
// look at

void Object::lookAt_w(const Vector &position_w)
{
    const Transform &t = getTransform_o2w();
    const float(*m)[4] = t.matrix;
    const float dx = F(D(position_w.x) - m[0][3]);
    const float dy = F(D(position_w.y) - m[1][3]);
    const double dzFull = D(position_w.z) - m[2][3];
    const float dz = F(dzFull);
    // the z product keeps the unrounded difference on the FPU stack; every later use reloads the stored float
    const float z = F((dzFull * m[2][2] + D(dy) * m[1][2]) + D(dx) * m[0][2]);
    const float y = F((D(dz) * m[2][1] + D(dy) * m[1][1]) + D(dx) * m[0][1]);
    const float x = F((D(dz) * m[2][0] + D(dy) * m[1][0]) + D(dx) * m[0][0]);
    lookAt_o(Vector(x, y, z));
}

void Object::lookAt_o(const Vector &position_o)
{
    const double yaw = std::atan2(D(position_o.x), D(position_o.z));   // fpatan
    if (yaw != 0.0)
    {
        m_objectToParent.yaw_l(F(yaw));
        countLocalRotation();             // re-orthonormalise every 255 rotations, then rotationChanged
    }

    const double radius = std::sqrt(D(position_o.z) * position_o.z + D(position_o.x) * position_o.x);   // fsqrt
    const double pitch = std::atan2(-D(position_o.y), radius);
    if (pitch != 0.0)
    {
        m_objectToParent.pitch_l(F(pitch));
        countLocalRotation();
    }
}

void Object::lookAt_p(const Vector &position_p, const Vector &j_p)
{
    const X87::Rounder rd;     // x87 precision control model (identity at 53 bits, float rounding at 24 bits: see X87Precision.h)
    const float(*m)[4] = m_objectToParent.matrix;
    Vector k(F(rd(D(position_p.x) - m[0][3])), F(rd(D(position_p.y) - m[1][3])), F(rd(D(position_p.z) - m[2][3])));
    if (!k.normalize())
        return;

    Vector i(F(rd(rd(D(k.z) * j_p.y) - rd(D(k.y) * j_p.z))), F(rd(rd(D(k.x) * j_p.z) - rd(D(k.z) * j_p.x))), F(rd(rd(D(k.y) * j_p.x) - rd(D(k.x) * j_p.y))));
    if (!i.normalize())
        return;

    Vector u(F(rd(rd(D(i.y) * j_p.z) - rd(D(i.z) * j_p.y))), F(rd(rd(D(i.z) * j_p.x) - rd(D(i.x) * j_p.z))), F(rd(rd(D(i.x) * j_p.y) - rd(D(i.y) * j_p.x))));
    if (!u.normalize())
        return;

    m_objectToParent.matrix[0][0] = i.x;
    m_objectToParent.matrix[1][0] = i.y;
    m_objectToParent.matrix[2][0] = i.z;
    m_objectToParent.matrix[0][1] = j_p.x;
    m_objectToParent.matrix[1][1] = j_p.y;
    m_objectToParent.matrix[2][1] = j_p.z;
    m_objectToParent.matrix[0][2] = u.x;
    m_objectToParent.matrix[1][2] = u.y;
    m_objectToParent.matrix[2][2] = u.z;
    rotationChanged(false);
}

void Object::lookAt_o(const Vector &position_o, const Vector &j_o)
{
    const float(*m)[4] = m_objectToParent.matrix;
    const Vector j(F((D(m[0][1]) * j_o.y + D(m[0][2]) * j_o.z) + D(j_o.x) * m[0][0]),
                   F((D(m[1][1]) * j_o.y + D(m[1][0]) * j_o.x) + D(m[1][2]) * j_o.z),
                   F((D(m[2][1]) * j_o.y + D(m[2][0]) * j_o.x) + D(m[2][2]) * j_o.z));
    const Vector p(F(((D(m[0][1]) * position_o.y + D(m[0][2]) * position_o.z) + D(position_o.x) * m[0][0]) + m[0][3]),
                   F(((D(m[1][0]) * position_o.x + D(m[1][1]) * position_o.y) + D(m[1][2]) * position_o.z) + m[1][3]),
                   F(((D(m[2][0]) * position_o.x + D(m[2][1]) * position_o.y) + D(m[2][2]) * position_o.z) + m[2][3]));
    lookAt_p(p, j);
}

// ======================================================================================================================================
// change notifications

void Object::validateObjectPosition(const Vector &position) const
{
    if (std::fabs(position.x) > 16000.0f || std::fabs(position.y) > 16000.0f || std::fabs(position.z) > 16000.0f)
    {
        if (s_validateObjectPosition)
        {
            const Object *const parent = m_attachedToObject;
            const std::string thisId = m_networkId.getValueString();
            const std::string parentId = parent ? parent->m_networkId.getValueString() : std::string();
            const char *const parentAppearance = (parent && parent->m_appearance) ? parent->m_appearance->getAppearanceTemplateName() : nullptr;
            WarningStrictFatal("Position (%f,%f,%f) is out-of-world and is invalid for object id=[%s], template=[%s], pointer=[%p], appearance=[%s], "
                               "parent id=[%s], template=[%s], pointer=[%p], appearance=[%s]\n",
                               static_cast<double>(position.x), static_cast<double>(position.y), static_cast<double>(position.z), thisId.c_str(),
                               getObjectTemplateName(), static_cast<const void *>(this), getAppearanceTemplateName(),
                               parent ? parentId.c_str() : static_cast<const char *>(nullptr), parent ? parent->getObjectTemplateName() : nullptr,
                               static_cast<const void *>(parent), parentAppearance);
        }
    }
}

void Object::positionChanged(bool dueToParentChange, const Vector &oldPosition)
{
    setObjectToWorldDirty(true);
    if (m_inWorld)
    {
        const Vector position(m_objectToParent.matrix[0][3], m_objectToParent.matrix[1][3], m_objectToParent.matrix[2][3]);
        validateObjectPosition(position);
        m_notificationList->positionChanged(*this, dueToParentChange, oldPosition);
        if (m_attachedObjects)
        {
            for (AttachedObjects::const_iterator i = m_attachedObjects->begin(); i != m_attachedObjects->end(); ++i)
            {
                Object *const attached = *i;
                const Vector childPosition(attached->m_objectToParent.matrix[0][3], attached->m_objectToParent.matrix[1][3],
                                           attached->m_objectToParent.matrix[2][3]);
                attached->positionChanged(true, childPosition);
            }
        }
    }
}

void Object::rotationChanged(bool dueToParentChange)
{
    setObjectToWorldDirty(true);
    if (m_inWorld)
    {
        m_notificationList->rotationChanged(*this, dueToParentChange);
        if (m_attachedObjects)
            for (AttachedObjects::const_iterator i = m_attachedObjects->begin(); i != m_attachedObjects->end(); ++i)
                (*i)->rotationChanged(true);
    }
}

void Object::positionAndRotationChanged(bool dueToParentChange, const Vector &oldPosition)
{
    setObjectToWorldDirty(true);
    if (m_inWorld)
    {
        const Vector position(m_objectToParent.matrix[0][3], m_objectToParent.matrix[1][3], m_objectToParent.matrix[2][3]);
        validateObjectPosition(position);
        m_notificationList->positionAndRotationChanged(*this, dueToParentChange, oldPosition);
        if (m_attachedObjects)
        {
            for (AttachedObjects::const_iterator i = m_attachedObjects->begin(); i != m_attachedObjects->end(); ++i)
            {
                Object *const attached = *i;
                const Vector childPosition(attached->m_objectToParent.matrix[0][3], attached->m_objectToParent.matrix[1][3],
                                           attached->m_objectToParent.matrix[2][3]);
                attached->positionAndRotationChanged(true, childPosition);
            }
        }
    }
}

void Object::cellChanged(bool dueToParentChange)
{
    setObjectToWorldDirty(true);
    if (m_inWorld)
    {
        m_notificationList->cellChanged(*this, dueToParentChange);
        if (m_attachedObjects)
            for (AttachedObjects::const_iterator i = m_attachedObjects->begin(); i != m_attachedObjects->end(); ++i)
                (*i)->cellChanged(true);
    }
}

void Object::extentChanged()
{
    if (m_inWorld)
        m_notificationList->extentChanged(*this);
}

void Object::pobFixupComplete()
{
    if (m_inWorld)
        m_notificationList->pobFixupComplete(*this);
}

// ======================================================================================================================================
// alter / conclude / scheduling

float Object::alter(float time)
{
    if (m_kill)
        return AlterResult::cms_kill;

    float result = AlterResult::cms_keepNoAlter;
    float childResult = AlterResult::cms_keepNoAlter;

    if (m_active)
    {
        if (m_appearance)
            AlterResult::incorporateAlterResult(result, m_appearance->alter(time));
        if (m_controller)
            AlterResult::incorporateAlterResult(result, m_controller->alter(time));
        if (m_dynamics)
            AlterResult::incorporateAlterResult(result, m_dynamics->alter(time));     // vtable +4

        if (s_objectsAlterChildrenAndContents)
        {
            if (m_attachedObjects)
            {
                int count = static_cast<int>(m_attachedObjects->size());
                int index = 0;
                while (index < count)
                {
                    Object *const child = (*m_attachedObjects)[static_cast<size_t>(index)];
                    if (!child->isChildObject())
                    {
                        ++index;
                    }
                    else if (!child->isInitialized())   // vtable +4
                    {
                        ++index;
                    }
                    else
                    {
                        ObjectExternals::hooks().alterSchedulerSyncChild(child);
                        const float childAlter = child->alter(time);
                        if (childAlter == AlterResult::cms_kill)
                        {
                            child->detachFromObjectKeepCell();
                            delete child;                        // vtable +0 (deleting)
                            --count;
                        }
                        else
                        {
                            ++index;
                            AlterResult::incorporateAlterResult(childResult, childAlter);
                        }
                    }
                }
                AlterResult::incorporateAlterResult(result, childResult);
            }
            if (m_containerProperty)
                ObjectExternals::hooks().containerPropertyAlter(m_containerProperty, time);   // the cached property's virtual alter
        }
    }
    return result;
}

void Object::conclude()
{
    if (m_active)
    {
        if (m_controller)
            m_controller->conclude();   // vtable +4
        if (m_attachedObjects)
            for (AttachedObjects::const_iterator i = m_attachedObjects->begin(); i != m_attachedObjects->end(); ++i)
                if ((*i)->isChildObject())
                    (*i)->conclude();
    }
}

void Object::scheduleForAlter()
{
    if (s_objectsAlterChildrenAndContents)
        scheduleForAlter_scheduleTopmostWorldParent();
    else
        ObjectExternals::hooks().alterSchedulerSchedule(this);
}

void Object::scheduleForAlter_scheduleTopmostWorldParent()
{
    Object *object = this;
    do
    {
        if (object->m_childObject)
        {
            for (Object *parent = object->m_attachedToObject; parent; parent = parent->m_attachedToObject)
            {
                object = parent;
                if (!object->m_childObject)
                    break;
            }
        }
        if (!object->m_inWorld)
        {
            const ContainedByProperty *container = object->getContainedByProperty();
            while (container)
            {
                Object *const containedBy = ObjectExternals::hooks().containedByPropertyGetContainedBy(container);
                if (!containedBy)
                    break;
                object = containedBy;
                if (object->m_inWorld)
                    break;
                container = object->getContainedByProperty();
            }
        }
    } while (object->m_childObject && object->m_attachedToObject);

    if (object->isInitialized())   // vtable +4
        ObjectExternals::hooks().alterSchedulerSchedule(object);
}

void Object::setIsAltering(bool isAltering) { m_isAltering = isAltering; }

// ======================================================================================================================================
// tangible extent

void Object::getTangibleExtentRecursive(AxialBox &box) const
{
    box = AxialBox();
    if (m_appearance)
        box = m_appearance->getTangibleExtent();

    const int count = getNumberOfChildObjects();
    for (int index = 0; index < count; ++index)
    {
        const Object *const child = getChildObject(index);
        if (child && child->isChildObject())
        {
            AxialBox childBox;
            child->getTangibleExtentRecursive(childBox);
            if (!childBox.isEmpty())
            {
                const Vector &mn = childBox.getMin();
                const Vector &mx = childBox.getMax();
                const float(*m)[4] = child->m_objectToParent.matrix;
                for (int corner = 0; corner < 8; ++corner)
                {
                    const Vector c((corner & 1) ? mx.x : mn.x, (corner & 4) ? mx.y : mn.y, (corner & 2) ? mx.z : mn.z);
                    const float x = F(((D(c.z) * m[0][2] + D(c.y) * m[0][1]) + D(c.x) * m[0][0]) + m[0][3]);
                    const float y = F(((D(c.x) * m[1][0] + D(c.z) * m[1][2]) + D(c.y) * m[1][1]) + m[1][3]);
                    const float z = F(((D(c.x) * m[2][0] + D(c.z) * m[2][2]) + D(c.y) * m[2][1]) + m[2][3]);
                    box.add(Vector(x, y, z));
                }
            }
        }
    }
}

AxialBox Object::getTangibleExtent() const
{
    AxialBox box;
    getTangibleExtentRecursive(box);
    if (box.isEmpty())
        box.add(getAppearanceSphereCenter());
    return box;
}

// ======================================================================================================================================
// AlterScheduler data interface (Object+0x98, see ScheduleData.h)

bool Object::hasScheduleData() const { return m_scheduleData != nullptr; }

void Object::createScheduleDataIfNecessary(uint64_t initialMostRecentAlterTime)
{
    if (!m_scheduleData)
    {
        if (m_isDestroyed)
            Fatal("createScheduleDataIfNecessary(): trying to add a destroyed object to the alter scheduler.");   // string
        m_scheduleData = new ScheduleData(initialMostRecentAlterTime);
        ObjectExternals::hooks().alterSchedulerInitializeScheduleData(this);
    }
}

uint64_t Object::getMostRecentAlterTime() const { return m_scheduleData->m_mostRecentAlterTime; }
void Object::setMostRecentAlterTime(uint64_t mostRecentAlterTime) { m_scheduleData->m_mostRecentAlterTime = mostRecentAlterTime; }

bool Object::isInAlterNowList() const
{
    return m_scheduleData && (m_scheduleData->m_nextAlterNow || m_scheduleData->m_previousAlterNow);
}

void Object::insertIntoAlterNowList(Object *afterThisObject)
{
    Object *const next = afterThisObject->m_scheduleData->m_nextAlterNow;
    m_scheduleData->m_previousAlterNow = afterThisObject;
    afterThisObject->m_scheduleData->m_nextAlterNow = this;
    m_scheduleData->m_nextAlterNow = next;
    if (next)
        next->m_scheduleData->m_previousAlterNow = this;
}

void Object::removeFromAlterNowList()
{
    ScheduleData *const data = m_scheduleData;
    Object *const previous = data->m_previousAlterNow;
    Object *const next = data->m_nextAlterNow;
    data->m_previousAlterNow = nullptr;
    if (previous)
        previous->m_scheduleData->m_nextAlterNow = next;
    m_scheduleData->m_nextAlterNow = nullptr;
    if (next)
        next->m_scheduleData->m_previousAlterNow = previous;
}

int Object::getAlterSchedulePhase() const { return m_scheduleData->m_alterSchedulePhase; }
void Object::setAlterSchedulePhase(int schedulePhaseIndex) { m_scheduleData->m_alterSchedulePhase = schedulePhaseIndex; }

bool Object::isInAlterNextFrameList() const
{
    return m_scheduleData && (m_scheduleData->m_nextAlterNextFrame || m_scheduleData->m_previousAlterNextFrame);
}

void Object::insertIntoAlterNextFrameList(Object *afterThisObject)
{
    Object *const next = afterThisObject->m_scheduleData->m_nextAlterNextFrame;
    m_scheduleData->m_previousAlterNextFrame = afterThisObject;
    afterThisObject->m_scheduleData->m_nextAlterNextFrame = this;
    m_scheduleData->m_nextAlterNextFrame = next;
    if (next)
        next->m_scheduleData->m_previousAlterNextFrame = this;
}

void Object::removeFromAlterNextFrameList()
{
    ScheduleData *const data = m_scheduleData;
    Object *const previous = data->m_previousAlterNextFrame;
    Object *const next = data->m_nextAlterNextFrame;
    data->m_previousAlterNextFrame = nullptr;
    if (previous)
        previous->m_scheduleData->m_nextAlterNextFrame = next;
    m_scheduleData->m_nextAlterNextFrame = nullptr;
    if (next)
        next->m_scheduleData->m_previousAlterNextFrame = previous;
}

bool Object::isInConcludeList() const
{
    return m_scheduleData && (m_scheduleData->m_nextConclude || m_scheduleData->m_previousConclude);
}

void Object::insertIntoConcludeList(Object *afterThisObject)
{
    Object *const next = afterThisObject->m_scheduleData->m_nextConclude;
    m_scheduleData->m_previousConclude = afterThisObject;
    afterThisObject->m_scheduleData->m_nextConclude = this;
    m_scheduleData->m_nextConclude = next;
    if (next)
        next->m_scheduleData->m_previousConclude = this;
}

void Object::removeFromConcludeList()
{
    ScheduleData *const data = m_scheduleData;
    Object *const previous = data->m_previousConclude;
    Object *const next = data->m_nextConclude;
    data->m_previousConclude = nullptr;
    if (previous)
        previous->m_scheduleData->m_nextConclude = next;
    m_scheduleData->m_nextConclude = nullptr;
    if (next)
        next->m_scheduleData->m_previousConclude = previous;
}

void **Object::getScheduleTimeMapIterator() { return &m_scheduleData->m_scheduleTimeMapIterator; }
Object *Object::getNextFromAlterNextFrameList() { return m_scheduleData->m_nextAlterNextFrame; }
Object *Object::getPreviousFromAlterNextFrameList() { return m_scheduleData->m_previousAlterNextFrame; }
Object *Object::getNextFromAlterNowList() { return m_scheduleData->m_nextAlterNow; }
Object *Object::getPreviousFromAlterNowList() { return m_scheduleData->m_previousAlterNow; }
Object *Object::getNextFromConcludeList() { return m_scheduleData->m_nextConclude; }
Object *Object::getPreviousFromConcludeList() { return m_scheduleData->m_previousConclude; }

void Object::setUseAlterScheduler(bool useAlterScheduler) { m_useAlterScheduler = useAlterScheduler; }
