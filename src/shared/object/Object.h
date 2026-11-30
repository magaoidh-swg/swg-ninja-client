// Object.h -- the base class of everything placed in the 3d world: a transform relative to a parent (or the world), an appearance,
// a controller and dynamics, attached child objects, properties and the hooks the world, cells and the alter scheduler use.
//
#ifndef SWG_SHARED_OBJECT_OBJECT_H
#define SWG_SHARED_OBJECT_OBJECT_H

#include "AxialBox.h"
#include "NetworkId.h"
#include "PropertyId.h"
#include "Tag.h"
#include "Transform.h"
#include "Vector.h"
#include "Watcher.h"

#include <cstdint>
#include <string>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Appearance;
class CellProperty;
class ClientObject;
class CollisionProperty;
class Container;
class ContainedByProperty;
class Controller;
class Dynamics;
class MemoryBlockManager;
class ObjectNotification;
class ObjectTemplate;
class Property;
class ScheduleData;
class ServerObject;
class SpatialSubdivisionHandle;
class Sphere;
namespace DPVS
{
    class Object;
}

// 4-byte packing as in the original: the 8-byte NetworkId sits at +0x20 after an unused word at +0x1c and must not make the class
// 8-byte aligned.
#pragma pack(push, 4)
class Object
{
public:
    // An immutable sorted list of notifications (by priority, then address), shared by every object with the same set
    // (NotificationListManager).
    class NotificationList;
    class NotificationListManager;

    // detachFromObject only distinguishes 0 ("re-attach to the parent's cell") from anything else
    enum DetachFlags
    {
        DF_parent = 0,
        DF_none = 1,
        DF_world = 2
    };

    using DpvsObjects = std::vector<DPVS::Object *>;
    using PropertyList = std::vector<Property *>;
    using AttachedObjects = std::vector<Object *>;

    using InWorldAddDpvsObjectHookFunction = void (*)(Object *, DPVS::Object *);
    using InWorldRemoveDpvsObjectHookFunction = void (*)(DPVS::Object *);
    using LeakedDpvsObjectHookFunction = void (*)(DPVS::Object *);

    // ------------------------------------------------------------------
    // module (install, remove = ExitChain "Object::remove")

    static void install(bool alterChildrenAndContents);
    static void remove();
    static bool isInstalled();
    static void setDpvsObjectHookFunctions(InWorldAddDpvsObjectHookFunction onAdd, InWorldRemoveDpvsObjectHookFunction onRemove,
                                           LeakedDpvsObjectHookFunction onLeak);
    static void setDisallowObjectDelete(bool disallowObjectDelete);
    static bool shouldObjectsAlterChildrenAndContents();

    // the debug flags SharedObject/{validateObjectPosition, logObjectDelete, reportPropertySearchStatistics}
    static void setValidateObjectPosition(bool enable);
    static void setLogObjectDelete(bool enable);
    static void setReportPropertySearchStatistics(bool enable);
    // property lookups counted per id and in total by getProperty; clears them
    static unsigned getPropertySearchCount(PropertyId which);
    static unsigned getTotalPropertySearches();
    static void clearPropertySearchStatistics();
    // interned notification lists, the shared empty list included (tests)
    static size_t getNotificationListCount();

    // ------------------------------------------------------------------
    // life cycle

    Object();
    Object(const ObjectTemplate *objectTemplate, const NetworkId &id);
    explicit Object(const ObjectTemplate *objectTemplate);
    Object(const Object &) = delete;
    Object &operator=(const Object &) = delete;
    virtual ~Object();

    virtual bool isInitialized() const;   // always true here

    bool isInWorld() const { return m_inWorld; }
    virtual void addToWorld();
    virtual void removeFromWorld();

    // notifications: has, add, remove (the second argument is taken but never read in this build)
    bool hasNotification(const ObjectNotification &notification) const;
    void addNotification(const ObjectNotification &notification, bool evenInWorld = false);
    void removeNotification(const ObjectNotification &notification, bool evenInWorld = false);

    WatchedByList &getWatchedByList() const { return m_watchedByList; }

    virtual float alter(float elapsedTime);
    virtual void conclude();
    bool getKill() const { return m_kill; }
    virtual void kill();
    virtual void setRegionOfInfluenceEnabled(bool on) const;

