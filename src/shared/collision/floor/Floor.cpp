// Floor.cpp -- see Floor.h.
#include "Floor.h"

#include "Appearance.h"
#include "BaseExtent.h"
#include "ConfigSharedCollision.h"
#include "CollisionUtils.h"
#include "Fatal.h"
#include "FloorGeometry.h"
#include "FloorMesh.h"
#include "Footprint.h"
#include "Object.h"
#include "NetworkId.h"
#include "Transform.h"
#include "TriangleTests.h"
#include "X87Precision.h"

#include <vector>

namespace
{
    typedef X87::Ext E;

    // one fsub / fadd of two floats followed by a float store: the same float at every precision control
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }
}

Floor::Floor(const FloorMesh *pMesh, const Object *owner, const Appearance *appearance, bool objectFloor)
    : BaseClass(), CollisionSurface(), m_owner(owner), m_appearance(appearance), m_objectFloor(objectFloor), m_mesh(pMesh),
      m_footList(this, 1), m_databaseList(this, 1), m_spatialSubdivisionHandle(nullptr), m_extent(nullptr), m_extentDirty(true),
      m_sphere_l(), m_sphere_w()
{
    m_mesh->addReference();
    const_cast<FloorMesh *>(m_mesh)->setObjectFloor(objectFloor);
    const_cast<FloorMesh *>(m_mesh)->setAppearance(appearance);

    // only build box trees for object floors
    if (ConfigSharedCollision::getBuildBoxTrees() && m_objectFloor && !m_mesh->hasBoxTree())
        const_cast<FloorMesh *>(m_mesh)->buildBoxTree();
}

Floor::~Floor()
{
    if (isCellFloor())
    {
        if (!m_footList.isEmpty())
        {
            // snap every footprint to its object first (iterating while snapping would modify the list)
            static std::vector<Footprint *> tempList;
            tempList.clear();
            for (MultiListIterator<Footprint> it(m_footList); it; ++it)
                tempList.push_back(*it);
            const int footCount = static_cast<int>(tempList.size());
            for (int i = 0; i < footCount; ++i)
                tempList[static_cast<size_t>(i)]->snapToObject();
        }
    }
    m_mesh->releaseReference();
    m_mesh = nullptr;
    m_owner = nullptr;
    m_appearance = nullptr;
    m_spatialSubdivisionHandle = nullptr;
    delete m_extent;
    m_extent = nullptr;
}

// only object floors move with their owner
const Transform &Floor::getTransform_o2p() const
{
    if (m_objectFloor)
    {
        const Object *owner = getOwner();
        if (owner)
            return owner->getTransform_o2p();
    }
    return Transform::identity;
}

const Transform &Floor::getTransform_o2w() const
{
    const Object *owner = getOwner();
    if (owner)
        return owner->getTransform_o2w();
    return Transform::identity;
}

float Floor::getScale() const
{
    if (m_objectFloor)
    {
        const Object *owner = getOwner();
        if (owner)
            return owner->getScale().x;
    }
    return 1.0f;
}

const BaseExtent *Floor::getExtent_l() const { return getFloorMesh()->getExtent_l(); }

const BaseExtent *Floor::getExtent_p() const
{
    if (getExtentDirty())
        updateExtent();
    return m_extent;
}

bool Floor::getExtentDirty() const { return m_extentDirty; }

void Floor::updateExtent() const
{
    const BaseExtent *localExtent = getExtent_l();
    if (!m_extent && localExtent)
        m_extent = localExtent->clone();

    if (m_extent && localExtent)
    {
        m_extent->transform(localExtent, getTransform_o2p(), getScale());
        m_extentDirty = false;
    }

    m_sphere_l = getExtent_l()->getBoundingSphere();
    const Transform &o2w = getTransform_o2w();
    const Vector &c = m_sphere_l.getCenter();
    // inline Transform::rotateTranslate_l2p: x sums the y, z, x products, y and z the x, y, z products, then the
    // translation; the sums stay in x87 registers (every step rounded to the precision control), one float store per axis
    const X87::Rounder q;
    const Vector worldCenter(((q.e(o2w.matrix[0][1]) * c.y + q.e(o2w.matrix[0][2]) * c.z) + q.e(c.x) * o2w.matrix[0][0] + o2w.matrix[0][3]).toFloat(),
                             ((q.e(o2w.matrix[1][0]) * c.x + q.e(o2w.matrix[1][1]) * c.y) + q.e(o2w.matrix[1][2]) * c.z + o2w.matrix[1][3]).toFloat(),
                             ((q.e(o2w.matrix[2][0]) * c.x + q.e(o2w.matrix[2][1]) * c.y) + q.e(o2w.matrix[2][2]) * c.z + o2w.matrix[2][3]).toFloat());
    // the inline Sphere constructor
    const float radius = m_sphere_l.getRadius();
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    m_sphere_w = Sphere(worldCenter, radius);
}

