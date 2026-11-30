// ClientWorld.cpp -- see ClientWorld.h.  The SphereTree template it instantiates is src/shared/math/SphereTree.h.
#include "ClientWorld.h"

#include "Appearance.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientWorldExternals.h"
#include "ClientWorldInternal.h"
#include "AlterScheduler.h"
#include "FastAlters.h"
#include "FastCollision.h"
#include "Fatal.h"
#include "HighFrameRate.h"
#include "Object.h"
#include "ObjectList.h"
#include "X87Precision.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <string>

#ifndef _WIN32
#define _stricmp strcasecmp
#endif

using namespace ClientWorldNamespace;

namespace ClientWorldNamespace
{
    // ---- state ---------------------------------------------------------------------------------------
    bool ms_installed = false;
    ClientWorld::CollisionDetectionFunction ms_collisionDetectionFunction = nullptr;
    const Object *ms_overrideExcludeObject = nullptr;
    ObjectList *ms_cameraList = nullptr;
    ObjectList *ms_lightList = nullptr;
    const Camera *ms_useCamera = nullptr;
    bool ms_concludePlayerOnly = false;
    bool ms_debugReport = false;
    bool ms_renderTangibleSphereTree = false;
    bool ms_renderTangibleNotTargetableSphereTree = false;
    bool ms_renderTangibleFloraSphereTree = false;
    bool ms_logWorld = false;

    ObjectSphereTree ms_tangibleSphereTree;
    ObjectSphereTree ms_tangibleNotTargetableSphereTree;
    ObjectSphereTree ms_tangibleFloraSphereTree;

    ClientWorld::TangibleNotification ms_tangibleNotification;
    ClientWorld::TangibleNotTargetableNotification ms_tangibleNotTargetableNotification;
    ClientWorld::TangibleFloraNotification ms_tangibleFloraNotification;
    ClientWorld::IntangibleNotification ms_intangibleNotification;

    // a free list of result vectors for the collision queries
    typedef std::vector<ClientWorld::ObjectVector *> ObjectVectorList;
    ObjectVectorList ms_objectVectorList;

    ClientWorld::ObjectVector &allocateObjectVector()
    {
        if (ms_objectVectorList.empty())
            ms_objectVectorList.push_back(new ClientWorld::ObjectVector);
        ClientWorld::ObjectVector *const result = ms_objectVectorList.back();
        ms_objectVectorList.pop_back();
        return *result;
    }
    void freeObjectVector(ClientWorld::ObjectVector &objectVector)
    {
        objectVector.clear();
        ms_objectVectorList.push_back(&objectVector);
    }

    ObjectSphereTree &getTangibleSphereTree() { return ms_tangibleSphereTree; }
    ObjectSphereTree &getTangibleNotTargetableSphereTree() { return ms_tangibleNotTargetableSphereTree; }
    ObjectSphereTree &getTangibleFloraSphereTree() { return ms_tangibleFloraSphereTree; }

    // removes every object still in a sphere tree from it (the objects keep their stale handles, like in the original)
    void clearSphereTree(ObjectSphereTree &sphereTree)
    {
        ClientWorld::ObjectVector objectVector;
        sphereTree.dumpSphereTreeObjects(objectVector);
        for (size_t i = 0; i < objectVector.size(); ++i)
        {
            Object *const object = objectVector[i];
            if (object)
                sphereTree.removeObject(object->getSpatialSubdivisionHandle());
        }
    }
}

// ======================================================================
// ClientWorldNamespace::ObjectSphereExtentAccessor / NoSkeletalAppearanceFilter / CollisionObjectSorter
// ======================================================================

