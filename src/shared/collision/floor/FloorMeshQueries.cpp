// FloorMeshQueries.cpp -- the walk / drop / entrance queries of FloorMesh (see FloorMesh.h).
// x87 note: Vector temporaries are stored as floats; the expressions between stores stay in x87 registers, where every fadd /
// fsub / fmul / fdiv / fsqrt rounds to the precision control.  In the retail client that is 24 bits: these queries run inside
// CollisionWorld::update, which sets FloatingPointUnit::setPrecision to 24 bits around the colliders (53 bits is
// the convention of the unit tests).  The sequences go through X87::Rounder / X87::Ext
// (X87Precision.h; identity at 53 bits), in the original's order and association, exactly as the per-function comments say.
#include "FloorMesh.h"

#include "BoxTree.h"
#include "ConfigSharedCollision.h"
#include "Fatal.h"
#include "FloorGeometry.h"
#include "Intersect3d.h"
#include "Random.h"
#include "StlportSort.h"
#include "TriangleTests.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <deque>
#include <vector>

using namespace FloorGeometry;

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    const float kRealMax = FLT_MAX;
    const float kHopTolerance = 0.3f;        // gs_hopTolerance
    const float kClearTolerance = 0.001f;    // gs_clearTolerance
    const Vector kNegY(-0.0f, -1.0f, -0.0f); // -Vector::unitY

    // a locator that is a copy of the invalid one
    inline void setInvalid(FloorLocator &loc) { loc = FloorLocator::getInvalid(); }

    // intersectClosest copies only the ContactPoint part (6 dwords) of its result into the out locator; the
    // valid flag, floor, radius, time and ids of the caller's locator are left alone
    inline void copyContact(FloorLocator &out, const ContactPoint &contact) { static_cast<ContactPoint &>(out) = contact; }

    typedef X87::Ext E;

    // begin + delta * t as the original forms it (makeHitResult, makeHitResult2,
    // makeExitResult, intersectEdge): the three products in registers, t * delta.z stored as a
    // float first; x and y add the register products, z the stored one
    inline Vector pointAlong(const Vector &begin, const Vector &delta, float t)
    {
        const X87::Rounder q;
        const E tt = q.e(t);
        const float tz = (tt * delta.z).toFloat();
        return Vector((tt * delta.x + begin.x).toFloat(), (tt * delta.y + begin.y).toFloat(), (q.e(tz) + begin.z).toFloat());
    }

    struct EdgeQueueEntry
    {
        EdgeQueueEntry(int id, float time) : triId(id), hitTime(time) {}
        int triId;
        float hitTime;
    };
    // the priority_queue order of EdgeQueueEntry::operator<: the entry with the earliest hit time is on top
    bool edgeEntryLess(const EdgeQueueEntry &a, const EdgeQueueEntry &b) { return a.hitTime > b.hitTime; }

    class FloorEdgeQueue
    {
    public:
        bool empty() const { return m_heap.empty(); }
        const EdgeQueueEntry &top() const { return m_heap.front(); }
        void push(const EdgeQueueEntry &entry)
        {
            m_heap.push_back(entry);
            StlportSort::pushHeap(m_heap.data(), static_cast<ptrdiff_t>(m_heap.size()) - 1, 0, m_heap.back(), edgeEntryLess);
        }
        void pop()
        {
            StlportSort::popHeap(m_heap.data(), m_heap.data() + m_heap.size(), edgeEntryLess);
            m_heap.pop_back();
        }

    private:
        std::vector<EdgeQueueEntry> m_heap;
    };
}

// ---- CollisionMesh queries with FloorLocator results (CollisionMesh slots 47-49, 56, 57) ----------------------------------------

// the hits of the line closest in front of (positive offset) and behind (negative offset) its origin
bool FloorMesh::findClosestPair(const Line3d &line, int ignoreId, FloorLocator &outClosestFront, FloorLocator &outClosestBack) const
{
    outClosestFront = FloorLocator(static_cast<const CollisionSurface *>(this), Vector::zero, -1, kRealMax, 0.0f);
    outClosestBack = FloorLocator(static_cast<const CollisionSurface *>(this), Vector::zero, -1, -kRealMax, 0.0f);

    if (!testBounds(line))
        return false;

    static std::vector<LineIntersectResult> results;
    results.clear();
    if (intersectAll(line, results) == 0)
        return false;

    for (size_t i = 0; i < results.size(); ++i)
    {
        const ContactPoint &contact = results[i].m_contact;
        if (contact.getId() == ignoreId)
            continue;
        const double offset = contact.getOffset();
        if (offset <= 0.0)
        {
            if (d(outClosestBack.getOffset()) < static_cast<double>(f(offset)))
                outClosestBack = contact;
        }
        else
        {
            if (static_cast<double>(f(offset)) < d(outClosestFront.getOffset()))
                outClosestFront = contact;
        }
    }
    return outClosestBack.isAttached() || outClosestFront.isAttached();
}

bool FloorMesh::intersectClosest(const Line3d &line, FloorLocator &outLoc) const
{
    if (!testBounds(line))
        return false;
    FloorLocator closestFront;
    FloorLocator closestBack;
    findClosestPair(line, -1, closestFront, closestBack);
    if (closestFront.isAttached())
    {
        copyContact(outLoc, closestFront);
        return true;
    }
    if (closestBack.isAttached())
    {
        copyContact(outLoc, closestBack);
        return true;
    }
    copyContact(outLoc, FloorLocator::getInvalid());
    return false;
}

bool FloorMesh::intersectClosest(const Ray3d &ray, FloorLocator &outLoc) const
{
    const Line3d line(ray.getPoint(), ray.getNormal());
    FloorLocator closestFront;
    FloorLocator closestBack;
    findClosestPair(line, -1, closestFront, closestBack);
    if (closestFront.isAttached())
    {
        copyContact(outLoc, closestFront);
        return true;
    }
    copyContact(outLoc, FloorLocator::getInvalid());
    return false;
}

bool FloorMesh::intersectClosest(const Segment3d &seg, FloorLocator &outLoc) const
{
    const Line3d line(seg.getBegin(), segmentDelta(seg));
    FloorLocator closestFront;
    FloorLocator closestBack;
    findClosestPair(line, -1, closestFront, closestBack);
    if (closestFront.isAttached() && static_cast<double>(closestFront.getOffset()) <= 1.0)
    {
        copyContact(outLoc, closestFront);
        return true;
    }
    copyContact(outLoc, FloorLocator::getInvalid());
    return false;
}

// ---- findFloorTri ----------------------------------------------------------------------------------------------------------

bool FloorMesh::findFloorTri(const FloorLocator &testLoc, float heightTolerance, bool bAllowJump, FloorLocator &outLoc) const
{
    const Vector testPoint = testLoc.getPosition_l();
    const Line3d line(testPoint, kNegY);

    // the vertical line through the test point has to hit the bounds of the floor
    if (!BoxTree::overlapLineBox(line, getBoundingABox()))
    {
        setInvalid(outLoc);
        return false;
    }

    FloorLocator closest;
    if (intersectClosest(line, closest) && closest.getId() != -1)
    {
        const double dist = closest.getOffset();
        if (dist <= d(heightTolerance))
        {
            // a triangle below the point needs no jump; above it only within the hop tolerance (or when jumping is allowed)
            if (0.0f < f(dist) || bAllowJump || std::fabs(f(dist)) < kHopTolerance)
            {
                outLoc = closest;
                return true;
            }
            // too far above: fallthrough tris can still be stood on
            if (getFloorTri(closest.getId()).isFallthrough())
            {
                outLoc = closest;
                return true;
            }
        }
    }
    setInvalid(outLoc);
    return false;
}

bool FloorMesh::findFloorTri(const FloorLocator &testLoc, bool bAllowJump, FloorLocator &outLoc) const
{
    return findFloorTri(testLoc, kRealMax, bAllowJump, outLoc);
}

// ---- results -------------------------------------------------------------------------------------------------------------

