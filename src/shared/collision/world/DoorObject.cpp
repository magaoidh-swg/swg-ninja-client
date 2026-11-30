// DoorObject.cpp -- see DoorObject.h.
// x87 note: the original runs under PC_53 (here); expressions between two float stores are formed in extended precision (double), stored through f().
#include "DoorObject.h"

#include "AlterResult.h"
#include "AlterScheduler.h"
#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "BarrierObject.h"
#include "CellProperty.h"
#include "CollisionWorldExternals.h"
#include "Containment3d.h"
#include "CrcStrings.h"
#include "Extent.h"
#include "FloorGeometry.h"
#include "Portal.h"
#include "SetupSharedCollision.h"
#include "SimpleExtent.h"
#include "Colors.h"
#include "MathCommon.h"

#include <algorithm>
#include <cmath>

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    // pi is SharedMath::PI (the client reads its own copy of the float at)

    // Portal::isPassageAllowed: the portal can be passed, is not disabled and the cell behind it (the neighbor's parent cell) may be entered
    bool portalIsPassageAllowed(const Portal *portal)
    {
        if (portal->isPassable() && !portal->isDisabled())
            return portal->getNeighbor()->getParentCell()->getAccessAllowed();
        return false;
    }

    // Collision3d::MovePolyOnto(verts, point): the polygon moved so that its closest point to `point` lies at the origin
    void movePolyOnto(std::vector<Vector> &verts, const Vector &point)
    {
        const Vector closest = FloorGeometry::Distance3d::ClosestPointPoly(point, verts);
        for (size_t i = 0; i < verts.size(); ++i)
        {
            verts[i].x = f(d(verts[i].x) - closest.x);
            verts[i].y = f(d(verts[i].y) - closest.y);
            verts[i].z = f(d(verts[i].z) - closest.z);
        }
    }

    const VectorArgb kForceFieldColor(0.6f, 0.5f, 0.5f, 1.0f);   // set by the static initialiser

    // the PlayEffectHook of SetupSharedCollision: the client's is ClientEffectManager::playClientEffect: effect name, object, hardpoint; the result
    // (played or not) is not looked at
    typedef bool (*PlayEffectHook)(const CrcString &effectName, Object *object, const CrcLowerString &hardpoint);
}

// ---- DoorCollisionProperty -------------------------------------------------------------------------------------------------------------

DoorCollisionProperty::DoorCollisionProperty(Object &owner) : CollisionProperty(owner) {}
DoorCollisionProperty::~DoorCollisionProperty() {}

bool DoorCollisionProperty::canCollideWith(CollisionProperty const *) const { return true; }
bool DoorCollisionProperty::blocksInteraction(unsigned) const { return false; }
bool DoorCollisionProperty::blocksMovement(unsigned) const { return false; }

// a hit by a collider is the door's business
void DoorCollisionProperty::hitBy(CollisionProperty *dynamicCollider)
{
    static_cast<DoorObject &>(Property::getOwner()).hitBy(dynamicCollider);
}

// ---- DoorObject ------------------------------------------------------------------------------------------------------------------------------

DoorObject::DoorObject(const DoorInfo &info, Portal *portal)
    : Object(), m_doorHelper(info), m_doorHelper2(info), m_delta(info.delta), m_portal(portal), m_neighbor(nullptr), m_spring(info.spring),
      m_smoothness(info.smoothness), m_draw(true), m_barrier(nullptr), m_oldDoorPos(Vector::maxXYZ), m_isForceField(false), m_alwaysOpen(info.alwaysOpen),
      m_triggerRadiusSquared(f(((d(info.triggerRadius) * 1.5) * d(info.triggerRadius)) * 1.5)), m_hitByObjects()
{
    m_drawnDoor[0] = nullptr;
    m_drawnDoor[1] = nullptr;
    m_effects[0] = info.openBeginEffect;
    m_effects[1] = info.openEndEffect;
    m_effects[2] = info.closeBeginEffect;
    m_effects[3] = info.closeEndEffect;
    setDebugName("Door object");
    createAppearance(info);
    createTrigger(info);
    createBarrier(info);
}

// the watchers are destroyed with the vector
DoorObject::~DoorObject() {}

// the delta scaled by the eased open fraction
Vector DoorObject::getCurrentPos() const
{
    const double t = tween(m_doorHelper.getPos());
    return Vector(f(t * m_delta.x), f(t * m_delta.y), f(t * m_delta.z));
}