// appearance sphere in world space, the radius scaled by the length of the object scale for a non skeletal appearance; an object
// without appearance is a sphere of radius 1 at its position
Sphere ObjectSphereExtentAccessor::getExtent(Object *object)
{
    using SphereTreeDetail::Fp;
    const Fp fp;
    const Appearance *const appearance = object->getAppearance();
    if (!appearance)
    {
        const Vector position = object->getTransform_o2w().getPosition_p();
        return Sphere(position, 1.0f);
    }
    // the world-space appearance sphere centre with the x87 register rounding of the current precision control (Object::getAppearanceSphereCenter_w models PC_53 only):
    // z row first: ((m22*cz + m21*cy) + m20*cx) + m23, then y, then x
    const Vector &local = object->getAppearanceSphereCenter();
    const float(*m)[4] = object->getTransform_o2w().matrix;
    const float cz = Fp::st(fp.add(fp.add(fp.add(fp.mul(m[2][2], local.z), fp.mul(m[2][1], local.y)), fp.mul(m[2][0], local.x)), m[2][3]));
    const float cy = Fp::st(fp.add(fp.add(fp.add(fp.mul(m[1][2], local.z), fp.mul(m[1][1], local.y)), fp.mul(m[1][0], local.x)), m[1][3]));
    const float cx = Fp::st(fp.add(fp.add(fp.add(fp.mul(m[0][2], local.z), fp.mul(m[0][1], local.y)), fp.mul(m[0][0], local.x)), m[0][3]));
    const Vector center(cx, cy, cz);
    float radius;
    if (!appearance->asSkeletalAppearance2())
    {
        const Vector &scale = object->getScale();
        const float scaleLength = Fp::st(fp.sqrt(fp.add(fp.add(fp.mul(scale.z, scale.z), fp.mul(scale.x, scale.x)), fp.mul(scale.y, scale.y))));
        radius = Fp::st(fp.mul(object->getAppearanceSphereRadius(), scaleLength));
    }
    else
        radius = object->getAppearanceSphereRadius();
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    return Sphere(center, radius);
}

bool NoSkeletalAppearanceFilter::operator()(Object *const &object) const
{
    const Appearance *const appearance = object->getAppearance();
    if (appearance && appearance->asSkeletalAppearance2())
        return false;
    return true;
}

// the distance of the first object is stored to a float, the second stays in a register; a NULL object has distance 0
bool CollisionObjectSorter::operator()(const Object *object1, const Object *object2) const
{
    using SphereTreeDetail::Fp;
    const Fp fp;
    float distance1 = 0.0f;
    if (object1)
    {
        const Transform &t = object1->getTransform_o2w();
        const Vector p = t.getPosition_p();
        const float dx = Fp::st(fp.sub(m_position_w.x, p.x));
        const double dy = fp.sub(m_position_w.y, p.y);
        const double dz = fp.sub(m_position_w.z, p.z);
        distance1 = Fp::st(fp.add(fp.add(fp.mul(dz, dz), fp.mul(dy, dy)), fp.mul(dx, dx)));
    }
    double distance2 = 0.0;
    if (object2)
    {
        const Transform &t = object2->getTransform_o2w();
        const Vector p = t.getPosition_p();
        const float dx = Fp::st(fp.sub(m_position_w.x, p.x));
        const double dy = fp.sub(m_position_w.y, p.y);
        const double dz = fp.sub(m_position_w.z, p.z);
        distance2 = fp.add(fp.add(fp.mul(dz, dz), fp.mul(dy, dy)), fp.mul(dx, dx));
    }
    return distance1 < distance2;
}

// ======================================================================
// ClientWorld::TangibleNotification and the other notifications
// ======================================================================

namespace
{
    // The shared body of the three tangible notifications: the object goes into `tree` (the caller puts it into the matching World list).
    void addToTree(ObjectSphereTree &tree, Object &object)
    {
        object.setSpatialSubdivisionHandle(tree.addObject(&object));
    }
    // NodeHandle::removeObject (the handle is returned to the pool); a handle without node is left alone
    void removeFromTree(ObjectSphereTree &tree, Object &object)
    {
        SpatialSubdivisionHandle *const handle = object.getSpatialSubdivisionHandle();
        if (handle)
            tree.removeObject(handle);
    }
    // re-insert after a change of position / extent: out of the tree, new sphere, back in (the object keeps no handle when the sphere is invalid).
    // The inlined insertion of these notifications grows the root with Sphere::contains (radius difference in a register), unlike the first
    // insertion of addToWorld: SphereTree::reinsertObject.
    void reinsert(ObjectSphereTree &tree, Object &object)
    {
        removeFromTree(tree, object);
        object.setSpatialSubdivisionHandle(tree.reinsertObject(&object));
    }
}

