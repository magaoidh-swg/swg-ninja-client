// CollisionMesh.cpp -- see CollisionMesh.h.
#include "CollisionMesh.h"

#include "BoxTree.h"
#include "Fatal.h"
#include "TriangleTests.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const X87::Ext &v) { return v.toFloat(); }   // fstp dword of an x87 register value
}

CollisionMesh::CollisionMesh()
    : m_id(0), m_version(1), m_boxTree(nullptr), m_extent(nullptr), m_boundsDirty(true)
{
    m_extent = new SimpleExtent(MultiShape(AxialBox()));
}

CollisionMesh::~CollisionMesh()
{
    delete m_boxTree;
    m_boxTree = nullptr;
    delete m_extent;
    m_extent = nullptr;
}

const Transform &CollisionMesh::getTransform_o2p() const
{
    return Transform::identity;
}

const Transform &CollisionMesh::getTransform_o2w() const
{
    return Transform::identity;
}

float CollisionMesh::getScale() const
{
    return 1.0f;
}

const BaseExtent *CollisionMesh::getExtent_l() const
{
    return m_extent;
}

const BaseExtent *CollisionMesh::getExtent_p() const
{
    return m_extent;
}

void CollisionMesh::clear()
{
    delete m_boxTree;
    m_boxTree = nullptr;
}

// welds identical / nearly identical vertices: every vertex that coincides (exactly, or within 1e-13) with an earlier
// surviving vertex is replaced by it in the triangles; unused vertices stay in the mesh (FloorMesh::sweep removes them afterwards)
void CollisionMesh::merge()
{
    const int vertexCount = getVertexCount();
    const int triCount = getTriCount();
    std::vector<int> remap(static_cast<size_t>(vertexCount > 0 ? vertexCount : 0));
    for (int i = 0; i < vertexCount; ++i)
        remap[static_cast<size_t>(i)] = i;

    for (int a = 0; a < vertexCount; ++a)
    {
        if (remap[static_cast<size_t>(a)] != a)
            continue;
        for (int b = a + 1; b < vertexCount; ++b)
        {
            const Vector &va = getVertex(a);
            const Vector &vb = getVertex(b);
            if (va.x == vb.x && va.y == vb.y && va.z == vb.z)
            {
                remap[static_cast<size_t>(b)] = a;
            }
            else
            {
                // magnitudeBetweenSquared: z term first, then y, then x, in extended precision
                const double dx = static_cast<double>(va.x) - vb.x;
                const double dy = static_cast<double>(va.y) - vb.y;
                const double dz = static_cast<double>(va.z) - vb.z;
                const double distance = std::sqrt((dz * dz + dy * dy) + dx * dx);
                if (distance <= static_cast<double>(1e-13f))
                    remap[static_cast<size_t>(b)] = a;
            }
        }
    }

    for (int t = 0; t < triCount; ++t)
    {
        const IndexedTri &tri = getIndexedTri(t);
        IndexedTri mapped;
        mapped.m_indices[0] = remap[static_cast<size_t>(tri.m_indices[0])];
        mapped.m_indices[1] = remap[static_cast<size_t>(tri.m_indices[1])];
        mapped.m_indices[2] = remap[static_cast<size_t>(tri.m_indices[2])];
        setIndexedTri(t, mapped);
    }
    setBoundsDirty(true);
}

// removes the degenerate triangles (area below 1e-6); returns how many were removed
int CollisionMesh::scrub()
{
    std::vector<int> degenerate;
    const int triCount = getTriCount();
    for (int t = 0; t < triCount; ++t)
        if (getTriangle(t).isDegenerate())
            degenerate.push_back(t);
    const int removed = static_cast<int>(degenerate.size());
    deleteTris(degenerate);
    setBoundsDirty(true);
    return removed;
}
// the bounds extent becomes the axis aligned box of all vertices
void CollisionMesh::calcBounds() const
{
    AxialBox box;
    for (int i = 0; i < getVertexCount(); ++i)
        box.add(getVertex(i));
    m_extent->setShape(MultiShape(box));
    setBoundsDirty(false);
}

bool CollisionMesh::getBoundsDirty() const
{
    return m_boundsDirty;
}

// going from dirty to clean runs finalizeData (SimpleCollisionMesh rebuilds its CollisionBuckets there)
void CollisionMesh::setBoundsDirty(bool dirty) const
{
    const bool becameClean = m_boundsDirty && !dirty;
    m_boundsDirty = dirty;
    if (becameClean)
        const_cast<CollisionMesh *>(this)->finalizeData();
}

