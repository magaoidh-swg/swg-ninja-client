// FloorLocator.cpp -- see FloorLocator.h.
#include "FloorLocator.h"

#include "Fatal.h"
#include "CellProperty.h"
#include "CollisionUtils.h"
#include "Floor.h"
#include "FloorMesh.h"
#include "FloorTri.h"
#include "Iff.h"
#include "Object.h"
#include "Transform.h"
#include "X87Precision.h"

namespace
{
    typedef X87::Ext E;

    // the FloorTri returned by getFloorTri for a locator that is not attached to a floor mesh (builds it)
    const FloorTri &dummyFloorTri()
    {
        static const FloorTri s_dummy;
        return s_dummy;
    }

    // The inline transform copies below replay the machine code's x87 sequences -- every fsub / fmul / fadd rounded to the precision
    // control (24 bits inside CollisionWorld::update, identity at 53 bits), in the machine code's order -- with a float only where
    // the original stores one.

    // the p2l transform of a point as FloorLocator::setPosition_p and setFloor
    // inline it: the offsets from the translation are stored as floats, the z offset with `fst`, so the first product
    // of the z output keeps the register value; z = (dz m22 + dy m12) + dx m02, y and x likewise with the stored dz
    Vector inlineP2l(const Transform &m, const Vector &p)
    {
        const X87::Rounder q;
        const float dx = (q.e(p.x) - m.matrix[0][3]).toFloat();
        const float dy = (q.e(p.y) - m.matrix[1][3]).toFloat();
        const E dzRegister = q.e(p.z) - m.matrix[2][3];
        const float dz = dzRegister.toFloat();
        const E z = (dzRegister * m.matrix[2][2] + q.e(dy) * m.matrix[1][2]) + q.e(dx) * m.matrix[0][2];
        const E y = (q.e(dz) * m.matrix[2][1] + q.e(dy) * m.matrix[1][1]) + q.e(dx) * m.matrix[0][1];
        const E x = (q.e(dz) * m.matrix[2][0] + q.e(dy) * m.matrix[1][0]) + q.e(dx) * m.matrix[0][0];
        return Vector(x.toFloat(), y.toFloat(), z.toFloat());
    }

    // the l2p transform as FloorLocator::getPosition_p inlines it; row r
    // ((m[r][2] z + m[r][1] y) + m[r][0] x) + m[r][3]
    Vector inlineL2p(const Transform &m, const Vector &p)
    {
        const X87::Rounder q;
        const E z = ((q.e(m.matrix[2][2]) * p.z + q.e(m.matrix[2][1]) * p.y) + q.e(m.matrix[2][0]) * p.x) + m.matrix[2][3];
        const E y = ((q.e(m.matrix[1][2]) * p.z + q.e(m.matrix[1][1]) * p.y) + q.e(m.matrix[1][0]) * p.x) + m.matrix[1][3];
        const E x = ((q.e(m.matrix[0][2]) * p.z + q.e(m.matrix[0][1]) * p.y) + q.e(p.x) * m.matrix[0][0]) + m.matrix[0][3];
        return Vector(x.toFloat(), y.toFloat(), z.toFloat());
    }

    // the normal rotation of getSurfaceNormal_p and getSurfaceNormal_w
    // z = (m21 n.y + m20 n.x) + m22 n.z, y = (m11 n.y + m10 n.x) + m12 n.z, x = (m01 n.y + m02 n.z) + n.x m00
    Vector inlineRotateL2p(const Transform &m, const Vector &n)
    {
        const X87::Rounder q;
        const E z = (q.e(m.matrix[2][1]) * n.y + q.e(m.matrix[2][0]) * n.x) + q.e(m.matrix[2][2]) * n.z;
        const E y = (q.e(m.matrix[1][1]) * n.y + q.e(m.matrix[1][0]) * n.x) + q.e(m.matrix[1][2]) * n.z;
        const E x = (q.e(m.matrix[0][1]) * n.y + q.e(m.matrix[0][2]) * n.z) + q.e(n.x) * m.matrix[0][0];
        return Vector(x.toFloat(), y.toFloat(), z.toFloat());
    }
}