ClientWorld::TangibleNotification::TangibleNotification() : ObjectNotification() {}
ClientWorld::TangibleNotification::~TangibleNotification() {}

void ClientWorld::TangibleNotification::addToWorld(Object &object) const
{
    if (!object.isChildObject() && object.getSpatialSubdivisionHandle() == nullptr)
    {
        World::addObject(&object, WOL_Tangible);
        addToTree(ms_tangibleSphereTree, object);
    }
}

void ClientWorld::TangibleNotification::removeFromWorld(Object &object) const
{
    if (!object.isChildObject())
    {
        World::removeObject(&object, WOL_Tangible);
        removeFromTree(ms_tangibleSphereTree, object);
        object.setSpatialSubdivisionHandle(nullptr);
    }
}

bool ClientWorld::TangibleNotification::positionChanged(Object &object, bool, const Vector &) const
{
    if (!object.isChildObject() && object.getSpatialSubdivisionHandle() != nullptr)
        reinsert(ms_tangibleSphereTree, object);
    return true;
}

// calls positionChanged
bool ClientWorld::TangibleNotification::positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const
{
    return positionChanged(object, dueToParentChange, oldPosition);
}

void ClientWorld::TangibleNotification::extentChanged(Object &object) const
{
    if (!object.isChildObject() && object.getSpatialSubdivisionHandle() != nullptr)
        reinsert(ms_tangibleSphereTree, object);
}

ClientWorld::TangibleNotTargetableNotification::TangibleNotTargetableNotification() : ObjectNotification() {}
ClientWorld::TangibleNotTargetableNotification::~TangibleNotTargetableNotification() {}

void ClientWorld::TangibleNotTargetableNotification::addToWorld(Object &object) const
{
    if (!object.isChildObject() && object.getSpatialSubdivisionHandle() == nullptr)
    {
        World::addObject(&object, WOL_TangibleNotTargetable);
        addToTree(ms_tangibleNotTargetableSphereTree, object);
    }
}

void ClientWorld::TangibleNotTargetableNotification::removeFromWorld(Object &object) const
{
    if (!object.isChildObject())
    {
        World::removeObject(&object, WOL_TangibleNotTargetable);
        removeFromTree(ms_tangibleNotTargetableSphereTree, object);
        object.setSpatialSubdivisionHandle(nullptr);
    }
}

bool ClientWorld::TangibleNotTargetableNotification::positionChanged(Object &object, bool, const Vector &) const
{
    if (!object.isChildObject() && object.getSpatialSubdivisionHandle() != nullptr)
        reinsert(ms_tangibleNotTargetableSphereTree, object);
    return true;
}

bool ClientWorld::TangibleNotTargetableNotification::positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const
{
    return positionChanged(object, dueToParentChange, oldPosition);
}

void ClientWorld::TangibleNotTargetableNotification::extentChanged(Object &object) const
{
    if (!object.isChildObject() && object.getSpatialSubdivisionHandle() != nullptr)
        reinsert(ms_tangibleNotTargetableSphereTree, object);
}

ClientWorld::TangibleFloraNotification::TangibleFloraNotification() : ObjectNotification() {}    // ctor, not in the function table
ClientWorld::TangibleFloraNotification::~TangibleFloraNotification() {}

// unlike the other two there is no check for an existing handle
void ClientWorld::TangibleFloraNotification::addToWorld(Object &object) const
{
    if (!object.isChildObject())
    {
        World::addObject(&object, WOL_TangibleFlora);
        addToTree(ms_tangibleFloraSphereTree, object);
    }
}

void ClientWorld::TangibleFloraNotification::removeFromWorld(Object &object) const
{
    if (!object.isChildObject())
    {
        World::removeObject(&object, WOL_TangibleFlora);
        removeFromTree(ms_tangibleFloraSphereTree, object);
        object.setSpatialSubdivisionHandle(nullptr);
    }
}

// flora does not move; the original returns true (the DEBUG_FATAL of the source is compiled out)
bool ClientWorld::TangibleFloraNotification::positionChanged(Object &, bool, const Vector &) const { return true; }
bool ClientWorld::TangibleFloraNotification::positionAndRotationChanged(Object &, bool, const Vector &) const { return true; }