void FloorMesh::makeHitResult(const Vector &begin, const Vector &delta, int hitTriId, int hitEdgeId, float hitTime, FloorLocator &result) const
{
    const Vector endPoint = pointAlong(begin, delta, hitTime);
    const Vector edgeDir = triEdgeDir(getTriangle(hitTriId), hitEdgeId);
    // edgeDir x (-Y), with y forced to zero before the normalisation (each component's products and difference
    // in registers; with the components of -Y (-0, -1, -0) every step is exact)
    const X87::Rounder q;
    Vector contactNormal((q.e(kNegY.z) * edgeDir.y - q.e(kNegY.y) * edgeDir.z).toFloat(), 0.0f,
                         (q.e(kNegY.y) * edgeDir.x - q.e(kNegY.x) * edgeDir.y).toFloat());
    contactNormal.normalize();

    result = FloorLocator(static_cast<const CollisionSurface *>(this), endPoint);
    result.setTriId(hitTriId);
    result.setEdgeId(hitEdgeId);
    result.setHitTriId(hitTriId);
    result.setHitEdgeId(hitEdgeId);
    result.setTime(hitTime);
    result.setContactNormal(contactNormal);
    result.snapToFloor();
}

void FloorMesh::makeHitResult2(const Vector &begin, const Vector &delta, int centerTriId, int hitTriId, int hitEdgeId, float hitTime, FloorLocator &result) const
{
    const Segment3d edge = triEdgeSegment(getTriangle(hitTriId), hitEdgeId);
    const Vector endPoint = pointAlong(begin, delta, hitTime);
    const Vector contactPoint = Distance2d::ClosestPointSeg(endPoint, edge);
    Vector contactNormal(f(d(endPoint.x) - contactPoint.x), 0.0f, f(d(endPoint.z) - contactPoint.z));
    contactNormal.normalize();

    result = FloorLocator(static_cast<const CollisionSurface *>(this), endPoint);
    result.setTriId(centerTriId);
    result.setEdgeId(-1);
    result.setHitTriId(hitTriId);
    result.setHitEdgeId(hitEdgeId);
    result.setTime(hitTime);
    result.setContactNormal(contactNormal);
    result.snapToFloor();
}

void FloorMesh::makeExitResult(const Vector &begin, const Vector &delta, int hitTriId, int hitEdgeId, float hitTime, FloorLocator &result) const
{
    const Segment3d edge = triEdgeSegment(getTriangle(hitTriId), hitEdgeId);
    const Vector endPoint = pointAlong(begin, delta, hitTime);
    const Vector contactPoint = Distance2d::ClosestPointSeg(endPoint, edge);
    Vector contactNormal(f(d(endPoint.x) - contactPoint.x), 0.0f, f(d(endPoint.z) - contactPoint.z));
    contactNormal.normalize();

    result = FloorLocator(static_cast<const CollisionSurface *>(this), endPoint);
    result.setTriId(hitTriId);
    result.setEdgeId(hitEdgeId);
    result.setHitTriId(hitTriId);
    result.setHitEdgeId(hitEdgeId);
    result.setTime(hitTime);
    result.setContactNormal(contactNormal);
    result.snapToFloor();
}

void FloorMesh::makeSuccessResult(const FloorLocator &loc, FloorLocator &result) const
{
    result = loc;
    result.setEdgeId(-1);
    result.setTime(1.0f);
}

void FloorMesh::makeFailureResult(FloorLocator &result) const { setInvalid(result); }

// ---- edge rules ------------------------------------------------------------------------------------------------------------

// triangles facing down cannot be entered; crossable edges of fallthrough tris can be entered from anywhere, other
// crossable edges from at most a metre below, uncrossable edges never, ramp edges from above
bool FloorMesh::canEnterEdge(const FloorLocator &enterLoc) const
{
    if (enterLoc.getEdgeId() == -1)
        return false;
    if (enterLoc.getTriId() == -1)
        return false;
    if (enterLoc.getFloorMesh() == nullptr)
        return false;
    if (getTriangle(enterLoc.getTriId()).getNormal().y < 0.0f)
        return false;

    const FloorTri &tri = enterLoc.getFloorTri();
    const FloorEdgeType edgeType = tri.getEdgeType(enterLoc.getEdgeId());
    if (edgeType == FET_Uncrossable)
        return false;
    if (edgeType == FET_Crossable)
    {
        if (tri.isFallthrough())
            return true;
        return !(d(enterLoc.getOffset()) < -1.0);
    }
    if (edgeType == FET_WallBase)
        return !(d(enterLoc.getOffset()) < 0.0);
    return false;
}

bool FloorMesh::canEnterEdge(const FloorLocator &startLoc, const Vector &delta, const FloorEdgeId &id, bool useRadius) const
{
    FloorLocator entryLoc;
    if (intersectEdge(startLoc, delta, id, useRadius, false, entryLoc))
        return canEnterEdge(entryLoc);
    return false;
}

// crossable edges can be exited from anywhere, uncrossable ones never, ramp edges only if doing so causes a valid reentrance
bool FloorMesh::canExitEdge(const FloorLocator &exitLoc, const Vector &delta, bool useRadius) const
{
    if (exitLoc.getTriId() == -1)
        return false;
    if (exitLoc.getEdgeId() == -1)
        return false;
    if (exitLoc.getFloorMesh() == nullptr)
        return false;

    const FloorEdgeType edgeType = exitLoc.getFloorTri().getEdgeType(exitLoc.getEdgeId());
    exitLoc.getPosition_p();
    if (edgeType == FET_Uncrossable)
        return false;
    if (edgeType == FET_Crossable)
        return true;
    if (edgeType == FET_WallBase)
    {
        // chop the move down to 10 cm to look for a crossable edge right after the ramp edge.  (z z + y y) + x x
        // in registers against the float 0.01f, the components scaled by the float 0.1f
        const X87::Rounder q;
        Vector testDelta = delta;
        if ((q.e(testDelta.z) * testDelta.z + q.e(testDelta.y) * testDelta.y) + q.e(testDelta.x) * testDelta.x > d(0.01f))
        {
            testDelta.normalize();
            testDelta = Vector(f(d(testDelta.x) * d(0.1f)), f(d(testDelta.y) * d(0.1f)), f(d(testDelta.z) * d(0.1f)));
        }
        FloorLocator entryLoc;
        if (findEntrance(exitLoc, testDelta, useRadius, entryLoc))
        {
            entryLoc.getPosition_p();
            return true;
        }
        // moving away from the edge counts as exiting it.  (n.x d.x + n.z d.z) + d.y 0 in registers
        const Vector edgeDir = triEdgeDir(getTriangle(exitLoc.getTriId()), exitLoc.getEdgeId());
        const Vector edgeNormal(edgeDir.z, 0.0f, -edgeDir.x);
        return (q.e(edgeNormal.x) * delta.x + q.e(edgeNormal.z) * delta.z) + q.e(delta.y) * 0.0 > 0.0;
    }
    return false;
}

bool FloorMesh::canExitEdge(const FloorLocator &startLoc, const Vector &delta, const FloorEdgeId &id, bool useRadius) const
{
    if (id.triId == -1)
        return false;
    if (id.edgeId == -1)
        return false;

    const FloorEdgeType edgeType = getFloorTri(id.triId).getEdgeType(id.edgeId);
    if (edgeType == FET_Uncrossable)
        return false;
    if (edgeType == FET_Crossable)
        return true;

    FloorLocator exitLoc;
    if (intersectEdge(startLoc, delta, id, useRadius, true, exitLoc))
    {
        // the x and y products are stored as floats, the z product stays in a register
        const X87::Rounder q;
        const float time = exitLoc.getTime();
        const float tx = (q.e(time) * delta.x).toFloat(), ty = (q.e(time) * delta.y).toFloat();
        const Vector newDelta((q.e(delta.x) - tx).toFloat(), (q.e(delta.y) - ty).toFloat(), (q.e(delta.z) - q.e(time) * delta.z).toFloat());
        return canExitEdge(exitLoc, newDelta, useRadius);
    }
    return false;
}

PathWalkResult FloorMesh::findStartingTri(const FloorLocator &startLoc, const Vector &delta, bool useRadius, int &outTriId) const
{
    FloorLocator entryLoc;
    if (findEntrance(startLoc, delta, useRadius, entryLoc))
    {
        outTriId = entryLoc.getId();
        return PWR_WalkOk;
    }
    return PWR_DoesntEnter;
}