// the open fraction eased by the spring and smoothness
float DoorObject::tween(float t) const
{
    const double eased = std::pow(static_cast<double>(t), 1.0 / d(m_spring));   // pow(t, 1 / spring)
    const double smooth = ((1.0 - std::cos(static_cast<double>(SharedMath::PI) * eased)) * 0.5) * m_smoothness;
    return f((1.0 - d(m_smoothness)) * eased + smooth);
}

void DoorObject::createAppearance(const DoorInfo &info)
{
    if (info.frameAppearance && !info.frameAppearance->empty())
        setAppearance(AppearanceTemplateList::createAppearance(info.frameAppearance->c_str()));

    m_drawnDoor[0] = new Object;
    m_drawnDoor[0]->attachToObject_p(this, true);

    if (!info.forceField)
    {
        if (info.doorAppearance && !info.doorAppearance->empty())
            m_drawnDoor[0]->setAppearance(AppearanceTemplateList::createAppearance(info.doorAppearance->c_str()));
        if (info.doorAppearance2 && !info.doorAppearance2->empty())
        {
            m_drawnDoor[1] = new Object;
            m_drawnDoor[1]->attachToObject_p(this, true);
            m_drawnDoor[1]->setAppearance(AppearanceTemplateList::createAppearance(info.doorAppearance2->c_str()));
            if (info.doorFlip2)
                m_drawnDoor[1]->yaw_o(SharedMath::PI);   // the second leaf faces the other way
        }
    }
    else
    {
        m_isForceField = true;
        std::vector<Vector> verts;
        getPortal()->getLocalVerts(verts);
        movePolyOnto(verts, Vector::zero);
        Appearance *appearance = CellProperty::createForceField(verts, kForceFieldColor);
        if (appearance)
        {
            m_drawnDoor[0]->setAppearance(appearance);
            Extent *extent = new Extent(Containment3d::EncloseSphere(verts));
            extent->incrementReference();
            appearance->setExtent(extent);
        }
    }
}

// a sphere of the trigger radius one meter above the door's origin
void DoorObject::createTrigger(const DoorInfo &info)
{
    CollisionProperty *collision = new DoorCollisionProperty(*this);
    const float radius = info.triggerRadius;
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    collision->attachSourceExtent(new SimpleExtent(MultiShape(Sphere(Vector(0.0f, 1.0f, 0.0f), radius))));
    addProperty(*collision);
}

// the barrier gets an appearance unless the door is a force field
void DoorObject::createBarrier(const DoorInfo &info) { m_barrier = new BarrierObject(this, !info.forceField); }

// the neighbor's helper decides the barrier of the other side
void DoorObject::setNeighbor(DoorObject *neighbor)
{
    m_neighbor = neighbor;
    if (m_barrier)
        m_barrier->setNeighbor(neighbor ? neighbor->m_barrier : nullptr);
}

bool DoorObject::isPassageAllowed() const
{
    if (!m_portal)
        return false;
    return portalIsPassageAllowed(m_portal);
}

bool DoorObject::isAllPassageAllowed() const
{
    if (!isPassageAllowed())
        return false;
    if (m_neighbor && !m_neighbor->isPassageAllowed())
        return false;
    return true;
}

int DoorObject::getNumberOfDrawnDoors() const
{
    int count = 0;
    while (count < 2 && m_drawnDoor[count])
        ++count;
    return count;
}

void DoorObject::scheduleForAlter()
{
    if (getAttachedTo())
        getAttachedTo()->scheduleForAlter();
}

// remember (up to 25) objects that are close to the door
void DoorObject::trackHitByObject(const Object &hitByObject)
{
    if (m_hitByObjects.size() < 25)
    {
        bool found = false;
        for (size_t i = 0; i < m_hitByObjects.size(); ++i)
            if (m_hitByObjects[i].getPointer() == &hitByObject)
            {
                found = true;
                break;
            }
        if (!found)
            m_hitByObjects.push_back(ConstWatcher<Object>(&hitByObject));
    }
}