// no checks at all (not even for a child object or a missing handle)
void ClientWorld::TangibleFloraNotification::extentChanged(Object &object) const { reinsert(ms_tangibleFloraSphereTree, object); }

ClientWorld::IntangibleNotification::IntangibleNotification() : ObjectNotification() {}
ClientWorld::IntangibleNotification::~IntangibleNotification() {}

void ClientWorld::IntangibleNotification::addToWorld(Object &object) const
{
    if (!object.isChildObject())
        World::addObject(&object, WOL_Intangible);
}

void ClientWorld::IntangibleNotification::removeFromWorld(Object &object) const
{
    if (!object.isChildObject())
        World::removeObject(&object, WOL_Intangible);
}

// ======================================================================
// ClientWorld
// ======================================================================

const ObjectNotification &ClientWorld::getTangibleNotification() { return ms_tangibleNotification; }
const ObjectNotification &ClientWorld::getTangibleNotTargetableNotification() { return ms_tangibleNotTargetableNotification; }
const ObjectNotification &ClientWorld::getTangibleFloraNotification() { return ms_tangibleFloraNotification; }
const ObjectNotification &ClientWorld::getIntangibleNotification() { return ms_intangibleNotification; }

namespace
{
    const ObjectNotification *hookTangible() { return &ms_tangibleNotification; }
    const ObjectNotification *hookTangibleNotTargetable() { return &ms_tangibleNotTargetableNotification; }
    const ObjectNotification *hookTangibleFlora() { return &ms_tangibleFloraNotification; }
    const ObjectNotification *hookIntangible() { return &ms_intangibleNotification; }
    Object *hookGetPlayer() { return ClientWorldExternals::hooks().getPlayer(); }
}

void ClientWorld::bindClientObjectHooks()
{
    ClientObjectExternals::Hooks &hooks = ClientObjectExternals::hooks();
    hooks.getTangibleNotification = &hookTangible;
    hooks.getTangibleNotTargetableNotification = &hookTangibleNotTargetable;
    hooks.getTangibleFloraNotification = &hookTangibleFlora;
    hooks.getIntangibleNotification = &hookIntangible;
}

void ClientWorld::install(CollisionDetectionFunction collisionDetectionFunction)
{
    ms_installed = true;
    World::install();
    ms_collisionDetectionFunction = collisionDetectionFunction;
    ms_cameraList = new ObjectList(10);
    ms_lightList = new ObjectList(100);
    ClientWorldExternals::Hooks &h = ClientWorldExternals::hooks();
    h.registerDebugFlag(&ms_concludePlayerOnly, "ClientGame/ClientWorld", "concludePlayerOnly", nullptr);
    h.registerDebugFlag(&ms_debugReport, "ClientGame/ClientWorld", "reportWorld", nullptr);
    h.registerDebugFlag(&ms_renderTangibleSphereTree, "ClientGame/ClientWorld", "renderTangibleSphereTree", nullptr);
    h.registerDebugFlag(&ms_renderTangibleNotTargetableSphereTree, "ClientGame/ClientWorld", "renderTangibleNotTargetableSphereTree", nullptr);
    h.registerDebugFlag(&ms_renderTangibleFloraSphereTree, "ClientGame/ClientWorld", "renderTangibleFloraSphereTree", nullptr);
    h.registerDebugFlag(&ms_logWorld, "ClientGame/ClientWorld", "logWorld", nullptr);
    bindClientObjectHooks();
    HighFrameRate::resetSchedulerTicks();   // new code, no counterpart in the original: the scheduler's pacing of the new world starts again (see update)
}

