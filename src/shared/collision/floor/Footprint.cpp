// Footprint.cpp -- see Footprint.h.  The structure follows the pre-CU client.
// x87 note: expressions between two float stores stay in x87 registers, where every fadd / fsub / fmul rounds to the precision control.
// In the retail client that is 24 bits: the footprints are updated inside CollisionWorld::update, which sets
// FloatingPointUnit::setPrecision to 24 bits around the colliders.  Those sequences go through X87::Rounder / X87::Ext
// (X87Precision.h; identity at 53 bits), in the original's order; single operations followed by a float store need no model.
#include "Footprint.h"

#include "CellProperty.h"
#include "CollisionUtils.h"
#include "ConfigSharedCollision.h"
#include "Fatal.h"
#include "Floor.h"
#include "FloorContactShape.h"
#include "FloorGeometry.h"
#include "FloorMesh.h"
#include "Object.h"
#include "SimpleExtent.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>

namespace
{
    typedef MultiListDataIterator<FloorContactShape> ContactIterator;
    typedef MultiListConstDataIterator<FloorContactShape> ConstContactIterator;

    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    // value - target| within epsilon (the comparisons are made on the float difference)
    bool epsilonEqual(float value, float target, float epsilon)
    {
        const float delta = f(d(value) - target);
        if (delta > epsilon)
            return false;
        if (delta < -epsilon)
            return false;
        return true;
    }

    FootprintExternals::Hooks s_hooks;
}

FootprintExternals::Hooks &FootprintExternals::hooks() { return s_hooks; }
void FootprintExternals::resetHooks() { s_hooks = Hooks(); }

// ---- construction -------------------------------------------------------------------------------------------------------------

Footprint::Footprint(const Vector &position, float radius, FootprintParent *parent, float swimHeight)
    : BaseClass(), m_parent(parent), m_cellObject(), m_position_p(Vector::zero), m_position_w(Vector::zero), m_radius(radius),
      m_floorList(this, 0), m_swimHeight(swimHeight), m_hasTerrainHeight(false), m_hasFloorHeight(false), m_hasGroundHeight(false),
      m_terrainHeight(0.0f), m_floorHeight(0.0f), m_groundHeight(0.0f), m_groundNormal(Vector::unitY), m_addToWorldTime(-1),
      m_addToWorldPos(Vector::zero), m_floating(false), m_floatingTime(20)
{
    setPosition(getObjectCell(), position);
    updateHeights();
}

Footprint::~Footprint()
{
    detach();
    m_parent = nullptr;
    m_cellObject = static_cast<Object *>(nullptr);
}

void Footprint::detach() { m_floorList.clear(); }

// ---- contacts -------------------------------------------------------------------------------------------------------------------

// contacts that lost their floor follow the footprint; if every contact is detached, try to reattach them all
void Footprint::reattachContacts()
{
    ContactIterator it;
    for (it = ContactIterator(getFloorList()); it; ++it)
    {
        FloorContactShape *contact = *it;
        if (!contact)
            continue;
        FloorLocator &loc = contact->m_contact;
        if (!loc.isAttached())
        {
            const Vector footPos = getPosition_p(loc.getCell());
            loc.setPosition_p(footPos);
        }
    }

    for (it = ContactIterator(getFloorList()); it; ++it)
    {
        FloorContactShape *contact = *it;
        if (!contact)
            continue;
        if (contact->m_contact.getId() != -1)
            return;
    }

    for (it = ContactIterator(getFloorList()); it; ++it)
    {
        FloorContactShape *contact = *it;
        if (!contact)
            continue;
        contact->m_contact.reattach();
    }
}

void Footprint::forceReattachContacts()
{
    for (ContactIterator it(getFloorList()); it; ++it)
    {
        FloorContactShape *contact = *it;
        if (!contact)
            continue;
        if (contact->m_contact.getId() == -1)
            contact->m_contact.reattach();
    }
}

void Footprint::snapContacts()
{
    for (ContactIterator it(getFloorList()); it; ++it)
        (*it)->m_contact.snapToFloor();
}