// does a vertical line through the point hit the mesh bounds?
bool Floor::dropTestBounds(const Vector &position_p) const
{
    const Line3d line_l(transform_p2l(position_p), Vector(-0.0f, -1.0f, -0.0f));
    return getFloorMesh()->testBounds(line_l);
}

bool Floor::segTestBounds(const Vector &begin, const Vector &end) const
{
    const Segment3d seg(transform_p2l(begin), transform_p2l(end));
    return getFloorMesh()->testBounds(seg);
}

const Object *Floor::getOwner() const
{
    if (m_owner != nullptr)
        return m_owner;
    if (m_appearance)
        return m_appearance->getOwner();
    return nullptr;
}

const Appearance *Floor::getAppearance() const
{
    if (m_appearance != nullptr)
        return m_appearance;
    if (m_owner)
        return m_owner->getAppearance();
    return nullptr;
}

const CellProperty *Floor::getCell() const
{
    if (m_owner)
    {
        const CellProperty *cell = m_owner->getCellProperty();
        if (cell)
            return cell;
        return m_owner->getParentCell();
    }
    return nullptr;
}

bool Floor::findFloorTri(const Vector &position_p, bool bAllowJump, FloorLocator &outLoc) const
{
    const Vector position_l = transform_p2l(position_p);
    const FloorLocator testLoc(this, position_l);
    const bool found = getFloorMesh()->findFloorTri(testLoc, bAllowJump, outLoc);
    outLoc.setFloor(this);
    return found;
}

bool Floor::findFloorTri(const Vector &position_p, float heightTolerance, bool bAllowJump, FloorLocator &outLoc) const
{
    const Vector position_l = transform_p2l(position_p);
    const FloorLocator testLoc(this, position_l);
    const bool found = getFloorMesh()->findFloorTri(testLoc, heightTolerance, bAllowJump, outLoc);
    outLoc.setFloor(this);
    return found;
}

bool Floor::dropTest(const Vector &position_p, FloorLocator &outLoc) const { return dropTest(position_p, ConfigSharedCollision::getHopHeight(), outLoc); }

bool Floor::dropTest(const Vector &position_p, float hopHeight, FloorLocator &outLoc) const
{
    const Vector position_l = transform_p2l(position_p);
    const FloorLocator testLoc(this, position_l);
    const bool dropOk = getFloorMesh()->dropTest(testLoc, hopHeight, outLoc);
    if (dropOk)
        outLoc.setFloor(this);
    return dropOk;
}

bool Floor::dropTest(const Vector &position_p, int triID, FloorLocator &outLoc) const
{
    const Vector position_l = transform_p2l(position_p);
    const FloorLocator testLoc(this, position_l);
    const bool dropOk = getFloorMesh()->dropTest(testLoc, triID, outLoc);
    if (dropOk)
        outLoc.setFloor(this);
    return dropOk;
}

// inline copies of the Transform sequences (the sharedMath Transform members are compiled
// copies with other summation orders).  They are the x87 sequences of the machine code -- every fsub / fmul / fadd rounded to the precision
// control (24 bits inside CollisionWorld::update, identity at 53), in the machine code's order -- and a float only where it
// stores one.