bool FloorMesh::findClosestLocation(const FloorLocator &testLoc, FloorLocator &result) const
{
    const Vector point = testLoc.getPosition_l();
    setInvalid(result);
    float minDist = kRealMax;
    Vector minPoint = Vector::zero;
    int minId = -1;
    const X87::Rounder q;
    for (int i = 0; i < getTriCount(); ++i)
    {
        const Triangle3d tri = getTriangle(i);
        const Vector triPoint = Distance3d::ClosestPointTri(point, tri);
        // the differences in registers, (dz dz + dy dy) + dx dx stored as a float
        const E dx = q.e(point.x) - triPoint.x, dy = q.e(point.y) - triPoint.y, dz = q.e(point.z) - triPoint.z;
        const float dist = ((dz * dz + dy * dy) + dx * dx).toFloat();
        if (dist < minDist)
        {
            if (tri.getNormal().y < 0.0f)
                continue;
            minDist = dist;
            minPoint = triPoint;
            minId = i;
        }
    }
    if (minId == -1)
    {
        setInvalid(result);
        return false;
    }
    const Vector scooted = Collision3d::MoveIntoTriangle(minPoint, getTriangle(minId), ConfigSharedCollision::getWallEpsilon());
    result = FloorLocator(static_cast<const CollisionSurface *>(this), scooted, minId, 0.0f, 0.0f);
    return true;
}

bool FloorMesh::calcHitTime(const Segment3d &moveSeg, int triId, int edgeId, float &outHitTime) const
{
    const Line3d moveLine = segmentLine(moveSeg);
    const Segment3d edge = triEdgeSegment(getTriangle(triId), edgeId);
    float hitTime = 0.0f, param = 0.0f;
    if (Intersect2d::IntersectLineSeg(moveLine, edge, hitTime, param))
    {
        outHitTime = hitTime;
        return true;
    }
    return false;
}

bool FloorMesh::attach(FloorLocator &loc) const
{
    if (loc.getFloorMesh() != this)
    {
        loc.setFloorMesh(this);
        FloorLocator tempLoc;
        const bool dropOK = dropTest(loc, tempLoc);
        if (dropOK)
            loc = tempLoc;
        return dropOK;
    }
    return true;
}

PathWalkResult FloorMesh::pathWalkPoint(const FloorLocator &startLoc, const Vector &delta, int &outHitTriId, int &outHitEdge, float &outHitTime) const
{
    const Vector begin = startLoc.getPosition_l();
    const Vector end(f(d(begin.x) + delta.x), f(d(begin.y) + delta.y), f(d(begin.z) + delta.z));
    const Segment3d pathSegment(begin, end);
    const Ribbon3d pathRibbon(pathSegment, kNegY);

    outHitTriId = -1;
    outHitEdge = -1;
    outHitTime = kRealMax;

    // find the starting triangle if it is not known
    int startTriId = startLoc.getId();
    if (startTriId == -1)
    {
        const PathWalkResult entryResult = findStartingTri(startLoc, delta, false, startTriId);
        if (entryResult == PWR_DoesntEnter)
            return PWR_DoesntEnter;
        if (entryResult == PWR_CantEnter)
            return PWR_CantEnter;
    }
    else
    {
        const Triangle3d startTri = getTriangle(startTriId);
        if (!Overlap2d::TestPointTri(begin, startTri))
        {
            const int enterTriEdge = Collision3d::TestEntranceTri(pathRibbon, startTri);
            if (enterTriEdge == -1)
                return PWR_DoesntEnter;
            const FloorEdgeId id(startTriId, enterTriEdge);
            if (!canEnterEdge(startLoc, delta, id, false))
                return PWR_CantEnter;
        }
    }

    int currentTriId = startTriId;
    int numIterations = 0;
    const int maxIterations = 100;
    while (currentTriId != -1 && numIterations < maxIterations)
    {
        const Triangle3d currentTri = getTriangle(currentTriId);
        if (Overlap2d::TestPointTri(end, currentTri))
        {
            outHitTriId = currentTriId;
            outHitEdge = -1;
            outHitTime = kRealMax;
            return PWR_WalkOk;
        }

        const int hitEdgeId = Collision3d::TestExitTri(pathRibbon, currentTri);
        if (hitEdgeId == -1)
        {
            outHitTriId = currentTriId;
            outHitEdge = -1;
            outHitTime = kRealMax;
            return PWR_WalkFailed;
        }

        float tempHitTime = 0.0f;
        if (!calcHitTime(pathSegment, currentTriId, hitEdgeId, tempHitTime))
            return PWR_WalkFailed;

        const FloorEdgeId id(currentTriId, hitEdgeId);
        if (!canExitEdge(startLoc, delta, id, false))
        {
            // the contact delta t * delta and its length (cz cz + cy cy) + cx cx, fsqrt, stay in registers; a NaN
            // length is a hit
            const X87::Rounder q;
            const E t = q.e(tempHitTime);
            const E cx = t * delta.x, cy = t * delta.y, cz = t * delta.z;
            const E contactDist = q.sqrt((cz * cz + cy * cy) + cx * cx);
            outHitTriId = currentTriId;
            outHitEdge = hitEdgeId;
            outHitTime = tempHitTime;
            if (contactDist <= ConfigSharedCollision::getWallEpsilon())
                return PWR_InContact;
            return PWR_HitEdge;
        }

        const int neighborTriId = getFloorTri(currentTriId).getNeighborIndex(hitEdgeId);
        if (neighborTriId == -1)
        {
            float exitHitTime = 0.0f;
            if (!calcHitTime(pathSegment, currentTriId, hitEdgeId, exitHitTime))
                return PWR_WalkFailed;
            const int portalId = getFloorTri(currentTriId).getPortalId(hitEdgeId);
            outHitTriId = currentTriId;
            outHitEdge = hitEdgeId;
            outHitTime = exitHitTime;
            return (portalId == -1) ? PWR_ExitedMesh : PWR_HitPortalEdge;
        }
        if (neighborTriId == currentTriId)
        {
            outHitTriId = currentTriId;
            outHitEdge = hitEdgeId;
            outHitTime = kRealMax;
            return PWR_WalkFailed;
        }

        currentTriId = neighborTriId;
        ++numIterations;
    }

    outHitTriId = -1;
    outHitEdge = -1;
    outHitTime = kRealMax;
    return PWR_WalkFailed;
}

// label the connected parts of the mesh with consecutive part tags
void FloorMesh::setPartTags()
{
    std::vector<FloorTri *> unprocessed;
    for (int i = 0; i < getTriCount(); ++i)
    {
        FloorTri *tri = &getFloorTri(i);
        tri->setPartTag(-1);
        unprocessed.push_back(tri);
    }

    std::vector<FloorTri *> processing;
    int currentTag = 0;
    while (!unprocessed.empty())
    {
        FloorTri *currentTri = unprocessed.back();
        unprocessed.pop_back();
        if (currentTri->getPartTag() != -1)
            continue;

        processing.push_back(currentTri);
        while (!processing.empty())
        {
            FloorTri *tri = processing.back();
            processing.pop_back();
            if (tri->getPartTag() != -1)
                continue;
            tri->setPartTag(currentTag);
            const int neighborA = tri->getNeighborIndex(0);
            const int neighborB = tri->getNeighborIndex(1);
            const int neighborC = tri->getNeighborIndex(2);
            if (neighborA != -1)
                processing.push_back(&getFloorTri(neighborA));
            if (neighborB != -1)
                processing.push_back(&getFloorTri(neighborB));
            if (neighborC != -1)
                processing.push_back(&getFloorTri(neighborC));
        }
        ++currentTag;
    }
}

// a part count is the highest part tag plus one; no call or pointer reaches this function in the original client
int FloorMesh::getPartCount() const
{
    int highest = 0;
    for (int i = 0; i < getTriCount(); ++i)
    {
        const int tag = getFloorTri(i).getPartTag();
        if (tag > highest)
            highest = tag;
    }
    return highest + 1;
}