void ClientWorld::remove()
{
    ms_installed = false;
    World::remove();

    // the sphere trees should be empty (World::remove deleted the objects, whose destructors removed them); clean up what is left
    if (ms_tangibleSphereTree.getObjectCount() > 0)
        clearSphereTree(ms_tangibleSphereTree);
    if (ms_tangibleNotTargetableSphereTree.getObjectCount() != 0)
        clearSphereTree(ms_tangibleNotTargetableSphereTree);
    if (ms_tangibleFloraSphereTree.getObjectCount() != 0)
        clearSphereTree(ms_tangibleFloraSphereTree);

    delete ms_cameraList;
    ms_cameraList = nullptr;
    if (ms_lightList)
        ms_lightList->removeAll(true);
    delete ms_lightList;
    ms_lightList = nullptr;

    ClientWorldExternals::Hooks &h = ClientWorldExternals::hooks();
    h.unregisterDebugFlag(&ms_concludePlayerOnly);
    h.unregisterDebugFlag(&ms_debugReport);
    h.unregisterDebugFlag(&ms_renderTangibleSphereTree);
    h.unregisterDebugFlag(&ms_renderTangibleNotTargetableSphereTree);
    h.unregisterDebugFlag(&ms_renderTangibleFloraSphereTree);
    h.unregisterDebugFlag(&ms_logWorld);

    for (size_t i = 0; i < ms_objectVectorList.size(); ++i)
        delete ms_objectVectorList[i];
    ms_objectVectorList.clear();
}

void ClientWorld::defaultCollisionDetectionFunction(float) {}

void ClientWorld::update(float time)
{
    World::beginFrame();
    ClientWorldExternals::hooks().executeClientCommands();
    // New code, no counterpart in the original: the scheduler advances its clock by whole milliseconds a frame
    // which the original's 30 frames a second turn into 33 of every 33.35 ms -- but 8 of 8.33 at 120 and 6 of 6.94 at 144 frames a second, where every object
    // (the player's walk, the animations, the DataTransform timers) would run 4 / 14 % slower in real time.  While the original's pacing is emulated the
    // scheduler gets the milliseconds of the frames of that pacing (HighFrameRate::stepSchedulerTicks), as the float nearest this frame's time that gives them;
    // a frame without a whole millisecond alters no object (the original would bump the scheduler a millisecond).  Off: the original's call with the frame's time
    float schedulerTime = time;
    bool alterObjects = true;
    if (HighFrameRate::isActive())
    {
        const int64_t ticks = HighFrameRate::stepSchedulerTicks(time);
        alterObjects = ticks > 0;
        if (alterObjects)
            schedulerTime = HighFrameRate::schedulerTimeForTicks(ticks, time);
        HighFrameRate::noteSchedulerTicks(ticks);   // the frame probe (a count; nothing else)
    }
    else if (HighFrameRate::isProbing())
    {
        // the frame probe: what the scheduler makes of the frame time (a frame without a whole millisecond bumped to one)
        const int64_t ticks = HighFrameRate::originalSchedulerTicks(time);
        HighFrameRate::noteSchedulerTicks(ticks > 0 ? ticks : 1);
    }
    if (alterObjects)
    {
        FastAlters::beginAlterPass();   // measurement only (SWG_W34_01_STATS; nothing otherwise)
        if (!ms_concludePlayerOnly)
            AlterScheduler::alterAndConclude(schedulerTime);
        else
            AlterScheduler::alterAllAndConcludeOne(schedulerTime, ClientWorldExternals::hooks().getPlayer());
        FastAlters::endAlterPass();
    }
    if (ms_collisionDetectionFunction)
        ms_collisionDetectionFunction(time);
    ms_cameraList->prepareToAlter();
    ms_cameraList->alter(time);
    ms_cameraList->conclude();
    World::endFrame();
    FastAlters::endFrame();   // measurement only: the statistics line at the end of its window
    FastCollision::endFrame();   // measurement only (SWG_W35_02_STATS / _RECORD; nothing otherwise)
}

void ClientWorld::updateIfYouKnowWhatYoureDoing(float time) { update(time); }

void ClientWorld::addRenderHookFunctions(const Camera *camera)
{
    ms_useCamera = camera;
    ClientWorldExternals::hooks().addTerrainRenderHooks(camera);
}

void ClientWorld::removeRenderHookFunctions()
{
    ms_useCamera = nullptr;
    ClientWorldExternals::hooks().removeTerrainRenderHooks();
}