    virtual ContainedByProperty *getContainedByProperty();
    virtual const ContainedByProperty *getContainedByProperty() const;
    virtual void containedByModified(const NetworkId &before, const NetworkId &after, bool isLocal);
    virtual void arrangementModified(int before, int after, bool isLocal);

    // ------------------------------------------------------------------
    // identity: template name, type, debug name and dump, network id

    const ObjectTemplate *getObjectTemplate() const { return m_objectTemplate; }
    const char *getObjectTemplateName() const;
    Tag getObjectType() const;
    const char *getDebugName() const { return m_debugName; }
    void setDebugName(const char *text);
    std::string getDebugInformation(bool withParent = false) const;

    bool isActive() const { return m_active; }
    virtual void setActive(bool active);

    bool isAuthoritative() const { return m_authoritative; }
    void setAuthoritative(bool authoritative);

    const NetworkId &getNetworkId() const { return m_networkId; }
    void setNetworkId(const NetworkId &id);

    // cells: parent cell, in the world cell
    CellProperty *getParentCell() const;
    virtual void setParentCell(CellProperty *cell);
    bool isInWorldCell() const;

    // ------------------------------------------------------------------
    // appearance: steal, sphere, set, by name
    // tangible extent (recursion)

    const Appearance *getAppearance() const { return m_appearance; }
    Appearance *getAppearance() { return m_appearance; }
    Appearance *stealAppearance();
    const Vector &getAppearanceSphereCenter() const;
    Vector getAppearanceSphereCenter_w() const;
    float getAppearanceSphereRadius() const;
    void setAppearance(Appearance *replacement);
    void setAppearanceByName(const char *templateName);
    const char *getAppearanceTemplateName() const;
    AxialBox getTangibleExtent() const;

    // DPVS objects: add, remove
    void addDpvsObject(DPVS::Object *visibilityObject);
    void removeDpvsObject(DPVS::Object *visibilityObject);
    const DpvsObjects *getDpvsObjects() const { return m_dpvsObjects; }

    // controller, dynamics (the object owns both)
    const Controller *getController() const { return m_controller; }
    Controller *getController() { return m_controller; }
    void setController(Controller *replacement);
    const Dynamics *getDynamics() const { return m_dynamics; }
    Dynamics *getDynamics() { return m_dynamics; }
    void setDynamics(Dynamics *replacement);

    // ------------------------------------------------------------------
    // attachment: keep the parent-relative transform, keep the world transform, detach

    void attachToObject_p(Object *holder, bool asChild);
    void attachToObject_w(Object *holder, bool asChild);
    void detachFromObject(DetachFlags detachFlags);
    virtual void detachFromObjectKeepCell();   // detachFromObject(DF_parent)

    bool isChildObject() const { return m_childObject; }
    Object *getParent() { return m_childObject ? m_attachedToObject : nullptr; }
    const Object *getParent() const { return m_childObject ? m_attachedToObject : nullptr; }
    Object *getAttachedTo() { return m_attachedToObject; }
    const Object *getAttachedTo() const { return m_attachedToObject; }
    Object *getRootParent();
    const Object *getRootParent() const;

    // the attached objects and the child objects are the same list
    int getNumberOfAttachedObjects() const;
    Object *getAttachedObject(int which);
    const Object *getAttachedObject(int which) const;
    int getNumberOfChildObjects() const;
    Object *getChildObject(int which);
    const Object *getChildObject(int which) const;
    void addChildObject_o(Object *child);
    void addChildObject_p(Object *child);

    // properties: add, get, remove
    void addProperty(Property &added);
    const Property *getProperty(const PropertyId &which) const;
    Property *getProperty(const PropertyId &which);
    void removeProperty(const PropertyId &which);

    // ------------------------------------------------------------------
    // scale (own, with the children) and transforms

    const Vector &getScale() const { return m_scale; }
    void setScale(const Vector &factors);
    void setRecursiveScale(const Vector &factors);