// y(x, z) = x * heightFunc.x + heightFunc.y + z * heightFunc.z per triangle
void FloorMesh::calcHeightFuncs()
{
    const int triCount = getTriCount();
    for (int i = 0; i < triCount; ++i)
    {
        FloorTri &tri = getFloorTri(i);
        const Vector a = getVertex(tri.getCornerIndex(0));
        const Vector n = tri.getNormal();
        if (n.y == 0.0f)
            continue;
        // 1 / n.y in a register; the plane distance (a.z n.z + a.x n.x) + a.y n.y
        const X87::Rounder q;
        const E inv = q.e(1.0) / n.y;
        const Vector heightFunc((-(q.e(n.x) * inv)).toFloat(), (((q.e(a.z) * n.z + q.e(a.x) * n.x) + q.e(a.y) * n.y) * inv).toFloat(),
                                (-(inv * n.z)).toFloat());
        tri.setHeightFunc(heightFunc);
    }
}

// does the segment lie on the polygon (three increasingly loose tests).
//   the plane is {poly[0], normalize((poly[1] - poly[0]) x (poly[2] - poly[0]))} built inline with Vector::operator-
//     zero-length normal;
//   - each test forms the first distance from the register differences, the second from the differences stored as floats, both
//     summed z, y, x (test 3: the second via Vector::magnitudeSquared, z, x, y) and compared as register values after fsqrt
//     (every step rounded to the precision control).
bool FloorMesh::matchSegmentToPoly(const Vector &a, const Vector &b, const VectorVector &polyVerts)
{
    // fsqrt((dz dz + dy dy) + dx dx) of the register differences p - r (every step rounded to the precision control)
    struct Dist
    {
        static double exact(const Vector &p, const Vector &r)
        {
            const X87::Rounder q;
            const E dx = q.e(p.x) - r.x, dy = q.e(p.y) - r.y, dz = q.e(p.z) - r.z;
            return q.sqrt((dz * dz + dy * dy) + dx * dx).v;
        }
        // the same with the differences stored as floats
        static double stored(const Vector &p, const Vector &r)
        {
            const X87::Rounder q;
            const float dx = (q.e(p.x) - r.x).toFloat(), dy = (q.e(p.y) - r.y).toFloat(), dz = (q.e(p.z) - r.z).toFloat();
            return q.sqrt((q.e(dz) * dz + q.e(dy) * dy) + q.e(dx) * dx).v;
        }
    };

    const X87::Rounder q;
    const Vector &p0 = polyVerts[0];
    const Vector e2(f(d(polyVerts[2].x) - p0.x), f(d(polyVerts[2].y) - p0.y), f(d(polyVerts[2].z) - p0.z));
    const Vector e1(f(d(polyVerts[1].x) - p0.x), f(d(polyVerts[1].y) - p0.y), f(d(polyVerts[1].z) - p0.z));
    Plane3d polyPlane;
    polyPlane.point = p0;
    // the cross product: each component's two products and difference in registers, stored as floats
    polyPlane.normal = Vector((q.e(e1.y) * e2.z - q.e(e1.z) * e2.y).toFloat(), (q.e(e1.z) * e2.x - q.e(e2.z) * e1.x).toFloat(),
                              (q.e(e1.x) * e2.y - q.e(e1.y) * e2.x).toFloat());
    polyPlane.normal.normalize();

    // 1: both ends project into the polygon and are less than 10 cm from its plane
    {
        const Vector a2 = Distance3d::ClosestPointPlane(a, polyPlane);
        const Vector b2 = Distance3d::ClosestPointPlane(b, polyPlane);
        if (a2.inPolygon(polyVerts) && b2.inPolygon(polyVerts))
        {
            if (Dist::exact(a2, a) < d(0.1f) && Dist::stored(b2, b) < d(0.1f))
                return true;
        }
    }

    // 2: both ends are within 5 cm of one polygon edge
    const int vertCount = static_cast<int>(polyVerts.size());
    for (int i = 0; i < vertCount; ++i)
    {
        const Segment3d s(polyVerts[static_cast<size_t>(i)], polyVerts[static_cast<size_t>((i + 1) % vertCount)]);
        const Vector a2 = Distance3d::ClosestPointSeg(a, s);
        const Vector b2 = Distance3d::ClosestPointSeg(b, s);
        if (Dist::exact(a2, a) < d(0.05f) && Dist::stored(b2, b) < d(0.05f))
            return true;
    }

    // 3: both ends are within 1 cm of the polygon
    const Vector a2 = Distance3d::ClosestPointPoly(a, polyVerts);
    const Vector b2 = Distance3d::ClosestPointPoly(b, polyVerts);
    if (!(Dist::stored(a2, a) < d(0.01f)))
        return false;
    const Vector db(f(d(b2.x) - b.x), f(d(b2.y) - b.y), f(d(b2.z) - b.z));
    // Vector::magnitudeSquared: (z z + x x) + y y in registers, then fsqrt
    return q.sqrt((q.e(db.z) * db.z + q.e(db.x) * db.x) + q.e(db.y) * db.y) < d(0.01f);
}

void FloorMesh::findAdjacentBoundaryEdges(const VectorVector &polyVerts, EdgeIdVec &outIds) const
{
    if (polyVerts.size() < 3)
        return;
    for (int currentTri = 0; currentTri < getTriCount(); ++currentTri)
    {
        const FloorTri &tri = getFloorTri(currentTri);
        const Triangle3d t = getTriangle(currentTri);
        for (int currentEdge = 0; currentEdge < 3; ++currentEdge)
        {
            if (tri.getNeighborIndex(currentEdge) != -1)
                continue;
            const Vector a = t.getCorner(currentEdge);
            const Vector b = t.getCorner(currentEdge + 1);
            if (matchSegmentToPoly(a, b, polyVerts))
                outIds.push_back(EdgeId(currentTri, currentEdge));
        }
    }
}

bool FloorMesh::flagPortalEdges(const VectorVector &portalVerts, int portalId)
{
    EdgeIdVec tempIds;
    findAdjacentBoundaryEdges(portalVerts, tempIds);
    for (size_t i = 0; i < tempIds.size(); ++i)
        getFloorTri(tempIds[i].first).setPortalId(tempIds[i].second, portalId);
    return !tempIds.empty();
}

// a locator that names a triangle has to lie under its position
bool FloorMesh::validate(const FloorLocator &loc) const
{
    if (loc.getId() == -1)
        return true;
    FloorLocator temp;
    return testIntersect(Line3d(loc.getPosition_l(), kNegY), loc.getId(), temp);
}

PathWalkResult FloorMesh::pathWalkCircle(const FloorLocator &startLoc, const Vector &delta, int ignoreTriId, int ignoreEdge, FloorLocator &result) const
{
    const float radius = startLoc.getRadius();
    const Vector begin = startLoc.getPosition_l();
    float hitTime = kRealMax;
    int hitId = -1;
    int hitEdgeId = -1;
    int centerTriId = -1;
    const PathWalkResult walkResult = pathWalkCircleGetIds(startLoc, delta, ignoreTriId, ignoreEdge, hitTime, hitId, hitEdgeId, centerTriId);

    if (walkResult == PWR_DoesntEnter)
    {
        const Vector end(f(d(begin.x) + delta.x), f(d(begin.y) + delta.y), f(d(begin.z) + delta.z));
        const FloorLocator endLoc(static_cast<const CollisionSurface *>(this), end, -1, 0.0f, radius);
        makeSuccessResult(endLoc, result);
        return walkResult;
    }
    if (walkResult == PWR_HitBeforeEnter)
    {
        makeHitResult2(begin, delta, centerTriId, hitId, hitEdgeId, hitTime, result);
        result.setRadius(radius);
        return walkResult;
    }
    if (walkResult == PWR_MissedStartTri || walkResult == PWR_CantEnter || walkResult == PWR_StartLocInvalid || walkResult == PWR_WalkFailed ||
        walkResult == PWR_HitPast)
    {
        makeFailureResult(result);
        result.setRadius(radius);
        return walkResult;
    }
    if (walkResult == PWR_HitEdge || walkResult == PWR_InContact)
    {
        makeHitResult2(begin, delta, centerTriId, hitId, hitEdgeId, hitTime, result);
        result.setRadius(radius);
        return walkResult;
    }
    if (walkResult == PWR_CenterHitEdge || walkResult == PWR_CenterInContact)
    {
        makeHitResult(begin, delta, hitId, hitEdgeId, hitTime, result);
        result.setRadius(radius);
        return walkResult;
    }
    if (walkResult == PWR_ExitedMesh || walkResult == PWR_HitPortalEdge)
    {
        makeExitResult(begin, delta, hitId, hitEdgeId, hitTime, result);
        result.setRadius(radius);
        return walkResult;
    }
    if (walkResult == PWR_WalkOk)
    {
        const Vector end(f(d(begin.x) + delta.x), f(d(begin.y) + delta.y), f(d(begin.z) + delta.z));
        const Line3d endLine(end, kNegY);
        FloorLocator dropLoc;
        if (centerTriId != -1)
        {
            if (!testIntersect(endLine, centerTriId, dropLoc))
            {
                makeFailureResult(result);
                result.setRadius(radius);
                return PWR_WalkFailed;
            }
        }
        dropLoc.setRadius(radius);
        makeSuccessResult(dropLoc, result);
        return walkResult;
    }
    makeFailureResult(result);
    result.setRadius(radius);
    return PWR_WalkFailed;
}