// remove every contact that has been detached from its surface.  World cell contacts of an object in the world stay while they
// are within 2 metres of the floor's bounding box; once an object is in a cell its attached world cell contacts go.
void Footprint::sweepContacts()
{
    ContactIterator it(getFloorList());
    const CellProperty *objectCell = getObjectCell();
    const CellProperty *worldCell = CellProperty::getWorldCellProperty();
    while (it)
    {
        FloorContactShape *contact = *it;
        MultiListNode *node = it.getNode();
        ++it;

        FloorLocator &loc = contact->m_contact;
        FloorLocator temp;
        const Floor *floor = loc.getFloor();
        if (loc.getId() != -1 && floor && !floor->dropTest(loc.getPosition_p(), loc.getId(), temp))
            loc.detach();

        if (!loc.isAttached())
        {
            const Floor *contactFloor = loc.getFloor();
            if (contactFloor && loc.getCell() == worldCell && objectCell == worldCell)
            {
                // the contact sticks around until it is more than 2 metres from the floor's bounding box
                const SimpleExtent *extent = static_cast<const SimpleExtent *>(contactFloor->getFloorMesh()->getExtent_l());
                const AxialBox box = extent->getShape().getAxialBox();
                if (FloorGeometry::Distance3d::Distance2PointABox(loc.getPosition_l(), box) < 4.0)
                    continue;
            }
            getFloorList().erase(node);
        }
        else
        {
            if (objectCell != worldCell && loc.getCell() == worldCell)
                getFloorList().erase(node);
        }
    }
}

Object *Footprint::getOwner() const { return &m_parent->getOwner(); }

// a contact point on a floor, linked to the floor's footprint list
void Footprint::addContact(const FloorLocator &loc)
{
    FloorContactShape *contact = new FloorContactShape();
    contact->m_contact = loc;
    contact->m_contact.setRadius(getRadius());

    Floor *floor = const_cast<Floor *>(loc.getFloor());
    getFloorList().connectTo(floor->getFootList(), contact);
}

// move the footprint over its first contact point
bool Footprint::syncToContacts()
{
    if (!getFloorList().isEmpty())
    {
        FloorContactShape *contact = static_cast<FloorContactShape *>(getFloorList().getHead()->getData());
        const Vector point = contact->m_contact.getPosition_p(getCell());
        Vector foot = getPosition_p();
        foot.x = point.x;
        foot.z = point.z;
        setPosition_p(foot);
    }
    updateHeights();
    return true;
}

bool Footprint::isOnSolidFloor() const
{
    for (ConstContactIterator it(getFloorList()); it; ++it)
    {
        const FloorContactShape *contact = *it;
        if (!contact)
            continue;
        if (contact->m_contact.isFallthrough())
            continue;
        if (contact->m_contact.isAttached())
            return true;
    }
    return false;
}

// the footprint is out of sync with its object when the X-Z coordinates differ by more than a hair
bool Footprint::isObjectInSync() const
{
    const Vector objectPos = getObjectPosition_p();
    const Vector footPos = getPosition_p(getObjectCell());
    if (!epsilonEqual(objectPos.x, footPos.x, 0.00001f))
        return false;
    if (!epsilonEqual(objectPos.z, footPos.z, 0.00001f))
        return false;
    return true;
}

void Footprint::setSwimHeight(float swimHeight) { m_swimHeight = swimHeight; }

// ---- positions ----------------------------------------------------------------------------------------------------------------

// a footprint whose cell object has been deleted falls back to the world cell
const Vector &Footprint::getPosition_p() const
{
    if (m_cellObject.getPointer() == nullptr)
    {
        Warning("Footprint::getPosition_p - Footprint's parent cell has disappeared");
        Footprint *self = const_cast<Footprint *>(this);
        self->m_position_p = self->m_position_w;
        self->m_cellObject = &CellProperty::getWorldCellProperty()->getOwner();
    }
    return m_position_p;
}

Vector Footprint::getPosition_p(const CellProperty *relativeCell) const
{
    const Vector &position = getPosition_p();
    return CollisionUtils::transformToCell(getCell(), position, relativeCell);
}