AxialBox CollisionMesh::getBoundingABox() const
{
    if (m_boundsDirty)
        calcBounds();
    return m_extent->getShape().getAxialBox();
}

Sphere CollisionMesh::getBoundingSphere() const
{
    if (m_boundsDirty)
        calcBounds();
    return m_extent->getShape().getBoundingSphere();
}

// vertices of the source mesh are scaled, transformed and stored into this mesh.  The scaled vertex and
// every product and partial sum stay x87 register values, rounded to the precision control (X87::Ext, 24 bits in the retail client's
// collision update, identity at 53); only the transformed vertex is stored as a float.
void CollisionMesh::transform(const CollisionMesh *sourceMesh, const Transform &tform, float scale)
{
    typedef X87::Ext E;
    const X87::Rounder q;
    const float (&m)[3][4] = tform.matrix;
    for (int i = 0; i < sourceMesh->getVertexCount(); ++i)
    {
        const Vector &v = sourceMesh->getVertex(i);
        const E A = q.e(scale) * v.x, B = q.e(scale) * v.y, C = q.e(scale) * v.z;
        const Vector t(f(((C * m[0][2] + B * m[0][1]) + A * m[0][0]) + m[0][3]),
                       f(((B * m[1][1] + C * m[1][2]) + A * m[1][0]) + m[1][3]),
                       f(((B * m[2][1] + C * m[2][2]) + A * m[2][0]) + m[2][3]));
        setVertex(i, t);
    }
    setBoundsDirty(true);
}

bool CollisionMesh::hasBoxTree() const
{
    return m_boxTree != nullptr;
}

// one box per triangle (grown by 0.01), then BoxTree::build.  No arithmetic of its own: the tree it builds
// depends on the merge volumes of BoxTree's findClosestPair, which round to the precision control (BoxTree.cpp).
void CollisionMesh::buildBoxTree()
{
    std::vector<AxialBox> boxes;
    boxes.reserve(static_cast<size_t>(getTriCount()));
    for (int i = 0; i < getTriCount(); ++i)
    {
        const Triangle3d tri = getTriangle(i);
        AxialBox box(tri.getCorner(0), tri.getCorner(1));
        box.add(tri.getCorner(2));
        boxes.push_back(BoxTree::grow(box, 0.01f));
    }
    delete m_boxTree;
    m_boxTree = new BoxTree();
    m_boxTree->build(boxes);
}

// nearest front-facing triangle along the normalised direction of the segment; surfaceNormal is the triangle normal,
// time the hit distance divided by the segment length (fraction of the segment).  The segment length (the three
// fsub, ((dz*dz + dy*dy) + dx*dx), fsqrt) stays in a register and divides the hit distance (fdivr), every step rounded to the precision control
// (X87::Ext: 24 bits in the retail client's collision update, identity at 53); the quotient is stored as a float.
bool CollisionMesh::intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    Vector delta(f(static_cast<double>(end.x) - begin.x), f(static_cast<double>(end.y) - begin.y), f(static_cast<double>(end.z) - begin.z));
    if (!delta.normalize())
        return false;
    const Ray3d ray(begin, delta);

    float bestTime = SharedMath::REAL_MAX;
    int bestTri = -1;
    bool found = false;
    const int triCount = getTriCount();
    for (int i = 0; i < triCount; ++i)
    {
        const Triangle3d tri = getTriangle(i);
        Vector point(0.0f, 0.0f, 0.0f);
        float t;
        if (Intersect3d::IntersectRayTriSided(ray, tri, point, t))
        {
            if (t < bestTime)
            {
                bestTime = t;
                bestTri = i;
            }
            found = true;
        }
    }
    if (!found)
        return false;
    if (surfaceNormal)
        *surfaceNormal = getTriangle(bestTri).getNormal();
    if (time)
    {
        typedef X87::Ext E;
        const X87::Rounder q;
        const E dx = q.e(end.x) - begin.x;
        const E dy = q.e(end.y) - begin.y;
        const E dz = q.e(end.z) - begin.z;
        *time = f(q.e(bestTime) / q.sqrt((dz * dz + dy * dy) + dx * dx));
    }
    return true;
}

namespace
{
    // Range::enclose(float)
    Range encloseValue(const Range &range, float value)
    {
        if (range.getMax() < range.getMin())
            return Range(value, value);
        const float newMax = (range.getMax() < value) ? value : range.getMax();
        const float newMin = (range.getMin() <= value) ? range.getMin() : value;
        return Range(newMin, newMax);
    }