PathWalkResult FloorMesh::pathWalkCircleGetIds(const FloorLocator &inStartLoc, const Vector &delta, int ignoreTriId, int ignoreEdge, float &outHitTime,
                                               int &outHitTriId, int &outHitEdge, int &outCenterTriId) const
{
    FloorLocator startLoc = inStartLoc;

    const Vector begin = startLoc.getPosition_l();
    const Vector end(f(d(begin.x) + delta.x), f(d(begin.y) + delta.y), f(d(begin.z) + delta.z));
    const Line3d beginLine(begin, kNegY);
    const Ribbon3d pathRibbon(begin, end, kNegY);
    const Circle circle(begin, startLoc.getRadius());

    outHitTime = kRealMax;
    outHitTriId = -1;
    outHitEdge = -1;
    outCenterTriId = -1;

    // find the starting triangle if it is not known
    int startTriId = startLoc.getId();
    if (startTriId == -1)
    {
        const PathWalkResult entryResult = findStartingTri(startLoc, delta, true, startTriId);
        if (entryResult == PWR_DoesntEnter)
            return PWR_DoesntEnter;
        if (entryResult == PWR_CantEnter)
            return PWR_CantEnter;
        startLoc.setId(startTriId);
    }
    else
    {
        const Triangle3d startTri = getTriangle(startTriId);
        if (!::Overlap3d::TestLineTriSided(beginLine, startTri))
        {
            const int enterTriEdge = Collision3d::TestEntranceTri(pathRibbon, startTri);
            if (enterTriEdge == -1)
                return PWR_DoesntEnter;
            const FloorEdgeId id(startTriId, enterTriEdge);
            if (!canEnterEdge(startLoc, delta, id, true))
                return PWR_CantEnter;
        }
    }

    // when and where the centre of the circle leaves the floor
    float centerHitTime = kRealMax;
    int centerHitTriId = -1;
    int centerHitEdge = -1;
    const PathWalkResult centerWalkResult = pathWalkPoint(startLoc, delta, centerHitTriId, centerHitEdge, centerHitTime);
    if (centerWalkResult == PWR_MissedStartTri || centerWalkResult == PWR_CantEnter || centerWalkResult == PWR_WalkFailed ||
        centerWalkResult == PWR_StartLocInvalid)
        return centerWalkResult;
    if (centerWalkResult == PWR_InContact)
    {
        outHitTime = centerHitTime;
        outHitTriId = centerHitTriId;
        outHitEdge = centerHitEdge;
        outCenterTriId = centerHitTriId;
        return PWR_CenterInContact;
    }

    bool hitAnything = false;
    float circleHitTime = 1.0f;
    int circleHitTriId = -1;
    int circleHitEdge = -1;

    const int markValue = getTriMarkValue();
    FloorEdgeQueue unprocessed;
    unprocessed.push(EdgeQueueEntry(startTriId, 0.0f));
    const X87::Rounder q;

    while (!unprocessed.empty())
    {
        const int currentTriId = unprocessed.top().triId;
        unprocessed.pop();

        const FloorTri &currentTri = getFloorTri(currentTriId);
        if (currentTri.getMark() == markValue)
            continue;
        currentTri.setMark(markValue);

        for (int i = 0; i < 3; ++i)
        {
            if (ignoreTriId == currentTriId && ignoreEdge == i)
                continue;

            const Segment3d edge = triEdgeSegment(getTriangle(currentTriId), i);
            const Vector edgeDir = segmentDelta(edge);
            const Vector edgeNormal(edgeDir.z, 0.0f, -edgeDir.x);
            const Vector v(delta.x, 0.0f, delta.z);
            // v.x n.x + n.z v.z in registers (the y term is not formed)
            if (q.e(v.x) * edgeNormal.x + q.e(edgeNormal.z) * v.z > 0.0)
            {
                // moving away from the edge: ramp edges can only be hit from the front
                if (getFloorTri(currentTriId).getEdgeType(i) == FET_WallBase)
                    continue;
            }

            const Range hitRange = Intersect2d::IntersectCircleSeg(circle, v, edge);
            if (hitRange.isEmpty())
                continue;
            if (hitRange.getMax() < 0.0f)
                continue;
            if (hitRange.getMin() > circleHitTime)
                continue;
            if (centerWalkResult == PWR_ExitedMesh || centerWalkResult == PWR_HitPortalEdge || centerWalkResult == PWR_HitEdge)
            {
                if (hitRange.getMin() > centerHitTime)
                    continue;
            }

            const FloorEdgeId id(currentTriId, i);
            if (canExitEdge(startLoc, delta, id, true))
            {
                // crossable edge hit: the neighbour is the next triangle to look at
                const int neighbor = currentTri.getNeighborIndex(i);
                if (neighbor != -1)
                    unprocessed.push(EdgeQueueEntry(neighbor, hitRange.getMin()));
            }
            else
            {
                // v.z t stays in a register, v.y t and t v.x are stored as floats before the sums
                const float hitMin = hitRange.getMin();
                const E vzt = q.e(v.z) * hitMin;
                const float vyt = (q.e(v.y) * hitMin).toFloat();
                const float tvx = (q.e(hitMin) * v.x).toFloat();
                const Vector endPoint((q.e(tvx) + begin.x).toFloat(), (q.e(begin.y) + vyt).toFloat(), (vzt + begin.z).toFloat());
                const Vector contactPoint = Distance2d::ClosestPointSeg(endPoint, edge);
                // moving away from the contact point: no contact.  The contact normal (end - contact point, y 0)
                // stays in registers; (v.x n.x + v.z n.z) + v.y 0
                const E contactNormalZ = q.e(endPoint.z) - contactPoint.z;
                const E contactNormalX = q.e(endPoint.x) - contactPoint.x;
                if ((q.e(v.x) * contactNormalX + q.e(v.z) * contactNormalZ) + q.e(v.y) * 0.0 >= 0.0)
                    continue;
                if (hitRange.getMin() == hitRange.getMax())
                    continue;   // grazes one end of the segment
                if (hitRange.getMin() < 0.0f)
                {
                    // -(fsqrt((dz dz + dy dy) + dx dx) t) in registers
                    const E stepDistance = q.sqrt((q.e(delta.z) * delta.z + q.e(delta.y) * delta.y) + q.e(delta.x) * delta.x);
                    const E contactDistance = -(stepDistance * hitMin);
                    if (contactDistance < ConfigSharedCollision::getWallEpsilon())
                    {
                        circleHitTime = hitRange.getMin();
                        circleHitTriId = currentTriId;
                        circleHitEdge = i;
                        hitAnything = true;
                    }
                    else
                    {
                        continue;
                    }
                }
                else
                {
                    circleHitTime = hitRange.getMin();
                    circleHitTriId = currentTriId;
                    circleHitEdge = i;
                    hitAnything = true;
                }
            }
        }
    }

    if (hitAnything)
    {
        // fsqrt((dz dz + dx dx) + dy dy) t| in registers
        const E stepDistance = q.sqrt((q.e(delta.z) * delta.z + q.e(delta.x) * delta.x) + q.e(delta.y) * delta.y);
        const double contactDist = std::fabs((stepDistance * circleHitTime).v);
        if (circleHitTime < 0 && contactDist > ConfigSharedCollision::getWallEpsilon())
        {
            outHitTime = circleHitTime;
            outHitTriId = circleHitTriId;
            outHitEdge = circleHitEdge;
            outCenterTriId = startTriId;
            return PWR_HitPast;
        }
        if (contactDist <= ConfigSharedCollision::getWallEpsilon())
        {
            outHitTime = circleHitTime;
            outHitTriId = circleHitTriId;
            outHitEdge = circleHitEdge;
            outCenterTriId = startTriId;
            return PWR_InContact;
        }

        // the circle hits an edge during this step: walk the centre to the contact time
        const Vector newDelta(f(d(delta.x) * circleHitTime), f(d(delta.y) * circleHitTime), f(d(delta.z) * circleHitTime));
        int newCenterTriId = -1;
        int newCenterHitEdge = -1;
        float newCenterHitTime = kRealMax;
        const PathWalkResult result = pathWalkPoint(startLoc, newDelta, newCenterTriId, newCenterHitEdge, newCenterHitTime);
        if (result == PWR_HitEdge)
        {
            outHitTime = newCenterHitTime;
            outHitTriId = newCenterTriId;
            outHitEdge = newCenterHitEdge;
            outCenterTriId = newCenterTriId;
            return PWR_CenterHitEdge;
        }
        if (result == PWR_InContact)
        {
            outHitTime = newCenterHitTime;
            outHitTriId = newCenterTriId;
            outHitEdge = newCenterHitEdge;
            outCenterTriId = newCenterTriId;
            return PWR_CenterInContact;
        }
        if (result == PWR_DoesntEnter)
        {
            outHitTime = circleHitTime;
            outHitTriId = circleHitTriId;
            outHitEdge = circleHitEdge;
            outCenterTriId = -1;
            return PWR_HitBeforeEnter;
        }
        if (result != PWR_WalkOk)
            return PWR_WalkFailed;
        outHitTime = circleHitTime;
        outHitTriId = circleHitTriId;
        outHitEdge = circleHitEdge;
        outCenterTriId = newCenterTriId;
        return PWR_HitEdge;
    }

    if (centerWalkResult == PWR_HitEdge || centerWalkResult == PWR_InContact || centerWalkResult == PWR_ExitedMesh || centerWalkResult == PWR_HitPortalEdge)
    {
        outHitTime = centerHitTime;
        outHitTriId = centerHitTriId;
        outHitEdge = centerHitEdge;
        outCenterTriId = centerHitTriId;
        if (centerWalkResult == PWR_HitEdge)
            return PWR_CenterHitEdge;
        if (centerWalkResult == PWR_InContact)
            return PWR_CenterInContact;
        return centerWalkResult;
    }

    // the circle hits nothing and the centre stays on the floor
    outHitTime = kRealMax;
    outHitTriId = -1;
    outHitEdge = -1;
    outCenterTriId = centerHitTriId;
    return PWR_WalkOk;
}

