// TriangleCandidateTree.h -- [ClientImprovements] fastCollision: a conservative bounding volume tree over the triangles of one
// collision triangle list, answering "which triangles could the exact segment test report as hit?" so the exact test runs only on those, in their original order.
//
// The exact test the tree serves (ShaderPrimitiveSetTemplate.cpp collideTriangle and its x87 chain) reports a hit point H only when
//   (1) H = lerp(start, current end, t) with t in [0, 1] (Plane::findIntersection): H lies within eps * (|start| + 3 t |segment|) of the segment
//       point at t (the rounding of the lerp);
//   (2) H is within eps * (5 |vertex| + 6 |start| + 5 t (|end| + |segment|)) of the plane of the stored triangle normal through p0 (the rounding of the two plane
//       distances, of their ratio and of the lerp: the error of the start's distance weighs (1 - t), the end's t);
//   (3) H passes Vector::inPolygon, the three "same side of the edge" tests, which accept the infinite prism over the triangle; with rounding they
//       accept points outside the prism only within a distance that grows as the triangle gets thinner.
// (eps = 2^-24, the float rounding; at the 53 bit precision control the intermediates are only more exact.)  For a "regular" triangle -- finite, not degenerate,
// min altitude / longest edge (rho) >= ~0.01, stored normal within 1.5e-4 rad of the true one -- (2) and (3) put H inside the triangle's axis aligned box inflated
// by
//   margin(triangle) = L * (0.05 + 2c / (rho^2 / 2 - c)) + L * 1.5e-4,    c = 1.2e-5 (200 float epsilons: about 7x the worst case error of the same side test)
// plus, together with (1), the pad of the segment at parameter t
//   pad(t) = 3e-5 * (max |vertex|_1 + |start|_1 + t * (|end|_1 + |end - start|_1)) + 1e-6       (about 80x the rounding of (1) and (2))
// The pad grows along the segment, so a box is tested twice: with pad(1), which gives the last parameter t1 at which the segment can be in the widened box, and
// then with pad(t1) <= pad(1) (a hit in the box needs t <= t1, and pad(t) <= pad(t1)).  A segment that misses a box so can hit none of the triangles in it.  The
// same bounds hold for the shorter segments the exact loop tests after a hit (start .. the hit, which lies on the queried segment within the rounding of (1)).
// Triangles that are not regular (slivers, degenerate or non-finite corners, a stored normal that does not match the corners) are never ruled out: they are
// candidates of every query.  The exact test of the skipped triangles would have returned false without touching the result, and the candidates are returned in
// ascending order, so running the exact test on them alone gives the result of the full loop bit for bit (the order matters: each test clips the segment to the
// nearest hit so far).
#ifndef SWG_SHARED_COLLISION_FASTCOLLISION_TRIANGLECANDIDATETREE_H
#define SWG_SHARED_COLLISION_FASTCOLLISION_TRIANGLECANDIDATETREE_H

#include "Vector.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class TriangleCandidateTree
{
public:
    // the classification of one triangle (test support and the tree's build)
    struct TriangleBounds
    {
        bool regular = false;       // false: a candidate of every query
        double lo[3] = {};          // the inflated box (regular triangles)
        double hi[3] = {};
        double margin = 0.0;
        double rho = 0.0;           // min altitude / longest edge
    };
    static TriangleBounds classify(const Vector &p0, const Vector &p1, const Vector &p2, const Vector &planeNormal);

    // the query pad of a segment, pad(t) = base + slope * t: base = 3e-5 * (meshMagnitude + |start|_1) + 1e-6, slope = 3e-5 * (|end|_1 + |end - start|_1); false
    // when a coordinate is not finite or the magnitudes are huge
    struct Pad
    {
        double base = 0.0;
        double slope = 0.0;
    };
    static bool queryPad(const Vector &start, const Vector &end, double meshMagnitude, Pad &pad);

    TriangleCandidateTree() = default;

    // corners: 3 per triangle, the positions the exact test uses (in its corner order); planeNormals: the normal the exact test builds the triangle's plane from
    // (one per triangle, any length).  Triangle i of the input is candidate i of the queries.
    void build(const Vector *corners, const Vector *planeNormals, int triangleCount);

    // true: `candidates` (cleared first) lists, in ascending order, every triangle the exact test could report as hit for a segment start..e with e on
    // start..end.  false: the tree cannot answer for this segment (a coordinate is not finite, or huge): every triangle must be tested.
    bool query(const Vector &start, const Vector &end, std::vector<int> &candidates) const;

    int    getTriangleCount() const { return m_triangleCount; }
    int    getAlwaysTestedCount() const { return static_cast<int>(m_always.size()); }
    size_t getMemory() const;

private:
    struct Box
    {
        float lo[3];
        float hi[3];
    };

    // count > 0: a leaf of the triangles m_order[start .. start + count) (their boxes m_boxes[start ..]); count == 0: an inner node, left child = this + 1,
    // right child = start
    struct Node
    {
        Box box;
        int32_t start;
        int32_t count;
    };

    struct BuildItem
    {
        double lo[3];
        double hi[3];
        double centre[3];
        int32_t triangle;
    };

    int buildNode(std::vector<BuildItem> &items, size_t first, size_t last);

    std::vector<Node>    m_nodes;
    std::vector<int32_t> m_order;      // the regular triangles in leaf order
    std::vector<Box>     m_boxes;      // their inflated boxes, in the same order
    std::vector<int32_t> m_always;     // the other triangles, ascending
    double               m_meshMagnitude = 0.0;   // max |x| + |y| + |z| of the corners
    int                  m_triangleCount = 0;
};

#endif