    // shared body: the triangles come from the box tree overlap query when there is a box
    // tree, otherwise all triangles are tried; every hit time is enclosed into the result range.
    template <class Shape, class Overlap, class TriTest>
    Range intersectRangeImpl(const CollisionMesh *mesh, const Shape &shape, Overlap overlap, TriTest triTest)
    {
        Range range = RangeConstants::empty();
        const BoxTree *tree = mesh->getBoxTree();
        if (tree)
        {
            std::vector<int> ids;
            overlap(tree, shape, ids);
            for (size_t i = 0; i < ids.size(); ++i)
            {
                const Triangle3d tri = mesh->getTriangle(ids[i]);
                Vector point(0.0f, 0.0f, 0.0f);
                float t;
                if (triTest(shape, tri, point, t))
                    range = encloseValue(range, t);
            }
        }
        else
        {
            const int triCount = mesh->getTriCount();
            for (int i = 0; i < triCount; ++i)
            {
                const Triangle3d tri = mesh->getTriangle(i);
                Vector point(0.0f, 0.0f, 0.0f);
                float t;
                if (triTest(shape, tri, point, t))
                    range = encloseValue(range, t);
            }
        }
        return range;
    }
}

Range CollisionMesh::intersectRange(const Line3d &line) const
{
    return intersectRangeImpl(
        this, line, [](const BoxTree *tree, const Line3d &s, std::vector<int> &ids) { tree->testOverlap(s, ids); },
        [](const Line3d &s, const Triangle3d &tri, Vector &point, float &t) { return Intersect3d::IntersectLineTriUnsided(s, tri, point, t); });
}

Range CollisionMesh::intersectRange(const Ray3d &ray) const
{
    return intersectRangeImpl(
        this, ray, [](const BoxTree *tree, const Ray3d &s, std::vector<int> &ids) { tree->testOverlap(s, ids); },
        [](const Ray3d &s, const Triangle3d &tri, Vector &point, float &t) { return Intersect3d::IntersectRayTriUnsided(s, tri, point, t); });
}

Range CollisionMesh::intersectRange(const Segment3d &segment) const
{
    return intersectRangeImpl(
        this, segment, [](const BoxTree *tree, const Segment3d &s, std::vector<int> &ids) { tree->testOverlap(s, ids); },
        [](const Segment3d &s, const Triangle3d &tri, Vector &point, float &t) { return Intersect3d::IntersectSegTriUnsided(s, tri, point, t); });
}


// ----------------------------------------------------------------------------------------------------------------
// single triangle queries

// front facing hits only
bool CollisionMesh::testIntersect(const Line3d &line, int triId) const { return Overlap3d::TestLineTriSided(line, getTriangle(triId)); }
bool CollisionMesh::testIntersect(const Ray3d &ray, int triId) const { return Overlap3d::TestRayTriSided(ray, getTriangle(triId)); }
bool CollisionMesh::testIntersect(const Segment3d &segment, int triId) const { return Overlap3d::TestSegTriSided(segment, getTriangle(triId)); }
// either side
bool CollisionMesh::testIntersectUnsided(const Line3d &line, int triId) const { return Overlap3d::TestLineTriUnsided(line, getTriangle(triId)); }
bool CollisionMesh::testIntersectUnsided(const Ray3d &ray, int triId) const { return Overlap3d::TestRayTriUnsided(ray, getTriangle(triId)); }
bool CollisionMesh::testIntersectUnsided(const Segment3d &segment, int triId) const { return Overlap3d::TestSegTriUnsided(segment, getTriangle(triId)); }

void CollisionMesh::makeResult(bool, int id, const Vector &pos, float param, ContactPoint &result) const
{
    result = ContactPoint(this, pos, id, param);
}

void CollisionMesh::makeResult(bool, int id, const Vector &pos, float param, LineIntersectResult &result) const
{
    result.m_hit = true;
    result.m_param = param;
    result.m_contact = ContactPoint(this, pos, id, param);
}

void CollisionMesh::makeResult(bool hit, int, const Vector &, float, bool &result) const
{
    result = hit;
}

// the original returns a static vector shared by all meshes
std::vector<int> &CollisionMesh::getTempResultVector() const
{
    static std::vector<int> s_temp;
    return s_temp;
}

// clear, reserve getVertexCount (slot 14) entries, push_back getVertex (slot 15) of each (the vector code is inlined; the STL helpers
// nearby belong to findClosestPair and to the vector<LineIntersectResult> of intersectAll, not to these two functions)
void CollisionMesh::getVertexList(std::vector<Vector> &out) const
{
    const int count = getVertexCount();
    out.clear();
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
        out.push_back(getVertex(i));
}