// the offsets from the translation are stored as floats; the z offset with `fst`, so the first product
// of the z output keeps the register value.  Outputs: z = (dz m22 + dy m12) + dx m02, y = (dz m21 + dy m11) + dx m01, x likewise.
Vector Floor::transform_p2l(const Vector &p) const
{
    const Transform &m = getTransform_o2p();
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

// row r = ((m[r][2] z + m[r][0] x) + m[r][1] y) + m[r][3] for z and y, x sums z, y, x
Vector Floor::transform_l2p(const Vector &p) const
{
    const Transform &m = getTransform_o2p();
    const X87::Rounder q;
    const E z = ((q.e(m.matrix[2][2]) * p.z + q.e(m.matrix[2][0]) * p.x) + q.e(m.matrix[2][1]) * p.y) + m.matrix[2][3];
    const E y = ((q.e(m.matrix[1][2]) * p.z + q.e(m.matrix[1][0]) * p.x) + q.e(m.matrix[1][1]) * p.y) + m.matrix[1][3];
    const E x = ((q.e(m.matrix[0][2]) * p.z + q.e(m.matrix[0][1]) * p.y) + q.e(m.matrix[0][0]) * p.x) + m.matrix[0][3];
    return Vector(x.toFloat(), y.toFloat(), z.toFloat());
}

// column c = (m[2][c] z + m[0][c] x) + m[1][c] y for z and y, x sums z, y, x
Vector Floor::rotate_p2l(const Vector &p) const
{
    const Transform &m = getTransform_o2p();
    const X87::Rounder q;
    const E z = (q.e(m.matrix[2][2]) * p.z + q.e(m.matrix[0][2]) * p.x) + q.e(m.matrix[1][2]) * p.y;
    const E y = (q.e(m.matrix[2][1]) * p.z + q.e(m.matrix[0][1]) * p.x) + q.e(m.matrix[1][1]) * p.y;
    const E x = (q.e(m.matrix[2][0]) * p.z + q.e(m.matrix[1][0]) * p.y) + q.e(m.matrix[0][0]) * p.x;
    return Vector(x.toFloat(), y.toFloat(), z.toFloat());
}

// row r = (m[r][2] z + m[r][0] x) + m[r][1] y for z and y, x sums z, y, x
Vector Floor::rotate_l2p(const Vector &p) const
{
    const Transform &m = getTransform_o2p();
    const X87::Rounder q;
    const E z = (q.e(m.matrix[2][2]) * p.z + q.e(m.matrix[2][0]) * p.x) + q.e(m.matrix[2][1]) * p.y;
    const E y = (q.e(m.matrix[1][2]) * p.z + q.e(m.matrix[1][0]) * p.x) + q.e(m.matrix[1][1]) * p.y;
    const E x = (q.e(m.matrix[0][2]) * p.z + q.e(m.matrix[0][1]) * p.y) + q.e(m.matrix[0][0]) * p.x;
    return Vector(x.toFloat(), y.toFloat(), z.toFloat());
}

PathWalkResult Floor::canMove(const FloorLocator &testLoc, const Vector &worldDelta, int ignoreTriId, int ignoreEdge, FloorLocator &result) const
{
    const Vector delta = rotate_p2l(worldDelta);
    const PathWalkResult walkResult = getFloorMesh()->pathWalkCircle(testLoc, delta, ignoreTriId, ignoreEdge, result);
    result.setFloor(this);
    result.setContactNormal(rotate_l2p(result.getContactNormal()));
    return walkResult;
}

PathWalkResult Floor::moveLocator(const FloorLocator &startLoc, const Vector &worldGoal, int, int, FloorLocator &outLoc) const
{
    const Vector goal = transform_p2l(worldGoal);
    const Vector startPoint = startLoc.getPosition_l();
    Vector delta(f(d(goal.x) - startPoint.x), 0.0f, f(d(goal.z) - startPoint.z));
    int hitTriId = -1;
    int hitEdge = -1;
    float hitTime = 0.0f;
    const PathWalkResult result = getFloorMesh()->pathWalkPoint(startLoc, delta, hitTriId, hitEdge, hitTime);

    const Vector end(f(d(delta.x) + startPoint.x), f(d(startPoint.y) + delta.y), f(d(delta.z) + startPoint.z));
    if (result == PWR_WalkOk || result == PWR_InContact)
        outLoc = FloorLocator(this, end, hitTriId, 0.0f, startLoc.getRadius());
    else
        outLoc = FloorLocator(this, end, -1, 0.0f, startLoc.getRadius());

    if (outLoc.getId() != -1)
    {
        const Plane3d plane = ::Overlap3d::TriangleToPlane(getFloorMesh()->getTriangle(outLoc.getId()));
        Vector snapPoint;
        float dummy = 0.0f;
        if (::Intersect3d::IntersectLinePlane(Line3d(outLoc.getPosition_l(), Vector(-0.0f, -1.0f, -0.0f)), plane, snapPoint, dummy))
            outLoc.setPosition_l(snapPoint);
    }

    const Floor *floor = outLoc.getFloor();
    FloorLocator temp;
    if (outLoc.getId() != -1 && floor && !floor->dropTest(outLoc.getPosition_p(), outLoc.getId(), temp))
        outLoc.detach();
    return result;
}

bool Floor::findClosestLocation(const Vector &position_p, FloorLocator &outLoc) const
{
    const Vector position_l = transform_p2l(position_p);
    const FloorLocator testLoc(this, position_l);
    const bool findOK = getFloorMesh()->findClosestLocation(testLoc, outLoc);
    outLoc.setFloor(this);
    return findOK;
}

bool Floor::findElevatorNeighbors(const FloorLocator &testLoc, FloorLocator &outClosestAbove, FloorLocator &outClosestBelow) const
{
    const Line3d line(testLoc.getPosition_l(), Vector(-0.0f, -1.0f, -0.0f));
    const int ignoreId = testLoc.getId();
    const bool found = getFloorMesh()->findClosestPair(line, ignoreId, outClosestBelow, outClosestAbove);
    outClosestAbove.setFloor(this);
    outClosestBelow.setFloor(this);
    return found;
}

void Floor::drawDebugShapes(DebugShapeRenderer *, bool) const {}   // compiled out of the release build

// the local sphere (this + 0x4c) / the world sphere (this + 0x5c): refreshed lazily
Sphere Floor::getBoundingSphere_l() const
{
    if (getExtentDirty())
        updateExtent();
    return m_sphere_l;
}

Sphere Floor::getBoundingSphere_w() const
{
    if (getExtentDirty())
        updateExtent();
    return m_sphere_w;
}

bool Floor::findEntryPoint(const FloorLocator &inStartLoc, const Vector &delta, bool useRadius, FloorLocator &outLoc) const
{
    FloorLocator startLoc = inStartLoc;
    startLoc.setFloor(this);
    const Vector localDelta = rotate_p2l(delta);
    const bool result = getFloorMesh()->findEntrance(startLoc, localDelta, useRadius, outLoc);
    outLoc.setFloor(this);
    return result;
}

// the closest intersection with a ray / a segment / a line
bool Floor::intersectClosest(const Ray3d &ray, FloorLocator &outLoc) const
{
    const Ray3d local(transform_p2l(ray.getPoint()), rotate_p2l(ray.getNormal()));
    const bool result = getFloorMesh()->intersectClosest(local, outLoc);
    outLoc.setFloor(this);
    return result;
}

bool Floor::intersectClosest(const Segment3d &seg, FloorLocator &outLoc) const
{
    const Segment3d local(transform_p2l(seg.getBegin()), transform_p2l(seg.getEnd()));
    const bool result = getFloorMesh()->intersectClosest(local, outLoc);
    outLoc.setFloor(this);
    return result;
}

bool Floor::intersectClosest(const Line3d &line, FloorLocator &outLoc) const
{
    const Line3d local(transform_p2l(line.getPoint()), rotate_p2l(line.getNormal()));
    const bool result = getFloorMesh()->intersectClosest(local, outLoc);
    outLoc.setFloor(this);
    return result;
}

bool Floor::getGoodLocation(float radius, Vector &outLoc) const
{
    if (getFloorMesh()->getGoodLocation(radius, outLoc))
    {
        outLoc = transform_l2p(outLoc);
        return true;
    }
    return false;
}

bool Floor::getDistanceUncrossable2d(const Vector &position_w, float maxDistance, float &outDistance, FloorEdgeId &outEdgeId) const
{
    const Vector position_p = CollisionUtils::transformFromWorld(position_w, getCell());
    const Vector position_l = transform_p2l(position_p);
    return getFloorMesh()->getDistanceUncrossable2d(position_l, maxDistance, outDistance, outEdgeId);
}