const FloorLocator &FloorLocator::getInvalid()
{
    static const FloorLocator s_invalid;
    return s_invalid;
}

FloorLocator::FloorLocator()
    : ContactPoint(), m_valid(false), m_floor(nullptr), m_radius(0.0f), m_time(0.0f), m_edgeId(-1), m_hitTriId(-1), m_hitEdgeId(-1),
      m_contactNormal(Vector::zero)
{
}

FloorLocator::FloorLocator(const Floor *floor, const Vector &localPoint, int triId, float offset, float radius)
    : ContactPoint(floor ? static_cast<const CollisionSurface *>(floor->getFloorMesh()) : nullptr, localPoint, triId, offset), m_valid(true),
      m_floor(floor), m_radius(radius), m_time(0.0f), m_edgeId(-1), m_hitTriId(-1), m_hitEdgeId(-1), m_contactNormal(Vector::zero)
{
}

FloorLocator::FloorLocator(const CollisionSurface *mesh, const Vector &point, int triId, float offset, float radius)
    : ContactPoint(mesh, point, triId, offset), m_valid(true), m_floor(nullptr), m_radius(radius), m_time(0.0f), m_edgeId(-1),
      m_hitTriId(-1), m_hitEdgeId(-1), m_contactNormal(Vector::zero)
{
}

FloorLocator::FloorLocator(const Floor *floor, const Vector &localPoint)
    : ContactPoint(floor ? static_cast<const CollisionSurface *>(floor->getFloorMesh()) : nullptr, localPoint, -1, 0.0f), m_valid(true),
      m_floor(floor), m_radius(0.0f), m_time(0.0f), m_edgeId(-1), m_hitTriId(-1), m_hitEdgeId(-1), m_contactNormal(Vector::zero)
{
}

FloorLocator::FloorLocator(const CollisionSurface *mesh, const Vector &point)
    : ContactPoint(mesh, point, -1, 0.0f), m_valid(true), m_floor(nullptr), m_radius(0.0f), m_time(0.0f), m_edgeId(-1), m_hitTriId(-1),
      m_hitEdgeId(-1), m_contactNormal(Vector::zero)
{
}

FloorLocator::FloorLocator(const Vector &point, float radius)
    : ContactPoint(nullptr, point, -1, 0.0f), m_valid(true), m_floor(nullptr), m_radius(radius), m_time(0.0f), m_edgeId(-1), m_hitTriId(-1),
      m_hitEdgeId(-1), m_contactNormal(Vector::zero)
{
}

FloorLocator::FloorLocator(const FloorLocator &copy)
    : ContactPoint(copy), m_valid(copy.m_valid), m_floor(copy.m_floor), m_radius(copy.m_radius), m_time(copy.m_time), m_edgeId(copy.m_edgeId),
      m_hitTriId(copy.m_hitTriId), m_hitEdgeId(copy.m_hitEdgeId), m_contactNormal(copy.m_contactNormal)
{
}

FloorLocator &FloorLocator::operator=(const FloorLocator &copy)
{
    ContactPoint::operator=(copy);
    m_valid = copy.m_valid;
    m_floor = copy.m_floor;
    m_radius = copy.m_radius;
    m_time = copy.m_time;
    m_edgeId = copy.m_edgeId;
    m_hitTriId = copy.m_hitTriId;
    m_hitEdgeId = copy.m_hitEdgeId;
    m_contactNormal = copy.m_contactNormal;
    return *this;
}

// surface, position, offset and hit id of the contact; everything else keeps its value
FloorLocator &FloorLocator::operator=(const ContactPoint &contact)
{
    setSurface(contact.getSurface());
    setPosition_l(contact.getPosition_l());
    setOffset(contact.getOffset());
    setId(contact.getId());
    m_valid = true;
    return *this;
}

Vector FloorLocator::getPosition_p() const
{
    if (m_floor)
        return inlineL2p(m_floor->getTransform_o2p(), getPosition_l());
    return getPosition_l();
}