void Footprint::setPosition_p(const Vector &position_p)
{
    m_position_p = position_p;
    m_position_w = CollisionUtils::transformToWorld(getCell(), position_p);
}

void Footprint::setPosition_w(const Vector &position_w)
{
    m_position_p = CollisionUtils::transformFromWorld(position_w, getCell());
    m_position_w = position_w;
}

CellProperty *Footprint::getCell()
{
    if (m_cellObject.getPointer())
        return m_cellObject->getCellProperty();
    return CellProperty::getWorldCellProperty();
}

const CellProperty *Footprint::getCell() const
{
    if (m_cellObject.getPointer())
        return m_cellObject->getCellProperty();
    return CellProperty::getWorldCellProperty();
}

// the cell (a null cell is the world cell) and the position in its space
void Footprint::setPosition(CellProperty *cell, const Vector &position)
{
    if (cell == nullptr)
        cell = CellProperty::getWorldCellProperty();
    m_cellObject = &cell->getOwner();
    m_position_p = position;
    m_position_w = CollisionUtils::transformToWorld(cell, position);
}

// ---- moving -----------------------------------------------------------------------------------------------------------------------

// teleport the footprint (and its object) to a different point on the same floor
bool Footprint::teleport(const FloorLocator &loc)
{
    detach();
    addContact(loc);
    syncToContacts();
    setObjectPosition_p(getPosition_p());
    m_parent->setIdle(false);
    return true;
}

bool Footprint::isAttached() const
{
    for (ConstContactIterator it(getFloorList()); it; ++it)
    {
        const FloorContactShape *contact = *it;
        if (!contact)
            continue;
        if (contact->m_contact.isAttached())
            return true;
    }
    return false;
}

// force attach of the footprint to the floor of the cell its object is in, and to the cell the move crosses into
void Footprint::updatePreResolve(float time)
{
    CellProperty *objectCell = getObjectCell();
    const Vector newPosition_p = getPosition_p(objectCell);
    setPosition(objectCell, newPosition_p);
    attachTo(static_cast<const Floor *>(objectCell->getFloor()), false);

    // if we are crossing a portal, make sure we attach to the floor on the other side of it
    float t = 0.0f;
    CellProperty *crossedCell = getCell()->getDestinationCell(getPosition_p(), getObjectPosition_p(), t, true);
    if (crossedCell)
        attachTo(static_cast<const Floor *>(crossedCell->getFloor()), false);

    // shove the object away from any walls it is embedded in (client only)
    if (!m_parent->isServerSide() && ConfigSharedCollision::getShoveEnabled())
    {
        if (!testClear())
            shoveAway(time);
    }
}

bool Footprint::testClear() const
{
    for (ConstContactIterator it(getFloorList()); it; ++it)
    {
        const FloorContactShape *contact = *it;
        if (!contact)
            continue;
        const FloorLocator &loc = contact->m_contact;
        if (!loc.isAttached())
            continue;
        const FloorMesh *mesh = loc.getFloorMesh();
        if (!mesh)
            continue;
        if (!mesh->testClear(loc))
            return false;
    }
    return true;
}