// clear, reserve 3 * getTriCount (slot 17), push_back the three indices of getIndexedTri (slot 18) of each triangle
void CollisionMesh::getIndexList(std::vector<int> &out) const
{
    const int count = getTriCount();
    out.clear();
    out.reserve(static_cast<size_t>(count) * 3);
    for (int i = 0; i < count; ++i)
    {
        const IndexedTri &tri = getIndexedTri(i);
        out.push_back(tri.m_indices[0]);
        out.push_back(tri.m_indices[1]);
        out.push_back(tri.m_indices[2]);
    }
}

namespace
{
    // the six triangle intersection functions used by the single triangle queries: Intersect3d::Intersect<Shape>Tri<Sided|Unsided>
    inline bool hitTriSided(const Line3d &s, const Triangle3d &t, Vector &p, float &f) { return Intersect3d::IntersectLineTriSided(s, t, p, f); }
    inline bool hitTriSided(const Ray3d &s, const Triangle3d &t, Vector &p, float &f) { return Intersect3d::IntersectRayTriSided(s, t, p, f); }
    inline bool hitTriSided(const Segment3d &s, const Triangle3d &t, Vector &p, float &f) { return Intersect3d::IntersectSegTriSided(s, t, p, f); }
    inline bool hitTriUnsided(const Line3d &s, const Triangle3d &t, Vector &p, float &f) { return Intersect3d::IntersectLineTriUnsided(s, t, p, f); }
    inline bool hitTriUnsided(const Ray3d &s, const Triangle3d &t, Vector &p, float &f) { return Intersect3d::IntersectRayTriUnsided(s, t, p, f); }
    inline bool hitTriUnsided(const Segment3d &s, const Triangle3d &t, Vector &p, float &f) { return Intersect3d::IntersectSegTriUnsided(s, t, p, f); }

    inline bool sidedTest(const Line3d &s, const Triangle3d &t) { return Overlap3d::TestLineTriSided(s, t); }
    inline bool sidedTest(const Ray3d &s, const Triangle3d &t) { return Overlap3d::TestRayTriSided(s, t); }
    inline bool sidedTest(const Segment3d &s, const Triangle3d &t) { return Overlap3d::TestSegTriSided(s, t); }

    // CollisionMesh::testIntersect(shape, triId, result): intersect the triangle, build the result on a hit
    template <class Shape, class Result>
    bool intersectTriangle(const CollisionMesh *mesh, const Shape &shape, int triId, Result &out, bool sided)
    {
        Vector point(0.0f, 0.0f, 0.0f);
        float t;
        const Triangle3d tri = mesh->getTriangle(triId);
        const bool hit = sided ? hitTriSided(shape, tri, point, t) : hitTriUnsided(shape, tri, point, t);
        if (hit)
            mesh->makeResult(hit, triId, point, t, out);
        return hit;
    }

    // the triangle ids to try: the box tree overlap query when there is a tree, otherwise every triangle
    template <class Shape>
    void candidateTriangles(const CollisionMesh *mesh, const Shape &shape, std::vector<int> &ids, bool &usedTree)
    {
        ids.clear();
        const BoxTree *tree = mesh->getBoxTree();
        usedTree = tree != nullptr;
        if (tree)
            tree->testOverlap(shape, ids);
    }

    template <class Shape>
    bool testIntersectWhole(const CollisionMesh *mesh, const Shape &shape)
    {
        std::vector<int> &ids = mesh->getTempResultVector();
        bool usedTree;
        candidateTriangles(mesh, shape, ids, usedTree);
        if (!usedTree)
        {
            const int count = mesh->getTriCount();
            for (int i = 0; i < count; ++i)
                if (sidedTest(shape, mesh->getTriangle(i)))
                    return true;
            return false;
        }
        for (size_t i = 0; i < ids.size(); ++i)
            if (sidedTest(shape, mesh->getTriangle(ids[i])))
                return true;
        return false;
    }

    template <class Shape>
    bool intersectAnyWhole(const CollisionMesh *mesh, const Shape &shape, ContactPoint &out)
    {
        std::vector<int> &ids = mesh->getTempResultVector();
        bool usedTree;
        candidateTriangles(mesh, shape, ids, usedTree);
        if (!usedTree)
        {
            const int count = mesh->getTriCount();
            for (int i = 0; i < count; ++i)
            {
                Vector point(0.0f, 0.0f, 0.0f);
                float t;
                if (hitTriSided(shape, mesh->getTriangle(i), point, t))
                {
                    mesh->makeResult(true, i, point, t, out);
                    return true;
                }
            }
            return false;
        }
        for (size_t k = 0; k < ids.size(); ++k)
        {
            Vector point(0.0f, 0.0f, 0.0f);
            float t;
            if (hitTriSided(shape, mesh->getTriangle(ids[k]), point, t))
            {
                mesh->makeResult(true, ids[k], point, t, out);
                return true;
            }
        }
        return false;
    }