bool FloorMesh::testAboveCrossables(const FloorLocator &testLoc) const
{
    const Vector offset(0.0f, kHopTolerance, 0.0f);
    const Vector p = testLoc.getOffsetPosition_l();
    const Circle circle(Vector(f(d(p.x) + offset.x), f(d(p.y) + offset.y), f(d(p.z) + offset.z)), f(d(testLoc.getRadius()) - kClearTolerance));
    const int edgeCount = static_cast<int>(m_crossableEdges->size());
    for (int i = 0; i < edgeCount; ++i)
    {
        const FloorEdgeId id = m_crossableEdges->at(static_cast<size_t>(i));
        if (getFloorTri(id.triId).isFallthrough())
            continue;
        const Segment3d edge = triEdgeSegment(getTriangle(id.triId), id.edgeId);
        if (FloorGeometry::Overlap3d::TestSegCircle_Below(edge, circle))
            return false;
    }
    return true;
}

bool FloorMesh::testAboveCrossables(const FloorLocator &testLoc, const Vector &inDelta) const
{
    const Vector delta(inDelta.x, 0.0f, inDelta.z);
    const Vector offset(0.0f, kHopTolerance, 0.0f);
    const Vector p = testLoc.getOffsetPosition_l();
    const Circle circle(Vector(f(d(p.x) + offset.x), f(d(p.y) + offset.y), f(d(p.z) + offset.z)), f(d(testLoc.getRadius()) - kClearTolerance));
    const int edgeCount = static_cast<int>(m_crossableEdges->size());
    for (int i = 0; i < edgeCount; ++i)
    {
        const FloorEdgeId id = m_crossableEdges->at(static_cast<size_t>(i));
        if (getFloorTri(id.triId).isFallthrough())
            continue;
        const Segment3d edge = triEdgeSegment(getTriangle(id.triId), id.edgeId);
        const Range hitRange = FloorGeometry::Intersect3d::IntersectCircleSeg_Below(circle, delta, edge);
        if (hitRange.isEmpty())
            continue;
        if (hitRange.getMin() <= 1.0f && hitRange.getMax() >= 0.0f)
            return false;
    }
    return true;
}

bool FloorMesh::testClear(const FloorLocator &inTestLoc) const
{
    FloorLocator testLoc = inTestLoc;
    attach(testLoc);
    const int startTriId = testLoc.getId();
    if (startTriId == -1)
        return true;

    const Circle testCircle(testLoc.getOffsetPosition_l(), testLoc.getRadius());
    const int markValue = getTriMarkValue();
    static std::deque<int> unprocessed;
    unprocessed.clear();
    unprocessed.push_back(startTriId);

    bool testedAboveCrossables = false;
    while (!unprocessed.empty())
    {
        const int currentTriId = unprocessed.front();
        unprocessed.pop_front();
        const FloorTri &currentTri = getFloorTri(currentTriId);
        if (currentTri.getMark() == markValue)
            continue;
        currentTri.setMark(markValue);

        for (int i = 0; i < 3; ++i)
        {
            const Segment3d edge = triEdgeSegment(getTriangle(currentTriId), i);
            if (!Overlap2d::TestSegCircle(edge, testCircle))
                continue;

            const FloorEdgeType type = currentTri.getEdgeType(i);
            if (type == FET_Crossable)
            {
                const int neighbor = currentTri.getNeighborIndex(i);
                if (neighbor != -1)
                    unprocessed.push_back(neighbor);
                continue;
            }
            if (type == FET_Uncrossable)
                return false;
            if (type == FET_WallBase)
            {
                // a wall base is blocked when the circle is under a crossable edge of a solid tri (tested once)
                if (testedAboveCrossables)
                    continue;
                if (!testAboveCrossables(testLoc))
                    return false;
                testedAboveCrossables = true;
            }
        }
    }
    return true;
}

bool FloorMesh::getClosestCollidableEdge(const FloorLocator &loc, int &outTriId, int &outEdgeId, float &outDist) const
{
    FloorLocator testLoc = loc;
    attach(testLoc);
    const int startTriId = testLoc.getId();
    if (startTriId == -1)
        return false;

    Circle testCircle(testLoc.getPosition_l(), testLoc.getRadius());
    int minTriId = -1;
    int minEdgeId = -1;

    const int markValue = getTriMarkValue();
    static std::deque<int> unprocessed;
    unprocessed.clear();
    unprocessed.push_back(startTriId);

    bool testedAboveCrossables = false;
    bool isAboveCrossables = false;
    while (!unprocessed.empty())
    {
        const int currentTriId = unprocessed.front();
        unprocessed.pop_front();
        const FloorTri &currentTri = getFloorTri(currentTriId);
        if (currentTri.getMark() == markValue)
            continue;
        currentTri.setMark(markValue);

        for (int i = 0; i < 3; ++i)
        {
            const Segment3d edge = triEdgeSegment(getTriangle(currentTriId), i);
            // the distance stays a register value (not stored as a float) for the comparison with the (float) radius
            const double distExact = Distance2d::DistancePointSeg(testCircle.getCenter(), edge);
            if (!(distExact < d(testCircle.getRadius())))
                continue;
            const float dist = f(distExact);

            const FloorEdgeType type = currentTri.getEdgeType(i);
            if (type == FET_Crossable)
            {
                const int neighbor = currentTri.getNeighborIndex(i);
                if (neighbor != -1)
                    unprocessed.push_back(neighbor);
            }
            else if (type == FET_Uncrossable)
            {
                testCircle.setRadius(dist);
                minTriId = currentTriId;
                minEdgeId = i;
            }
            else if (type == FET_WallBase)
            {
                if (testedAboveCrossables)
                    continue;
                isAboveCrossables = testAboveCrossables(testLoc);
                testedAboveCrossables = true;
                if (!isAboveCrossables)
                {
                    testCircle.setRadius(dist);
                    minTriId = currentTriId;
                    minEdgeId = i;
                }
            }
        }
    }

    if (minTriId != -1)
    {
        outTriId = minTriId;
        outEdgeId = minEdgeId;
        outDist = testCircle.getRadius();
        return true;
    }
    return false;
}