// push the object away from the walls its contacts are too close to
void Footprint::shoveAway(float)
{
    Vector scootAccum = Vector::zero;
    const Vector negY(-0.0f, -1.0f, -0.0f);

    for (ConstContactIterator it(getFloorList()); it; ++it)
    {
        const FloorContactShape *contact = *it;
        if (!contact)
            continue;
        const FloorLocator &loc = contact->m_contact;
        if (!loc.isAttached())
            continue;
        const Floor *floor = loc.getFloor();
        if (!floor)
            continue;
        const FloorMesh *mesh = floor->getFloorMesh();
        if (!mesh)
            continue;

        int closeTriId = -1;
        int closeEdgeId = -1;
        float dist = 0.0f;
        if (mesh->getClosestCollidableEdge(loc, closeTriId, closeEdgeId, dist))
        {
            // radius - dist is stored with `fst`; the register value is compared with 0
            const X87::Rounder q;
            const X87::Ext scootRegister = q.e(getRadius()) - dist;
            if (scootRegister > 0.0)
            {
                const float scootDist = scootRegister.toFloat();
                const Vector edge = FloorGeometry::triEdgeDir(mesh->getTriangle(closeTriId), closeEdgeId);
                // (-Y) x edge, each component's products and difference in registers
                Vector normal_l((q.e(negY.z) * edge.y - q.e(negY.y) * edge.z).toFloat(), (q.e(negY.x) * edge.z - q.e(negY.z) * edge.x).toFloat(),
                                (q.e(negY.y) * edge.x - q.e(negY.x) * edge.y).toFloat());
                if (normal_l.normalize())
                {
                    // the x and y products stay in registers, the z product is stored as a float first
                    const Vector normal_p = floor->rotate_l2p(normal_l);
                    const X87::Ext scootX = q.e(normal_p.x) * scootDist;
                    const X87::Ext scootY = q.e(normal_p.y) * scootDist;
                    const float scootZ = (q.e(normal_p.z) * scootDist).toFloat();
                    scootAccum.x = (scootX + scootAccum.x).toFloat();
                    scootAccum.y = (q.e(scootAccum.y) + scootY).toFloat();
                    scootAccum.z = f(d(scootAccum.z) + scootZ);
                }
            }
        }
    }

    if (scootAccum.x != Vector::zero.x || scootAccum.y != Vector::zero.y || scootAccum.z != Vector::zero.z)
    {
        Vector objectPos_p = getObjectPosition_p();
        // the float constant 1.05f; the x and y products stay in registers, the z product is stored
        const X87::Rounder q;
        const double k = d(1.05f);
        const X87::Ext scaledX = q.e(scootAccum.x) * k;
        const X87::Ext scaledY = q.e(scootAccum.y) * k;
        scootAccum.z = f(d(scootAccum.z) * k);
        objectPos_p.x = (q.e(objectPos_p.x) + scaledX).toFloat();
        objectPos_p.y = (q.e(objectPos_p.y) + scaledY).toFloat();
        objectPos_p.z = f(d(objectPos_p.z) + d(scootAccum.z));
        setObjectPosition_p(objectPos_p);
    }
}

void Footprint::updatePostResolve(float)
{
    const Vector objectPosition = getObjectPosition_p();
    setPosition(getObjectCell(), objectPosition);
    reattachContacts();
    sweepContacts();
    updateHeights();
    updateOffsets();
}

const FloorLocator *Footprint::getAnyContact() const
{
    for (ConstContactIterator it(getFloorList()); it; ++it)
    {
        const FloorContactShape *contact = *it;
        if (!contact)
            continue;
        if (contact->m_contact.isAttached())
            return &contact->m_contact;
    }
    return nullptr;
}

// the attached solid contact with the highest position
const FloorLocator *Footprint::getSolidContact() const
{
    const FloorLocator *best = nullptr;
    float maxHeight = -FLT_MAX;
    for (ConstContactIterator it(getFloorList()); it; ++it)
    {
        const FloorContactShape *contact = *it;
        if (!contact)
            continue;
        if (contact->m_contact.isFallthrough())
            continue;
        if (!contact->m_contact.isAttached())
            continue;
        const Vector contactPos = contact->m_contact.getPosition_p();
        if (maxHeight < contactPos.y)
        {
            maxHeight = contactPos.y;
            best = &contact->m_contact;
        }
    }
    return best;
}

bool Footprint::snapToCellFloor()
{
    Floor *floor = static_cast<Floor *>(getCell()->getFloor());
    if (floor)
    {
        const Vector objectPos = getObjectPosition_p();
        FloorLocator closestLoc = FloorLocator::getInvalid();
        if (floor->findClosestLocation(objectPos, closestLoc))
            return teleport(closestLoc);
    }
    return false;
}

bool Footprint::isAttachedTo(const Floor *floor) const
{
    if (floor == nullptr)
        return false;
    return getFloorList().find(floor->getFootList()) != nullptr;
}

// ---- heights ------------------------------------------------------------------------------------------------------------------------