Vector FloorLocator::getPosition_p(const CellProperty *relativeCell) const
{
    return CollisionUtils::transformToCell(getCell(), getPosition_p(), relativeCell);
}

void FloorLocator::setPosition_p(const Vector &newPos)
{
    if (m_floor)
        setPosition_l(inlineP2l(m_floor->getTransform_o2p(), newPos));
    else
        setPosition_l(newPos);
}

Vector FloorLocator::getPosition_w() const { return CollisionUtils::transformToWorld(getCell(), getPosition_p()); }

void FloorLocator::setFloor(const Floor *newFloor)
{
    if (newFloor == nullptr)
    {
        m_floor = nullptr;
        return;
    }

    if (m_floor == nullptr)
    {
        if (getSurface() == nullptr)
            setPosition_l(inlineP2l(newFloor->getTransform_o2p(), getPosition_p()));
    }
    else if (m_floor != newFloor)
    {
        setPosition_l(inlineP2l(newFloor->getTransform_o2p(), getPosition_p()));
    }

    m_floor = newFloor;
    setFloorMesh(newFloor->getFloorMesh());
}

const FloorMesh *FloorLocator::getFloorMesh() const { return static_cast<const FloorMesh *>(getSurface()); }

void FloorLocator::setFloorMesh(const FloorMesh *mesh) { setSurface(mesh); }

const FloorTri &FloorLocator::getFloorTri() const
{
    const FloorMesh *mesh = getFloorMesh();
    if (mesh && getId() != -1)
        return mesh->getFloorTri(getId());
    return dummyFloorTri();
}

const CellProperty *FloorLocator::getCell() const
{
    if (m_floor)
        return m_floor->getCell();
    if (getFloorMesh())
        return nullptr;
    return CellProperty::getWorldCellProperty();
}

Vector FloorLocator::getSurfaceNormal_l() const
{
    if (isAttached())
        return getFloorTri().getNormal();
    return Vector::unitY;
}

Vector FloorLocator::getSurfaceNormal_p() const
{
    const Vector n = getSurfaceNormal_l();
    if (m_floor)
        return inlineRotateL2p(m_floor->getTransform_o2p(), n);
    return n;
}

Vector FloorLocator::getSurfaceNormal_w() const
{
    const Vector n = getSurfaceNormal_l();
    if (m_floor)
        return inlineRotateL2p(m_floor->getTransform_o2w(), n);
    return n;
}

bool FloorLocator::isFallthrough() const
{
    return isAttached() && getFloorTri().isFallthrough();
}

// ContactPoint, radius, a down vector and a portal-adjacent flag (both ignored)
void FloorLocator::read_0000(Iff &iff)
{
    ContactPoint::read_0000(iff);
    m_radius = iff.read_float();
    iff.read_float();
    iff.read_float();
    iff.read_float();
    iff.read_bool();
}

// UNIMPLEMENTED: the Iff is read-only
void FloorLocator::write(Iff &) const
{
    Warning("UNIMPLEMENTED: FloorLocator::write: Iff writing is not part of the reconstruction");
}

void FloorLocator::detach()
{
    setFloor(nullptr);
    setId(-1);
}

// drop test from the current position, 2 metres of hop height, keep the radius
void FloorLocator::reattach()
{
    if (m_floor)
    {
        FloorLocator temp;
        if (m_floor->dropTest(getPosition_p(), 2.0f, temp))
        {
            temp.setRadius(getRadius());
            *this = temp;
        }
    }
}

void FloorLocator::snapToFloor()
{
    if (!isAttached())
        return;
    const Vector pos = getPosition_l();
    // the height stays in a register; (offset + y) - height rounded to the precision control
    const X87::Rounder q;
    const double floorHeight = getFloorTri().getHeightAt(pos.x, pos.z);
    const float newOffset = ((q.e(getOffset()) + pos.y) - floorHeight).toFloat();
    setPosition_l(Vector(pos.x, static_cast<float>(floorHeight), pos.z));
    setOffset(newOffset);
}