    const Transform &getTransform_o2p() const { return m_objectToParent; }
    const Transform &getTransform_o2w() const;   // export ?getTransform_o2w@Object@@QBEABVTransform@@XZ
    Transform getTransform_o2c() const;
    const Transform &getTransform_p2w() const
    {
        return m_attachedToObject != nullptr ? m_attachedToObject->getTransform_o2w() : Transform::identity;
    }
    Vector findPosition_w() const;
    Vector getPosition_w() const { return getTransform_o2w().getPosition_p(); }
    Vector getPosition_p() const { return m_objectToParent.getPosition_p(); }
    void setPosition_p(const Vector &where);
    void setPosition_w(const Vector &where);
    void setTransform_o2p(const Transform &placement);
    void setTransform_o2w(const Transform &placement);
    void setTransformIJK_o2p(const Vector &axisI, const Vector &axisJ, const Vector &axisK);
    void setTransformKJ_o2p(const Vector &axisK, const Vector &axisJ);

    Transform &getTransform_a2w();                       // gives the object a default Appearance when it has none
    void setTransform_a2w(const Transform &placement);

    void move_p(const Vector &offset);
    void move_o(const Vector &offset);

    void yaw_o(float angle);
    void pitch_o(float angle);
    void roll_o(float angle);
    void resetRotate_o2p();
    void resetRotateTranslate_o2p();
    void lookAt_w(const Vector &target);
    void lookAt_p(const Vector &target, const Vector &up);
    void lookAt_o(const Vector &target);
    void lookAt_o(const Vector &target, const Vector &up);

    Vector getObjectFrameI_p() const { return m_objectToParent.getLocalFrameI_p(); }
    Vector getObjectFrameJ_p() const { return m_objectToParent.getLocalFrameJ_p(); }
    Vector getObjectFrameK_p() const { return m_objectToParent.getLocalFrameK_p(); }
    Vector getObjectFrameI_w() const { return getTransform_o2w().getLocalFrameI_p(); }
    Vector getObjectFrameJ_w() const { return getTransform_o2w().getLocalFrameJ_p(); }
    Vector getObjectFrameK_w() const { return getTransform_o2w().getLocalFrameK_p(); }
    Vector getParentFrameI_o() const { return m_objectToParent.getParentFrameI_l(); }
    Vector getParentFrameJ_o() const { return m_objectToParent.getParentFrameJ_l(); }
    Vector getParentFrameK_o() const { return m_objectToParent.getParentFrameK_l(); }

    Vector rotate_o2p(const Vector &value) const { return m_objectToParent.rotate_l2p(value); }
    Vector rotateTranslate_o2p(const Vector &value) const { return m_objectToParent.rotateTranslate_l2p(value); }
    Vector rotate_p2o(const Vector &value) const { return m_objectToParent.rotate_p2l(value); }
    Vector rotateTranslate_p2o(const Vector &value) const { return m_objectToParent.rotateTranslate_p2l(value); }
    Vector rotate_o2w(const Vector &value) const { return getTransform_o2w().rotate_l2p(value); }
    Vector rotateTranslate_o2w(const Vector &value) const { return getTransform_o2w().rotateTranslate_l2p(value); }
    Vector rotate_w2o(const Vector &value) const { return getTransform_o2w().rotate_p2l(value); }
    Vector rotateTranslate_w2o(const Vector &value) const { return getTransform_o2w().rotateTranslate_p2l(value); }
    Vector rotate_p2w(const Vector &value) const;
    Vector rotateTranslate_p2w(const Vector &value) const;
    Vector rotate_w2p(const Vector &value) const;
    Vector rotateTranslate_w2p(const Vector &value) const;
    Sphere rotateTranslate_o2w(const Sphere &bounds) const;
    Sphere rotateTranslate_w2o(const Sphere &bounds) const;

    virtual void scheduleForAlter();

    // ------------------------------------------------------------------
    // container properties (the one cached at +0x88; pick it by property id) and the rest

    Property *getContainerProperty() { return m_containerProperty; }
    const Property *getContainerProperty() const { return m_containerProperty; }
    Property *getSlottedContainerProperty();
    const Property *getSlottedContainerProperty() const;
    Property *getVolumeContainerProperty();
    const Property *getVolumeContainerProperty() const;
    CellProperty *getCellProperty();
    const CellProperty *getCellProperty() const;
    Property *getPortalProperty();
    const Property *getPortalProperty() const;
    CollisionProperty *getCollisionProperty() { return m_collisionProperty; }
    const CollisionProperty *getCollisionProperty() const { return m_collisionProperty; }