bool FloorMesh::testConnectable(const FloorLocator &locA, const FloorLocator &locB) const
{
    const Vector posA = locA.getPosition_l();
    const Vector posB = locB.getPosition_l();
    const Vector deltaA(f(d(posB.x) - posA.x), f(d(posB.y) - posA.y), f(d(posB.z) - posA.z));
    const Vector deltaB(f(d(posA.x) - posB.x), f(d(posA.y) - posB.y), f(d(posA.z) - posB.z));

    FloorLocator moveResultA;
    FloorLocator moveResultB;
    const PathWalkResult resultA = pathWalkCircle(locA, deltaA, -1, -1, moveResultA);
    const PathWalkResult resultB = pathWalkCircle(locB, deltaB, -1, -1, moveResultB);

    if (resultA == PWR_ExitedMesh || resultA == PWR_HitPortalEdge)
    {
        if (moveResultA.getTriId() != locB.getTriId())
            return false;
    }
    if (resultB == PWR_ExitedMesh || resultB == PWR_HitPortalEdge)
    {
        if (moveResultB.getTriId() != locA.getTriId())
            return false;
    }
    if (resultA != PWR_WalkOk && resultA != PWR_ExitedMesh && resultA != PWR_HitPortalEdge)
        return false;
    if (resultB != PWR_WalkOk && resultB != PWR_ExitedMesh && resultB != PWR_HitPortalEdge)
        return false;
    if (resultA == PWR_WalkOk && moveResultA.getId() != locB.getId())
        return false;
    if (resultB == PWR_WalkOk && moveResultB.getId() != locA.getId())
        return false;
    return true;
}

// random points on random triangles until one is clear (10 attempts)
bool FloorMesh::getGoodLocation(float radius, Vector &outLoc) const
{
    const int triCount = getTriCount();
    int attempts = 10;
    const X87::Rounder q;
    while (attempts)
    {
        // the global generator picks the triangle (the remainder of the division by the count) and two
        // barycentric weights: fild of the draw times the float 1/2^31; the second weight's register value goes into the sum
        const int triIndex = Random::random() % triCount;
        const Triangle3d tri = getTriangle(triIndex);

        const double kScale = d(4.656612873077393e-10f);
        float baryX = f(q.mul(static_cast<double>(Random::random()), kScale));
        const double baryYRegister = q.mul(static_cast<double>(Random::random()), kScale);
        float baryY = f(baryYRegister);
        if ((q.e(baryYRegister) + baryX).v > 1.0)
        {
            baryX = f(1.0 - d(baryX));
            baryY = f(1.0 - d(baryY));
        }

        // (c - a) * baryY and (b - a) * baryX with the x difference stored as a float, y and z in registers; the
        // (b - a) products are added to a first (z through its stored product), then the stored (c - a) products
        const Vector &a = tri.getCorner(0);
        const Vector &b = tri.getCorner(1);
        const Vector &c = tri.getCorner(2);
        const float acx = (q.e(c.x) - a.x).toFloat();
        const float aczScaled = ((q.e(c.z) - a.z) * baryY).toFloat();
        const float acyScaled = ((q.e(c.y) - a.y) * baryY).toFloat();
        const float acxScaled = (q.e(acx) * baryY).toFloat();
        const float abx = (q.e(b.x) - a.x).toFloat();
        const float abzScaled = ((q.e(b.z) - a.z) * baryX).toFloat();
        const E abyScaled = (q.e(b.y) - a.y) * baryX;
        const E abxScaled = q.e(abx) * baryX;
        const float pz = (q.e(abzScaled) + a.z).toFloat();
        const float py = (abyScaled + a.y).toFloat();
        const float px = (abxScaled + a.x).toFloat();
        const Vector point((q.e(px) + acxScaled).toFloat(), (q.e(py) + acyScaled).toFloat(), (q.e(pz) + aczScaled).toFloat());
        const FloorLocator testLoc(static_cast<const CollisionSurface *>(this), point, -1, 0.0f, radius);
        if (testClear(testLoc))
        {
            outLoc = point;
            return true;
        }
        --attempts;
    }
    return false;
}

int FloorMesh::getTriMarkValue() const { return m_triMarkCounter++; }

// the triangle edges without neighbours, sorted into the crossable / uncrossable / wall base lists
void FloorMesh::buildBoundaryEdgeList()
{
    m_crossableEdges->clear();
    m_uncrossableEdges->clear();
    m_wallBaseEdges->clear();
    m_wallTopEdges->clear();
    for (int i = 0; i < getTriCount(); ++i)
    {
        const FloorTri &tri = getFloorTri(i);
        for (int j = 0; j < 3; ++j)
        {
            if (tri.getNeighborIndex(j) == -1)
            {
                const FloorEdgeId id(i, j);
                switch (tri.getEdgeType(j))
                {
                case FET_Crossable:
                    m_crossableEdges->push_back(id);
                    break;
                case FET_Uncrossable:
                    m_uncrossableEdges->push_back(id);
                    break;
                case FET_WallBase:
                    m_wallBaseEdges->push_back(id);
                    break;
                default:
                    break;
                }
            }
        }
    }
}

bool FloorMesh::intersectEdge(const FloorLocator &startLoc, const Vector &delta, const FloorEdgeId &id, bool useRadius, bool testFront, FloorLocator &outLoc) const
{
    const Vector point = startLoc.getPosition_l();
    const Segment3d edge = triEdgeSegment(getTriangle(id.triId), id.edgeId);
    float hitTime;
    if (useRadius)
    {
        const Circle circle(point, startLoc.getRadius());
        const Range hitRange = Intersect2d::IntersectCircleSeg(circle, delta, edge);
        if (hitRange.isEmpty())
            return false;
        if (hitRange.getMax() < 0.0f)
            return false;
        if (hitRange.getMin() > 1.0f)
            return false;
        hitTime = hitRange.getMin();
    }
    else
    {
        float param = 0.0f;
        const Line3d moveLine(point, delta);
        hitTime = 0.0f;
        if (!Intersect2d::IntersectLineSeg(moveLine, edge, hitTime, param))
            return false;
        if (hitTime > 1.0f)
            return false;
        if (hitTime < 0.0f)
        {
            // -(fsqrt((dy dy + dx dx) + dz dz) t) in registers against the float 0.2f
            const X87::Rounder q;
            const E length = q.sqrt((q.e(delta.y) * delta.y + q.e(delta.x) * delta.x) + q.e(delta.z) * delta.z);
            if (-(length * hitTime) > d(0.2f))
                return false;
        }
    }

    // only the y component of delta x edgeDelta is formed, from the edge differences in registers
    const X87::Rounder q;
    const E edgeDeltaX = q.e(edge.getEnd().x) - edge.getBegin().x;
    const E edgeDeltaZ = q.e(edge.getEnd().z) - edge.getBegin().z;
    const E crossY = edgeDeltaX * delta.z - edgeDeltaZ * delta.x;
    if (testFront)
    {
        if (crossY < 0.0)
            return false;
    }
    else
    {
        if (crossY > 0.0)
            return false;
    }

    const Vector centerHitPos = pointAlong(point, delta, hitTime);
    const Vector crossPoint = Distance3d::ClosestPointYLine(edge, centerHitPos);
    // (centre y - cross point y) + the start offset
    const float offset = ((q.e(centerHitPos.y) - crossPoint.y) + startLoc.getOffset()).toFloat();
    const Vector newPos(centerHitPos.x, crossPoint.y, centerHitPos.z);

    outLoc = startLoc;
    outLoc.setTriId(id.triId);
    outLoc.setEdgeId(id.edgeId);
    outLoc.setPosition_l(newPos);
    outLoc.setOffset(offset);
    outLoc.setTime(hitTime);
    return true;
}