void ClientWorld::draw()
{
    for (int i = 0; i < ms_cameraList->getNumberOfObjects(); ++i)
    {
        Object *const camera = ms_cameraList->getObject(i);
        if (camera->isActive())
        {
            addRenderHookFunctions(reinterpret_cast<const Camera *>(camera));
            ClientWorldExternals::hooks().renderCamera(camera);
            removeRenderHookFunctions();
        }
    }
}

void ClientWorld::addCamera(Object *camera)
{
    camera->addToWorld();
    ms_cameraList->addObject(camera);
    camera->setUseAlterScheduler(false);
}

void ClientWorld::removeCamera(Object *camera)
{
    camera->removeFromWorld();
    ms_cameraList->removeObject(camera);
}

void ClientWorld::addLight(Object *light, bool isChild)
{
    if (!isChild)
    {
        ms_lightList->addObject(light);
        light->addToWorld();
    }
    AlterScheduler::submitForAlter(*light);
}

void ClientWorld::removeLight(Object *light, bool isChild)
{
    if (!isChild)
    {
        ms_lightList->removeObject(light);
        light->removeFromWorld();
    }
    AlterScheduler::removeObject(*light);
}

Object *ClientWorld::getLight(int index) { return ms_lightList->getObject(index); }
const Object *ClientWorld::getConstLight(int index) { return ms_lightList->getObject(index); }

Object *ClientWorld::findObjectByName(const char *name, bool searchQueued)
{
    if (!ms_installed)
        return nullptr;
    for (int i = 0; i < World::getNumberOfObjects(WOL_Tangible); ++i)
    {
        const Object *const o = World::getConstObject(WOL_Tangible, i);
        if (o && o->getDebugName() && _stricmp(name, o->getDebugName()) == 0)
            return const_cast<Object *>(o);
    }
    if (searchQueued)
    {
        for (int i = 0; i < World::getNumberOfQueuedObjects(); ++i)
        {
            const Object *const o = World::getConstQueuedObject(i);
            if (o && o->getDebugName() && _stricmp(name, o->getDebugName()) == 0)
                return const_cast<Object *>(o);
        }
    }
    return nullptr;
}

// SphereTree::findInRange of the tangible tree
void ClientWorld::findObjectsInRange(const Vector &position_w, float range, ObjectVector &objectVector)
{
    ms_tangibleSphereTree.findInRange(position_w, range, objectVector);
}

namespace
{
    typedef std::map<Unicode::String, ClientObject *> NameObjectMap;

    unsigned lowerCase(unsigned c)   // the C locale tolower
    {
        return (c >= 'A' && c <= 'Z') ? c + 32 : c;
    }

    // the ClientObjects (or their children) whose localized name starts with `abbrev` (case insensitive); the nearest object wins among equal names
    void testObjectByAbbrev(const Vector &pos_w, const Unicode::String &abbrev, NameObjectMap &nameObjectMap, Object &obj)
    {
        using SphereTreeDetail::Fp;
        const Fp fp;
        ClientObject *const clientObject = obj.asClientObject();
        if (clientObject)
        {
            const Unicode::String &localName = clientObject->getLocalizedName();
            if (!localName.empty() && !abbrev.empty() && abbrev.size() <= localName.size())
            {
                bool matches = true;
                for (size_t i = 0; i < abbrev.size(); ++i)
                    if (lowerCase(localName[i]) != lowerCase(abbrev[i]))
                    {
                        matches = false;
                        break;
                    }
                if (matches)
                {
                    const std::pair<NameObjectMap::iterator, bool> inserted = nameObjectMap.insert(std::make_pair(localName, clientObject));
                    if (inserted.second)
                        return;
                    // something by this name is in the map already: keep the one that is closer
                    ClientObject *const other = inserted.first->second;
                    const Vector otherPosition = other->getTransform_o2w().getPosition_p();
                    const float odx = Fp::st(fp.sub(otherPosition.x, pos_w.x));
                    const float ody = Fp::st(fp.sub(otherPosition.y, pos_w.y));
                    const float odz = Fp::st(fp.sub(otherPosition.z, pos_w.z));
                    const double otherDistance = fp.add(fp.add(fp.mul(ody, ody), fp.mul(odz, odz)), fp.mul(odx, odx));
                    const Vector position = obj.getTransform_o2w().getPosition_p();
                    const double dx = fp.sub(position.x, pos_w.x), dy = fp.sub(position.y, pos_w.y), dz = fp.sub(position.z, pos_w.z);
                    const double distance = fp.add(fp.add(fp.mul(dz, dz), fp.mul(dy, dy)), fp.mul(dx, dx));
                    if (!(distance < otherDistance))   // the new object wins only when strictly closer (a NaN keeps the old)
                        return;
                    inserted.first->second = clientObject;
                    return;
                }
            }
        }
        for (int i = 0; i < obj.getNumberOfChildObjects(); ++i)
        {
            Object *const child = obj.getChildObject(i);
            if (child && child->isChildObject())
                testObjectByAbbrev(pos_w, abbrev, nameObjectMap, *child);
        }
    }