    SpatialSubdivisionHandle *getSpatialSubdivisionHandle() { return m_spatialSubdivisionHandle; }
    void setSpatialSubdivisionHandle(SpatialSubdivisionHandle *handle);

    virtual ClientObject *asClientObject();
    virtual const ClientObject *asClientObject() const;
    virtual ServerObject *asServerObject();
    virtual const ServerObject *asServerObject() const;

    bool isDestroyed() const { return m_isDestroyed; }
    bool isAltering() const { return m_isAltering; }
    void setIsAltering(bool isAltering);
    void extentChanged();
    void pobFixupComplete();

    bool getUseAlterScheduler() const { return m_useAlterScheduler; }
    void setUseAlterScheduler(bool useAlterScheduler);

    // ------------------------------------------------------------------
    // the AlterScheduler's view of the ScheduleData block (a friend in the original)

    bool hasScheduleData() const;
    void createScheduleDataIfNecessary(uint64_t firstAlterTime);
    uint64_t getMostRecentAlterTime() const;
    void setMostRecentAlterTime(uint64_t mostRecentAlterTime);
    bool isInAlterNextFrameList() const;
    void insertIntoAlterNextFrameList(Object *predecessor);
    void removeFromAlterNextFrameList();
    int getAlterSchedulePhase() const;
    void setAlterSchedulePhase(int phase);
    bool isInAlterNowList() const;
    void insertIntoAlterNowList(Object *predecessor);
    void removeFromAlterNowList();
    bool isInConcludeList() const;
    void insertIntoConcludeList(Object *predecessor);
    void removeFromConcludeList();
    void **getScheduleTimeMapIterator();
    Object *getNextFromAlterNextFrameList();       // block +0x8
    Object *getPreviousFromAlterNextFrameList();   // block +0xc
    Object *getNextFromAlterNowList();             // block +0x10
    Object *getPreviousFromAlterNowList();         // block +0x14
    Object *getNextFromConcludeList();             // block +0x18
    Object *getPreviousFromConcludeList();         // block +0x1c

    // the shared world-transform cache, visible to the tests
    bool isObjectToWorldDirty() const { return m_objectToWorldDirty; }
    int getRotationsSinceReorthonormalize() const { return m_rotations; }
    const Transform *getObjectToWorldCache() const { return m_objectToWorld; }

protected:
    void scheduleForAlter_scheduleTopmostWorldParent();
    virtual void positionChanged(bool becauseOfParent, const Vector &previousPosition);
    virtual void rotationChanged(bool becauseOfParent);
    virtual void positionAndRotationChanged(bool becauseOfParent, const Vector &previousPosition);

private:
    // local rotations between two re-orthonormalisations of the object-to-parent transform
    static const int kRotationsBeforeRepair = 255;

    void reorthonormalize();
    void countLocalRotation();
    void cellChanged(bool becauseOfParent);
    void setObjectToWorldDirty(bool dirty) const;
    void initializeCommon();
    void validateObjectPosition(const Vector &position) const;
    void getTangibleExtentRecursive(AxialBox &extent) const;
    static Vector transformSphereCenterW2O(const Transform &placement, const Vector &center);

    friend class MemoryBlockManagedObject;
    friend class RenderWorld;      // drawScene moves the pre-scene objects through the object-to-parent position
    friend class CellProperty;     // write the object-to-parent transform without notifications
    friend class PortalProperty;

    // +0x04: never written by the original constructors
    uint32_t m_reserved4;

protected:
    PropertyList *const m_propertyList;   // +0x08

private:
    // +0x0c, bit by bit
    bool m_inWorld : 1;
    bool m_active : 1;
    bool m_kill : 1;
    bool m_authoritative : 1;
    bool m_childObject : 1;
    mutable bool m_objectToWorldDirty : 1;
    bool m_isDestroyed : 1;
    bool m_isAltering : 1;