bool Footprint::updateHeights()
{
    float logicalTerrainHeight = -FLT_MAX;
    Vector terrainNormal = Vector::unitY;

    const FootprintExternals::Hooks &hooks = FootprintExternals::hooks();
    const bool hasTerrain = hooks.hasTerrain && hooks.hasTerrain();
    if (isInCell() || !hasTerrain)
    {
        m_hasTerrainHeight = false;
        m_terrainHeight = -FLT_MAX;
    }
    else
    {
        // getLogicalHeight with the world position, the swim height, the logical height, this + 0x48 (the real height) and the normal
        m_hasTerrainHeight = hooks.getLogicalHeight ? hooks.getLogicalHeight(getPosition_w(), m_swimHeight, logicalTerrainHeight, m_terrainHeight, terrainNormal) : false;
    }

    m_hasFloorHeight = false;
    m_floorHeight = -FLT_MAX;
    Vector floorNormal = Vector::unitY;

    for (ContactIterator it(getFloorList()); it; ++it)
    {
        FloorContactShape *contact = *it;
        if (!contact)
            continue;
        FloorLocator &loc = contact->m_contact;
        if (!loc.isAttached())
            continue;
        if (loc.isFallthrough())
            continue;
        const Vector localContact = loc.getPosition_p(getCell());
        if (m_floorHeight < localContact.y)
        {
            m_floorHeight = localContact.y;
            floorNormal = loc.getSurfaceNormal_p();
            m_hasFloorHeight = true;
        }
    }

    if (!m_hasFloorHeight && !m_hasTerrainHeight)
    {
        m_hasGroundHeight = false;
        m_groundHeight = getObjectPosition_p().y;
        m_groundNormal = Vector::unitY;
        snapToGround();
        return m_hasGroundHeight;
    }

    m_hasGroundHeight = true;
    if (m_floorHeight <= logicalTerrainHeight)
    {
        m_groundHeight = logicalTerrainHeight;
        m_groundNormal = terrainNormal;
    }
    else
    {
        m_groundHeight = m_floorHeight;
        m_groundNormal = floorNormal;
    }
    snapToGround();
    return m_hasGroundHeight;
}

void Footprint::snapToGround()
{
    Vector position = getPosition_p();
    position.y = m_groundHeight;
    setPosition_p(position);
}

// ---- snapping -----------------------------------------------------------------------------------------------------------------------

// drop the contacts and move the footprint under the object
bool Footprint::snapToObject()
{
    const Vector lastPosition = getObjectPosition_p();
    CellProperty *lastCell = getObjectCell();
    detach();
    setPosition(lastCell, lastPosition);
    updateHeights();
    m_parent->storePosition();
    return true;
}

bool Footprint::snapObjectToTerrain()
{
    if (!isOnSolidFloor() && !isInCell())
    {
        const Vector position = getObjectPosition_p();
        float newLogicalHeight = 0.0f;
        float newRealHeight = 0.0f;
        const FootprintExternals::Hooks &hooks = FootprintExternals::hooks();
        if (hooks.getLogicalHeightSimple && hooks.getLogicalHeightSimple(position, m_swimHeight, newLogicalHeight, newRealHeight))
        {
            if (newLogicalHeight != position.y)
            {
                setObjectPosition_p(position);
                return true;
            }
        }
    }
    return false;
}

bool Footprint::snapObjectToGround()
{
    if (m_hasGroundHeight)
    {
        Vector newPosition = getObjectPosition_p();
        newPosition.y = m_groundHeight;
        setObjectPosition_p(newPosition);
    }
    return true;
}

// every contact snaps to its floor and remembers how far the object is above it
void Footprint::updateOffsets()
{
    for (ContactIterator it(getFloorList()); it; ++it)
    {
        FloorLocator &contact = (*it)->m_contact;
        contact.snapToFloor();
        const Vector contactPosition = contact.getPosition_p();
        const Vector objectPosition = getObjectPosition_p(contact.getCell());
        contact.setOffset(f(d(objectPosition.y) - contactPosition.y));
    }
}