bool FloorMesh::intersectBoundary(const FloorLocator &startLoc, const Vector &delta, bool useRadius, FloorLocatorVec &results) const
{
    results.clear();
    bool result = false;
    result |= intersectBoundary(m_crossableEdges, startLoc, delta, useRadius, results);
    result |= intersectBoundary(m_wallBaseEdges, startLoc, delta, useRadius, results);
    return result;
}

bool FloorMesh::intersectBoundary(const FloorEdgeIdVec *edgeList, const FloorLocator &startLoc, const Vector &delta, bool useRadius, FloorLocatorVec &results) const
{
    bool hit = false;
    const int edgeCount = static_cast<int>(edgeList->size());
    for (int i = 0; i < edgeCount; ++i)
    {
        const FloorEdgeId &id = edgeList->at(static_cast<size_t>(i));
        const Vector v(delta.x, 0.0f, delta.z);
        FloorLocator hitLoc;
        if (intersectEdge(startLoc, v, id, useRadius, false, hitLoc))
        {
            hit = true;
            results.push_back(hitLoc);
        }
    }
    return hit;
}

bool FloorMesh::dropTest(const FloorLocator &testLoc, FloorLocator &outLoc) const
{
    return dropTest(testLoc, ConfigSharedCollision::getHopHeight(), outLoc);
}

bool FloorMesh::dropTest(const FloorLocator &testLoc, float hopHeight, FloorLocator &outLoc) const
{
    const Vector point = testLoc.getPosition_l();
    const Line3d line(point, kNegY);
    FloorLocator closestAbove;
    FloorLocator closestBelow;
    const float fallHeight = m_objectFloor ? kRealMax : 3.0f;

    // the drop direction points down, so the locator in front of the line is below and the one behind it is above
    if (findClosestPair(line, -1, closestBelow, closestAbove))
    {
        const float distBelow = std::fabs(closestBelow.getOffset());
        const float distAbove = std::fabs(closestAbove.getOffset());
        closestAbove.setSurface(this);
        closestBelow.setSurface(this);
        if (closestAbove.isAttached() && closestBelow.isAttached())
        {
            // test points on or slightly below the floor
            if (distAbove < distBelow && distAbove < 1.0f)
                outLoc = closestAbove;
            else
                outLoc = closestBelow;
        }
        else if (closestBelow.isAttached())
        {
            if (distBelow <= fallHeight)
                outLoc = closestBelow;
            else if (closestBelow.getFloorTri().isFallthrough())
                outLoc = closestBelow;
            else
                setInvalid(outLoc);
        }
        else if (closestAbove.isAttached())
        {
            if (distAbove <= hopHeight)
                outLoc = closestAbove;
            else if (closestAbove.getFloorTri().isFallthrough())
                outLoc = closestAbove;
            else
                setInvalid(outLoc);
        }
        else
        {
            setInvalid(outLoc);
        }
    }
    else
    {
        setInvalid(outLoc);
    }
    return outLoc.isAttached();
}

bool FloorMesh::dropTest(const FloorLocator &testLoc, int triID, FloorLocator &outLoc) const
{
    const Vector point = testLoc.getPosition_l();
    const Line3d line(point, kNegY);
    FloorLocator tempLoc;
    if (testIntersect(line, triID, tempLoc))
    {
        const float absDist = std::fabs(tempLoc.getOffset());
        if (absDist <= ConfigSharedCollision::getHopHeight())
        {
            outLoc = tempLoc;
            return true;
        }
    }
    return false;
}

bool FloorMesh::findEntrance(const FloorLocator &startLoc, const Vector &delta, bool useRadius, FloorLocator &outLoc) const
{
    static FloorLocatorVec results;
    results.clear();
    if (!intersectBoundary(startLoc, delta, useRadius, results))
        return false;

    float minDistA = kRealMax;   // distance from the boundary point to the start of the move
    float minDistB = kRealMax;   // distance from the boundary point to the X-Z cross point
    int minIndex = -1;
    const X87::Rounder q;
    const int resultCount = static_cast<int>(results.size());
    for (int i = 0; i < resultCount; ++i)
    {
        const FloorLocator &entryLoc = results[static_cast<size_t>(i)];
        const float hitTime = entryLoc.getTime();
        const Vector startOffsetPoint = startLoc.getOffsetPosition_l();
        const Vector hitPoint = entryLoc.getPosition_l();
        // distA is the register X-Z distance (z term first); the cross point keeps y and z in registers
        // (z uses the stored float product t * delta.z), only x is stored as a float; distB sums dz (register), dy, dx (floats)
        const E t = q.e(hitTime);
        const E tdx = t * delta.x, tdy = t * delta.y;
        const float crossTimesDz = (t * delta.z).toFloat();
        const float crossX = (tdx + startOffsetPoint.x).toFloat();
        const E crossY = q.e(startOffsetPoint.y) + tdy;
        const E crossZ = q.e(startOffsetPoint.z) + crossTimesDz;
        const E exA = q.e(hitPoint.x) - startOffsetPoint.x;
        const E ezA = q.e(hitPoint.z) - startOffsetPoint.z;
        const float distA = q.sqrt(ezA * ezA + exA * exA).toFloat();
        const float dxB = (q.e(hitPoint.x) - crossX).toFloat();
        const float dyB = (q.e(hitPoint.y) - crossY).toFloat();
        const E dzB = q.e(hitPoint.z) - crossZ;
        const float distB = q.sqrt((dzB * dzB + q.e(dyB) * dyB) + q.e(dxB) * dxB).toFloat();

        // an entrance has to be within half a metre of the earliest crossing and closer to the move segment (the sum of the float 0.5f
        // stays in a register; a NaN comparison keeps the entry)
        if (q.e(minDistA) + d(0.5f) <= d(distA))
            continue;
        if (distB >= minDistB)
            continue;

        const float offset = entryLoc.getOffset();
        const float hopHeight = -ConfigSharedCollision::getHopHeight();
        const float fallHeight = m_objectFloor ? kRealMax : 3.0f;
        const bool fallthrough = entryLoc.getFloorTri().isFallthrough();
        if (offset < hopHeight && !fallthrough)
            continue;   // crosses too far below a solid tri
        if (offset > fallHeight && !fallthrough)
            continue;   // crosses too far above a solid tri
        if (canEnterEdge(entryLoc))
        {
            minDistA = distA;
            minDistB = distB;
            minIndex = i;
        }
    }

    if (minIndex != -1)
    {
        outLoc = results[static_cast<size_t>(minIndex)];
        return true;
    }
    return false;
}

bool FloorMesh::getDistanceUncrossable2d(const Vector &v, float maxDistance, float &outDistance, FloorEdgeId &outEdgeId) const
{
    if (!m_uncrossableEdges)
        return false;
    const int count = static_cast<int>(m_uncrossableEdges->size());
    float minDistance = maxDistance;
    FloorEdgeId minId(-1, -1);
    for (int i = 0; i < count; ++i)
    {
        const FloorEdgeId &id = m_uncrossableEdges->at(static_cast<size_t>(i));
        const Segment3d edge = triEdgeSegment(getTriangle(id.triId), id.edgeId);
        // the register distance (not stored as a float) is compared with the (float) minimum so far
        const double distExact = Distance2d::DistancePointSeg(v, edge);
        if (distExact < d(minDistance))
        {
            minDistance = f(distExact);
            minId = id;
        }
    }
    if (minDistance != maxDistance)
    {
        outDistance = minDistance;
        outEdgeId = minId;
        return true;
    }
    return false;
}