    template <class Shape>
    int intersectAllWhole(const CollisionMesh *mesh, const Shape &shape, std::vector<LineIntersectResult> &results)
    {
        std::vector<int> &ids = mesh->getTempResultVector();
        bool usedTree;
        candidateTriangles(mesh, shape, ids, usedTree);
        int hits = 0;
        LineIntersectResult result;
        if (!usedTree)
        {
            const int count = mesh->getTriCount();
            for (int i = 0; i < count; ++i)
                if (intersectTriangle(mesh, shape, i, result, true))
                {
                    results.push_back(result);
                    ++hits;
                }
            return hits;
        }
        for (size_t k = 0; k < ids.size(); ++k)
        {
            Vector point(0.0f, 0.0f, 0.0f);
            float t;
            if (hitTriSided(shape, mesh->getTriangle(ids[k]), point, t))
            {
                mesh->makeResult(true, ids[k], point, t, result);
                results.push_back(result);
                ++hits;
            }
        }
        return hits;
    }
}

// triangle id + ContactPoint
bool CollisionMesh::testIntersect(const Line3d &line, int triId, ContactPoint &out) const { return intersectTriangle(this, line, triId, out, true); }
bool CollisionMesh::testIntersect(const Ray3d &ray, int triId, ContactPoint &out) const { return intersectTriangle(this, ray, triId, out, true); }
bool CollisionMesh::testIntersect(const Segment3d &segment, int triId, ContactPoint &out) const { return intersectTriangle(this, segment, triId, out, true); }
bool CollisionMesh::testIntersectUnsided(const Line3d &line, int triId, ContactPoint &out) const { return intersectTriangle(this, line, triId, out, false); }
bool CollisionMesh::testIntersectUnsided(const Ray3d &ray, int triId, ContactPoint &out) const { return intersectTriangle(this, ray, triId, out, false); }
bool CollisionMesh::testIntersectUnsided(const Segment3d &segment, int triId, ContactPoint &out) const { return intersectTriangle(this, segment, triId, out, false); }

// triangle id + LineIntersectResult
bool CollisionMesh::testIntersect(const Line3d &line, int triId, LineIntersectResult &out) const { return intersectTriangle(this, line, triId, out, true); }
bool CollisionMesh::testIntersect(const Ray3d &ray, int triId, LineIntersectResult &out) const { return intersectTriangle(this, ray, triId, out, true); }
bool CollisionMesh::testIntersect(const Segment3d &segment, int triId, LineIntersectResult &out) const { return intersectTriangle(this, segment, triId, out, true); }

// whole mesh
bool CollisionMesh::testIntersect(const Line3d &line) const { return testIntersectWhole(this, line); }
bool CollisionMesh::testIntersect(const Ray3d &ray) const { return testIntersectWhole(this, ray); }
bool CollisionMesh::testIntersect(const Segment3d &segment) const { return testIntersectWhole(this, segment); }
bool CollisionMesh::intersectAny(const Line3d &line, ContactPoint &out) const { return intersectAnyWhole(this, line, out); }
bool CollisionMesh::intersectAny(const Ray3d &ray, ContactPoint &out) const { return intersectAnyWhole(this, ray, out); }
bool CollisionMesh::intersectAny(const Segment3d &segment, ContactPoint &out) const { return intersectAnyWhole(this, segment, out); }
int CollisionMesh::intersectAll(const Line3d &line, std::vector<LineIntersectResult> &results) const { return intersectAllWhole(this, line, results); }
int CollisionMesh::intersectAll(const Ray3d &ray, std::vector<LineIntersectResult> &results) const { return intersectAllWhole(this, ray, results); }
int CollisionMesh::intersectAll(const Segment3d &segment, std::vector<LineIntersectResult> &results) const { return intersectAllWhole(this, segment, results); }

// bounds tests against the bounding box of the mesh
bool CollisionMesh::testBounds(const Line3d &line) const { return BoxTree::overlapLineBox(line, getBoundingABox()); }
bool CollisionMesh::testBounds(const Segment3d &segment) const { return BoxTree::overlapSegmentBox(segment, getBoundingABox()); }
bool CollisionMesh::testBounds(const Ray3d &ray) const { return BoxTree::overlapRayBox(ray, getBoundingABox()); }
