// BarrierObject.cpp -- see BarrierObject.h.
// x87 note: the original runs under PC_53 (here); the 0.05 margin is the float constant.
#include "BarrierObject.h"

#include "Appearance.h"
#include "CellProperty.h"
#include "Colors.h"
#include "Containment3d.h"
#include "DoorObject.h"
#include "Extent.h"
#include "FloorGeometry.h"
#include "Portal.h"
#include "SimpleExtent.h"

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    const VectorArgb kBarrierColor(0.85f, 0.3f, 0.02f, 0.01f);   // set by the static initialiser

    // Collision3d::MovePolyOnto(verts, point)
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
}

// ---- NeighborObject ---------------------------------------------------------------------------------------------------------------------

NeighborObject::NeighborObject() : Object(), m_neighbor(nullptr) {}

NeighborObject::~NeighborObject() {}

void NeighborObject::setNeighbor(NeighborObject *neighbor) { m_neighbor = neighbor; }

bool NeighborObject::shouldRender() const { return true; }

// ---- BarrierCollisionProperty ---------------------------------------------------------------------------------------------------------

BarrierCollisionProperty::BarrierCollisionProperty(Object &owner) : CollisionProperty(owner) {}
BarrierCollisionProperty::~BarrierCollisionProperty() {}

// only a player coming from the barrier's cell is stopped, and only by an active barrier
bool BarrierCollisionProperty::canCollideWith(CollisionProperty const *otherCollision) const
{
    if (otherCollision)
    {
        const BarrierObject *barrier = static_cast<const BarrierObject *>(&Property::getOwner());
        if (barrier)
        {
            if (barrier->getParentCell() == otherCollision->getLastCell() && otherCollision->isPlayer())
                return barrier->isActive();
        }
    }
    return false;
}

// an active barrier blocks every interaction except seeing (which is blocked while the door is closed); an inactive one blocks while the door is closed
bool BarrierCollisionProperty::blocksInteraction(unsigned interactionMask) const
{
    const BarrierObject *barrier = static_cast<const BarrierObject *>(&Property::getOwner());
    const bool barrierActive = barrier && barrier->isActive();
    const bool doorClosed = barrier && barrier->getDoor() && barrier->getDoor()->isClosed();
    if (barrierActive && interactionMask != 1)
        return true;
    return doorClosed;
}

bool BarrierCollisionProperty::blocksMovement(unsigned materialMask) const
{
    const BarrierObject *barrier = static_cast<const BarrierObject *>(&Property::getOwner());
    if (barrier && barrier->isActive())
        return CollisionProperty::blocksMovement(materialMask);
    return false;
}

// ---- BarrierObject ----------------------------------------------------------------------------------------------------------------------

BarrierObject::BarrierObject(const DoorObject *door, bool needsAppearance) : NeighborObject(), m_door(door)
{
    setDebugName("Barrier object");
    CollisionProperty *collision = new BarrierCollisionProperty(*this);
    addProperty(*collision);
    createCollisionExtent();
    if (needsAppearance)
        createAppearance();
}

BarrierObject::~BarrierObject() {}

// the portal's box grown by five centimeters all around
void BarrierObject::createCollisionExtent()
{
    CollisionProperty *collision = getCollisionProperty();
    if (collision)
    {
        AxialBox box = m_door->getPortal()->getLocalBox();   // door vtable slot 28 (const getPortal), Portal::getLocalBox
        const float margin = 0.05f;
        const Vector maximum = box.getMax();
        const Vector minimum = box.getMin();
        box.setMax(Vector(f(d(maximum.x) + margin), f(d(maximum.y) + margin), f(d(maximum.z) + margin)));
        box.setMin(Vector(f(d(minimum.x) - margin), f(d(minimum.y) - margin), f(d(minimum.z) - margin)));
        collision->attachSourceExtent(new SimpleExtent(MultiShape(box)));
    }
}

// the portal polygon moved onto the origin so that it lines up with the door's hardpoint
void BarrierObject::createAppearance()
{
    std::vector<Vector> verts;
    m_door->getPortal()->getLocalVerts(verts);
    movePolyOnto(verts, Vector::zero);
    Appearance *appearance = CellProperty::createPortalBarrier(verts, kBarrierColor);
    if (appearance)
    {
        setAppearance(appearance);
        // without an extent the barrier would not be rendered
        Extent *extent = new Extent(Containment3d::EncloseSphere(verts));
        extent->incrementReference();
        appearance->setExtent(extent);
    }
}

// drawn while the door is open and nobody may pass
bool BarrierObject::shouldRender() const
{
    if (m_door && m_door->getDoorHelper().isOpen() && !m_door->isPassageAllowed())
        return true;
    return false;
}

// a barrier is active while passage through its door is not allowed
bool BarrierObject::isActive() const
{
    if (m_door && !m_door->isPassageAllowed())
        return true;
    return false;
}