bool Footprint::attachTo(const Floor *floor, bool fromObject)
{
    if (floor == nullptr)
        return false;
    if (isAttachedTo(floor))
        return false;

    Vector localPosition;
    if (fromObject)
        localPosition = getObjectPosition_p(floor->getCell());
    else
        localPosition = getPosition_p(floor->getCell());
    const Vector floorPosition = floor->transform_p2l(localPosition);

    const FloorLocator newContact(floor, floorPosition, -1, 0.0f, getRadius());
    addContact(newContact);
    return true;
}

bool Footprint::isInCell() const { return getCell() != CellProperty::getWorldCellProperty(); }

// ---- the object -----------------------------------------------------------------------------------------------------------------------

Vector Footprint::getObjectPosition_p() const { return getOwner()->getPosition_p(); }

Vector Footprint::getObjectPosition_p(const CellProperty *relativeCell) const
{
    return CollisionUtils::transformToCell(getObjectCell(), getObjectPosition_p(), relativeCell);
}

// nothing happens when the position does not change
void Footprint::setObjectPosition_p(const Vector &position_p)
{
    const Vector current = getObjectPosition_p();
    if (current.x == position_p.x && current.y == position_p.y && current.z == position_p.z)
        return;
    getOwner()->setPosition_p(position_p);
}

CellProperty *Footprint::getObjectCell() const { return getOwner()->getParentCell(); }

// move up / down the floors of a cell (elevators); returns how many floors were passed and the new object transform
int Footprint::elevatorMove(int nFloors, Transform &outTransform)
{
    if (!isInCell())
        return 0;

    const bool down = nFloors < 0;
    const int absDist = down ? -nFloors : nFloors;

    // the contact that is on the cell's floor
    const FloorContactShape *cellContact = nullptr;
    for (ConstContactIterator it(getFloorList()); it; ++it)
    {
        const FloorContactShape *contact = *it;
        if (!contact)
            continue;
        if (!contact->m_contact.isAttached())
            continue;
        const Floor *floor = contact->m_contact.getFloor();
        if (floor && floor->isCellFloor())
        {
            cellContact = contact;
            break;
        }
    }
    if (cellContact == nullptr)
        return 0;

    const Floor *floor = cellContact->m_contact.getFloor();
    if (!floor)
        return 0;

    int moved = 0;
    FloorLocator contactPoint = cellContact->m_contact;
    for (; moved < absDist; ++moved)
    {
        FloorLocator nextUp = FloorLocator::getInvalid();
        FloorLocator nextDown = FloorLocator::getInvalid();
        floor->findElevatorNeighbors(contactPoint, nextUp, nextDown);
        if (down && nextDown.isAttached())
            contactPoint = nextDown;
        else if (!down && nextUp.isAttached())
            contactPoint = nextUp;
        else
            break;
    }

    if (moved == 0)
        return 0;

    outTransform = getOwner()->getTransform_o2p();
    const Vector contactPosition = contactPoint.getPosition_p();
    outTransform.setPosition_p(Vector(contactPosition.x, f(d(contactPosition.y) + d(0.01f))   /* float constant */, contactPosition.z));
    return moved;
}

// ---- radius -----------------------------------------------------------------------------------------------------------------------------

// remote objects on the client and AIs on the server are tiny, players are half a metre, otherwise the stored radius
float Footprint::getRadius() const
{
    if (m_parent && !m_parent->isServerSide() && !m_parent->isPlayer())
        return 0.05f;
    if (m_parent && m_parent->isServerSide() && !m_parent->isPlayerControlled())
        return 0.05f;
    if (m_parent && (m_parent->isPlayer() || m_parent->isPlayerControlled()))
    {
        if (!ConfigSharedCollision::getEnableMountRadii() || !m_parent->isMount())
            return 0.5f;
    }
    return m_radius;
}

void Footprint::updateContactRadii()
{
    const float radius = getRadius();
    for (ContactIterator it(getFloorList()); it; ++it)
    {
        FloorContactShape *contact = *it;
        if (contact)
            contact->m_contact.setRadius(radius);
    }
}