    // (the constructors in Object.cpp set every field; the defaults below only make the null state explicit)
    ObjectTemplate const *m_objectTemplate = nullptr;       // +0x10
    NotificationList const *m_notificationList = nullptr;   // +0x14
    char *m_debugName = nullptr;                            // +0x18
    uint32_t m_reserved1c;                                  // +0x1c (never written by the original constructors)
    NetworkId m_networkId;                                  // +0x20
    Appearance *m_appearance = nullptr;                     // +0x28
    Controller *m_controller = nullptr;                     // +0x2c
    Dynamics *m_dynamics = nullptr;                         // +0x30
    Object *m_attachedToObject = nullptr;                   // +0x34
    AttachedObjects *m_attachedObjects = nullptr;           // +0x38
    DpvsObjects *m_dpvsObjects = nullptr;                   // +0x3c
    int m_rotations = 0;                                    // +0x40
    Vector m_scale;                                         // +0x44
    Transform m_objectToParent;                             // +0x50
    mutable Transform *m_objectToWorld = nullptr;           // +0x80
    mutable WatchedByList m_watchedByList;                  // +0x84
    Property *m_containerProperty = nullptr;                // +0x88
    CollisionProperty *m_collisionProperty = nullptr;       // +0x8c
    SpatialSubdivisionHandle *m_spatialSubdivisionHandle = nullptr;   // +0x90
    bool m_useAlterScheduler = true;                        // +0x94
    ScheduleData *m_scheduleData = nullptr;                 // +0x98

protected:
    ContainedByProperty *m_containedBy = nullptr;   // +0x9c
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(Object) == 0xa0, "Object: 0xa0 bytes, the MemoryBlockManagedObject element size");

// ======================================================================
// inline members that need the complete class

inline void Object::setPosition_p(const Vector &where)
{
    const Vector previous = m_objectToParent.getPosition_p();
    m_objectToParent.setPosition_p(where);
    positionChanged(false, previous);
}

inline void Object::setPosition_w(const Vector &where)
{
    setPosition_p(m_attachedToObject != nullptr ? m_attachedToObject->rotateTranslate_w2o(where) : where);
}

inline void Object::setTransform_o2p(const Transform &placement)
{
    const Vector previous = m_objectToParent.getPosition_p();
    m_objectToParent = placement;
    positionAndRotationChanged(false, previous);
}

inline void Object::setTransformIJK_o2p(const Vector &axisI, const Vector &axisJ, const Vector &axisK)
{
    m_objectToParent.setLocalFrameIJK_p(axisI, axisJ, axisK);
    rotationChanged(false);
}

inline void Object::setTransformKJ_o2p(const Vector &axisK, const Vector &axisJ)
{
    m_objectToParent.setLocalFrameKJ_p(axisK, axisJ);
    rotationChanged(false);
}

// the original's inline reorthonormalisation (Transform, then the counter restarts)
inline void Object::reorthonormalize()
{
    m_objectToParent.reorthonormalize();
    m_rotations = 0;
}

// after every local yaw / pitch / roll: repair the transform every kRotationsBeforeRepair rotations, then notify
inline void Object::countLocalRotation()
{
    ++m_rotations;
    if (m_rotations >= kRotationsBeforeRepair)
        reorthonormalize();
    rotationChanged(false);
}

inline void Object::yaw_o(float angle)
{
    if (angle == 0.0f)
        return;
    m_objectToParent.yaw_l(angle);
    countLocalRotation();
}

inline void Object::pitch_o(float angle)
{
    if (angle == 0.0f)
        return;
    m_objectToParent.pitch_l(angle);
    countLocalRotation();
}

inline void Object::roll_o(float angle)
{
    if (angle == 0.0f)
        return;
    m_objectToParent.roll_l(angle);
    countLocalRotation();
}

inline void Object::resetRotate_o2p()
{
    m_objectToParent.resetRotate_l2p();
    m_rotations = 0;
    rotationChanged(false);
}

inline void Object::resetRotateTranslate_o2p()
{
    const Vector previous = m_objectToParent.getPosition_p();
    m_objectToParent.resetRotateTranslate_l2p();
    m_rotations = 0;
    positionAndRotationChanged(false, previous);
}

inline void Object::move_o(const Vector &offset)
{
    move_p(m_objectToParent.rotate_l2p(offset));
}

#endif