    // does the object lie within `rangeSquared` of the position (used by findObjectByLocalizedAbbrev)
    bool withinRange(const Object &object, const Vector &pos_w, float rangeSquared)
    {
        using SphereTreeDetail::Fp;
        const Fp fp;
        const Vector p = object.getTransform_o2w().getPosition_p();
        const double dx = fp.sub(p.x, pos_w.x), dy = fp.sub(p.y, pos_w.y), dz = fp.sub(p.z, pos_w.z);
        return fp.add(fp.add(fp.mul(dz, dz), fp.mul(dy, dy)), fp.mul(dx, dx)) < rangeSquared;
    }
}

Object *ClientWorld::findObjectByLocalizedAbbrev(const Vector &position_w, const Unicode::String &abbrev, float range, bool searchQueued)
{
    using SphereTreeDetail::Fp;
    if (!ms_installed)
        return nullptr;
    const Fp fp;
    NameObjectMap nameObjectMap;
    const float effectiveRange = (range > 0.0f) ? range : 1000000.0f;
    const float rangeSquared = Fp::st(fp.mul(effectiveRange, effectiveRange));

    for (int i = 0; i < World::getNumberOfObjects(WOL_Tangible); ++i)
    {
        Object *const o = World::getObject(WOL_Tangible, i);
        ClientObject *const co = o ? o->asClientObject() : nullptr;
        if (co && withinRange(*co, position_w, rangeSquared))
            testObjectByAbbrev(position_w, abbrev, nameObjectMap, *co);
    }
    if (searchQueued)
    {
        for (int i = 0; i < World::getNumberOfQueuedObjects(); ++i)
        {
            Object *const o = World::getQueuedObject(i);
            ClientObject *const co = o ? o->asClientObject() : nullptr;
            if (co && withinRange(*co, position_w, rangeSquared))
                testObjectByAbbrev(position_w, abbrev, nameObjectMap, *co);
        }
    }
    return nameObjectMap.empty() ? nullptr : nameObjectMap.begin()->second;
}

namespace
{
    void collectObjectsInCell(int objectListIndex, const CellProperty *cellProperty, ClientWorld::ObjectVector &objectVector)
    {
        for (int i = 0; i < World::getNumberOfObjects(objectListIndex); ++i)
        {
            Object *const o = World::getObject(objectListIndex, i);
            ClientObject *const co = o ? o->asClientObject() : nullptr;
            if (co && co->getParentCell() == cellProperty)
                objectVector.push_back(co);
        }
    }
}

void ClientWorld::getObjectsInCell(const CellProperty *cellProperty, ObjectVector &objectVector)
{
    collectObjectsInCell(WOL_Tangible, cellProperty, objectVector);
    collectObjectsInCell(WOL_TangibleNotTargetable, cellProperty, objectVector);
}

void ClientWorld::setCollideOverrideExcludeObject(const Object *overrideExcludeObject) { ms_overrideExcludeObject = overrideExcludeObject; }

int ClientWorld::getTangibleSphereTreeObjectCount() { return ms_tangibleSphereTree.getObjectCount(); }
int ClientWorld::getTangibleNotTargetableSphereTreeObjectCount() { return ms_tangibleNotTargetableSphereTree.getObjectCount(); }
int ClientWorld::getTangibleFloraSphereTreeObjectCount() { return ms_tangibleFloraSphereTree.getObjectCount(); }
bool ClientWorld::isLoggingEnabled() { return ms_logWorld; }