// drop the objects that were deleted or moved out of the trigger range
void DoorObject::maintainHitByObjectVector()
{
    if (m_hitByObjects.empty())
        return;
    const Transform &o2w = getTransform_o2w();
    const float x = o2w.matrix[0][3];
    const float y = o2w.matrix[1][3];
    const float z = o2w.matrix[2][3];
    for (size_t i = 0; i < m_hitByObjects.size();)
    {
        const Object *object = m_hitByObjects[i].getPointer();
        bool keep = false;
        if (object)
        {
            const Transform &other = object->getTransform_o2w();
            const double dx = d(x) - other.matrix[0][3];
            const double dy = d(y) - other.matrix[1][3];
            const double dz = d(z) - other.matrix[2][3];
            keep = ((dx * dx + dy * dy) + dz * dz) <= static_cast<double>(m_triggerRadiusSquared);
        }
        if (keep)
            ++i;
        else
            m_hitByObjects.erase(m_hitByObjects.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

// something collided with the trigger: when it comes from either side of the door the door starts to open (or the barrier side helper does for
// a player that may not pass)
void DoorObject::hitBy(const CollisionProperty *collision)
{
    if (!collision)
        return;
    const CellProperty *thisCell = getParentCell();
    const CellProperty *neighborCell = thisCell;
    if (m_neighbor)
        neighborCell = m_neighbor->getParentCell();
    const CellProperty *colliderCell = collision->getCell();
    const CellProperty *colliderLastCell = collision->getLastCell();
    if (colliderCell == thisCell || colliderLastCell == thisCell || colliderCell == neighborCell || colliderLastCell == neighborCell)
    {
        scheduleForAlter();
        const bool mayPass = !collision->isPlayer() || isPassageAllowed();
        trackHitByObject(collision->getOwner());
        if (mayPass)
        {
            if (isPassageAllowed())
                m_doorHelper.hit();
            if (m_neighbor && m_neighbor->isPassageAllowed())
                m_neighbor->m_doorHelper.hit();
        }
        else
        {
            m_doorHelper2.hit();
            if (m_neighbor)
                m_neighbor->m_doorHelper2.hit();
        }
    }
}

float DoorObject::alter(float)
{
    const float elapsed = AlterScheduler::getTimeSinceLastFrame();
    m_doorHelper.update();
    m_doorHelper.alter(elapsed);
    m_doorHelper2.update();
    m_doorHelper2.alter(elapsed);
    const float position = m_doorHelper.getPos();

    if (m_portal)
    {
        if (m_alwaysOpen)
            m_portal->setClosed(false);
        else if (!m_isForceField)
            m_portal->setClosed(position <= 0.0f);
    }

    // the sound / particle effect of the door event
    PlayEffectHook playEffect = reinterpret_cast<PlayEffectHook>(SetupSharedCollision::getPlayEffectHook());
    const int event = static_cast<int>(m_doorHelper.getEvent());
    if (event != -1 && playEffect && m_drawnDoor[0] && m_drawnDoor[0]->getAppearance() && m_effects[event] && !m_effects[event]->empty())
    {
        const PersistentCrcString effectName(m_effects[event]->c_str(), true);
        (*playEffect)(effectName, m_drawnDoor[0], CrcLowerString::getEmpty());
    }

    if (!m_isForceField && m_drawnDoor[0])
    {
        const Vector newPosition = getCurrentPos();
        if (m_oldDoorPos.x != newPosition.x || m_oldDoorPos.y != newPosition.y || m_oldDoorPos.z != newPosition.z)
        {
            m_drawnDoor[0]->setPosition_p(newPosition);
            m_oldDoorPos = newPosition;
            if (m_drawnDoor[1])
                m_drawnDoor[1]->setPosition_p(Vector(-newPosition.x, -newPosition.y, -newPosition.z));
        }
    }

    m_draw = true;
    const float open0 = tween(m_doorHelper.getPos());
    const float open1 = tween(m_doorHelper2.getPos());
    CollisionWorldExternals::Hooks &hooks = CollisionWorldExternals::hooks();
    if (getAppearance())
        hooks.appearanceSetTweakParameters(getAppearance(), open0, open1);
    if (m_drawnDoor[0] && m_drawnDoor[0]->getAppearance())
        hooks.appearanceSetTweakParameters(m_drawnDoor[0]->getAppearance(), open0, open1);
    if (m_drawnDoor[1] && m_drawnDoor[1]->getAppearance())
        hooks.appearanceSetTweakParameters(m_drawnDoor[1]->getAppearance(), open0, open1);
    if (m_barrier && m_barrier->getAppearance())
        hooks.appearanceSetTweakParameters(m_barrier->getAppearance(), open0, open1);

    maintainHitByObjectVector();
    if (!m_hitByObjects.empty())
    {
        if (isPassageAllowed())
            m_doorHelper.hit();
        if (m_neighbor && m_neighbor->isPassageAllowed())
            m_neighbor->m_doorHelper.hit();
    }

    float result = (m_hitByObjects.empty() && m_doorHelper.isClosed()) ? AlterResult::cms_keepNoAlter : 0.0f;
    AlterResult::incorporateAlterResult(result, Object::alter(elapsed));
    return result;
}
