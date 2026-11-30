// TriangleCandidateTree.cpp -- see TriangleCandidateTree.h.
#include "TriangleCandidateTree.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    // the error constant of the same side tests (Vector::inPolygon): 200 float epsilons, about 7x the worst case bound of the computed
    // cross(b - a, p - a) . cross(b - a, q - a) (each operand and product rounded to float, see the header)
    const double cs_sameSideError = 1.2e-5;
    // the angle between the stored plane normal and the corners' normal a regular triangle may have (cos >= 1 - 1.1e-8: about 1.48e-4 rad)
    const double cs_normalCosine = 1.0 - 1.1e-8;
    const double cs_normalAngle = 1.5e-4;
    // the coordinates a regular triangle and a query may have (beyond: every triangle is tested)
    const double cs_coordinateLimit = 1.0e9;
    const double cs_queryLimit = 1.0e12;
    // the segment pad: 3e-5 of the magnitudes, about 80x the rounding of the plane distances, of t and of the lerp (at most 6 float epsilons per magnitude)
    const double cs_padScale = 3.0e-5;
    const double cs_padFloor = 1.0e-6;
    const int cs_leafSize = 4;
    const int cs_stackDepth = 64;

    inline bool finite(double v) { return v - v == 0.0; }
    inline double length(const double v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
    inline double magnitude1(const Vector &v) { return std::fabs(static_cast<double>(v.x)) + std::fabs(static_cast<double>(v.y)) + std::fabs(static_cast<double>(v.z)); }

    // a float at or below / at or above v
    float roundDown(double v)
    {
        float f = static_cast<float>(v);
        if (static_cast<double>(f) > v)
            f = std::nextafter(f, -std::numeric_limits<float>::infinity());
        return f;
    }
    float roundUp(double v)
    {
        float f = static_cast<float>(v);
        if (static_cast<double>(f) < v)
            f = std::nextafter(f, std::numeric_limits<float>::infinity());
        return f;
    }

    // the segment start + t d, t in [0, 1], against the box widened by `pad` (the slab test in double: its own rounding is far below the pad); true and the last
    // parameter inside when they overlap
    struct Segment
    {
        double s[3];
        double d[3];
        double inverse[3];
    };

    inline bool slab(const float lo[3], const float hi[3], const Segment &segment, double pad, double &exit)
    {
        double t0 = 0.0, t1 = 1.0;
        for (int a = 0; a < 3; ++a)
        {
            const double low = static_cast<double>(lo[a]) - pad;
            const double high = static_cast<double>(hi[a]) + pad;
            if (segment.d[a] == 0.0)
            {
                if (segment.s[a] < low || segment.s[a] > high)
                    return false;
                continue;
            }
            double ta = (low - segment.s[a]) * segment.inverse[a];
            double tb = (high - segment.s[a]) * segment.inverse[a];
            if (ta > tb)
                std::swap(ta, tb);
            if (ta > t0)
                t0 = ta;
            if (tb < t1)
                t1 = tb;
            if (t0 > t1)
                return false;
        }
        exit = t1;
        return true;
    }

    // the box against the segment with the growing pad: pad(1) first, then pad(the last parameter inside) <= pad(1)
    inline bool overlaps(const float lo[3], const float hi[3], const Segment &segment, const TriangleCandidateTree::Pad &pad)
    {
        double exit = 1.0;
        if (!slab(lo, hi, segment, pad.base + pad.slope, exit))
            return false;
        return slab(lo, hi, segment, pad.base + pad.slope * exit, exit);
    }
}

TriangleCandidateTree::TriangleBounds TriangleCandidateTree::classify(const Vector &p0, const Vector &p1, const Vector &p2, const Vector &planeNormal)
{
    TriangleBounds b;
    const Vector *const corners[3] = { &p0, &p1, &p2 };
    for (int k = 0; k < 3; ++k)
    {
        const double c[3] = { corners[k]->x, corners[k]->y, corners[k]->z };
        for (int a = 0; a < 3; ++a)
            if (!finite(c[a]) || std::fabs(c[a]) > cs_coordinateLimit)
                return b;
    }
    const double n[3] = { planeNormal.x, planeNormal.y, planeNormal.z };
    if (!finite(n[0]) || !finite(n[1]) || !finite(n[2]))
        return b;

    // the edges (differences of floats: exact or nearly so in double)
    const double e01[3] = { static_cast<double>(p1.x) - p0.x, static_cast<double>(p1.y) - p0.y, static_cast<double>(p1.z) - p0.z };
    const double e02[3] = { static_cast<double>(p2.x) - p0.x, static_cast<double>(p2.y) - p0.y, static_cast<double>(p2.z) - p0.z };
    const double e12[3] = { static_cast<double>(p2.x) - p1.x, static_cast<double>(p2.y) - p1.y, static_cast<double>(p2.z) - p1.z };
    const double longest = std::max(std::max(length(e01), length(e02)), length(e12));
    if (!(longest > 0.0))
        return b;
    const double cross[3] = { e01[1] * e02[2] - e01[2] * e02[1], e01[2] * e02[0] - e01[0] * e02[2], e01[0] * e02[1] - e01[1] * e02[0] };
    const double twiceArea = length(cross);
    const double rho = twiceArea / (longest * longest);     // the min altitude (onto the longest edge) over the longest edge
    b.rho = rho;
    const double half = 0.5 * rho * rho;
    if (!(half >= 4.0 * cs_sameSideError))                 // rho >= ~0.0098: thinner triangles are always tested
        return b;

    // the stored normal must be the corners' normal (up to its sign and length): the exact test builds its plane from it
    const double nLength = length(n);
    if (!(nLength > 0.0))
        return b;
    const double cosine = std::fabs(n[0] * cross[0] + n[1] * cross[1] + n[2] * cross[2]) / (nLength * twiceArea);
    if (!(cosine >= cs_normalCosine))
        return b;

    // the distance outside the triangle the same side tests can still accept (see the header), with a 0.05 floor, and the plane's tilt over the triangle
    b.margin = longest * (0.05 + 2.0 * cs_sameSideError / (half - cs_sameSideError) + cs_normalAngle);
    for (int a = 0; a < 3; ++a)
    {
        const double v0 = a == 0 ? p0.x : a == 1 ? p0.y : p0.z;
        const double v1 = a == 0 ? p1.x : a == 1 ? p1.y : p1.z;
        const double v2 = a == 0 ? p2.x : a == 1 ? p2.y : p2.z;
        b.lo[a] = std::min(std::min(v0, v1), v2) - b.margin;
        b.hi[a] = std::max(std::max(v0, v1), v2) + b.margin;
    }
    b.regular = true;
    return b;
}

bool TriangleCandidateTree::queryPad(const Vector &start, const Vector &end, double meshMagnitude, Pad &pad)
{
    const double a = magnitude1(start), b = magnitude1(end);
    const double s = std::fabs(static_cast<double>(end.x) - start.x) + std::fabs(static_cast<double>(end.y) - start.y) + std::fabs(static_cast<double>(end.z) - start.z);
    if (!(a < cs_queryLimit) || !(b < cs_queryLimit) || !(meshMagnitude < cs_queryLimit))   // also false for NaN / infinity
        return false;
    pad.base = cs_padScale * (meshMagnitude + a) + cs_padFloor;
    pad.slope = cs_padScale * (b + s);
    return true;
}

void TriangleCandidateTree::build(const Vector *corners, const Vector *planeNormals, int triangleCount)
{
    m_nodes.clear();
    m_order.clear();
    m_boxes.clear();
    m_always.clear();
    m_triangleCount = triangleCount > 0 ? triangleCount : 0;
    m_meshMagnitude = 0.0;
    for (int i = 0; i < m_triangleCount * 3; ++i)
    {
        const double m = magnitude1(corners[i]);
        if (finite(m))
            m_meshMagnitude = std::max(m_meshMagnitude, m);
    }

    std::vector<BuildItem> items;
    items.reserve(static_cast<size_t>(m_triangleCount));
    for (int i = 0; i < m_triangleCount; ++i)
    {
        const TriangleBounds b = classify(corners[3 * i], corners[3 * i + 1], corners[3 * i + 2], planeNormals[i]);
        if (!b.regular)
        {
            m_always.push_back(i);
            continue;
        }
        BuildItem item;
        for (int a = 0; a < 3; ++a)
        {
            item.lo[a] = b.lo[a];
            item.hi[a] = b.hi[a];
            item.centre[a] = 0.5 * (b.lo[a] + b.hi[a]);
        }
        item.triangle = i;
        items.push_back(item);
    }
    if (!items.empty())
    {
        m_nodes.reserve(2 * (items.size() / cs_leafSize + 1));
        m_order.reserve(items.size());
        m_boxes.reserve(items.size());
        buildNode(items, 0, items.size());
    }
    m_nodes.shrink_to_fit();
    m_always.shrink_to_fit();
}

int TriangleCandidateTree::buildNode(std::vector<BuildItem> &items, size_t first, size_t last)
{
    const int index = static_cast<int>(m_nodes.size());
    m_nodes.push_back(Node());
    double lo[3] = { std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity() };
    double hi[3] = { -lo[0], -lo[1], -lo[2] };
    double centreLo[3] = { lo[0], lo[1], lo[2] };
    double centreHi[3] = { hi[0], hi[1], hi[2] };
    for (size_t k = first; k < last; ++k)
        for (int a = 0; a < 3; ++a)
        {
            lo[a] = std::min(lo[a], items[k].lo[a]);
            hi[a] = std::max(hi[a], items[k].hi[a]);
            centreLo[a] = std::min(centreLo[a], items[k].centre[a]);
            centreHi[a] = std::max(centreHi[a], items[k].centre[a]);
        }
    Node node;
    for (int a = 0; a < 3; ++a)
    {
        node.box.lo[a] = roundDown(lo[a]);
        node.box.hi[a] = roundUp(hi[a]);
    }
    const size_t count = last - first;
    if (count <= static_cast<size_t>(cs_leafSize))
    {
        node.start = static_cast<int32_t>(m_order.size());
        node.count = static_cast<int32_t>(count);
        for (size_t k = first; k < last; ++k)
        {
            m_order.push_back(items[k].triangle);
            Box box;
            for (int a = 0; a < 3; ++a)
            {
                box.lo[a] = roundDown(items[k].lo[a]);
                box.hi[a] = roundUp(items[k].hi[a]);
            }
            m_boxes.push_back(box);
        }
        m_nodes[static_cast<size_t>(index)] = node;
        return index;
    }
    int axis = 0;
    for (int a = 1; a < 3; ++a)
        if (centreHi[a] - centreLo[a] > centreHi[axis] - centreLo[axis])
            axis = a;
    const size_t middle = first + count / 2;
    std::nth_element(items.begin() + static_cast<std::ptrdiff_t>(first), items.begin() + static_cast<std::ptrdiff_t>(middle),
                     items.begin() + static_cast<std::ptrdiff_t>(last),
                     [axis](const BuildItem &a, const BuildItem &b) { return a.centre[axis] < b.centre[axis]; });
    buildNode(items, first, middle);                      // index + 1
    const int right = buildNode(items, middle, last);
    node.start = right;
    node.count = 0;
    m_nodes[static_cast<size_t>(index)] = node;
    return index;
}

bool TriangleCandidateTree::query(const Vector &start, const Vector &end, std::vector<int> &candidates) const
{
    candidates.clear();
    Pad pad;
    if (!queryPad(start, end, m_meshMagnitude, pad))
        return false;
    if (!m_nodes.empty())
    {
        Segment segment;
        segment.s[0] = start.x;
        segment.s[1] = start.y;
        segment.s[2] = start.z;
        segment.d[0] = static_cast<double>(end.x) - start.x;
        segment.d[1] = static_cast<double>(end.y) - start.y;
        segment.d[2] = static_cast<double>(end.z) - start.z;
        for (int a = 0; a < 3; ++a)
            segment.inverse[a] = segment.d[a] != 0.0 ? 1.0 / segment.d[a] : 0.0;
        int stack[cs_stackDepth];
        int depth = 0;
        stack[depth++] = 0;
        while (depth > 0)
        {
            const int index = stack[--depth];
            const Node &node = m_nodes[static_cast<size_t>(index)];
            if (!overlaps(node.box.lo, node.box.hi, segment, pad))
                continue;
            if (node.count > 0)
            {
                // the leaf's triangles, each against its own box
                for (int32_t k = node.start; k < node.start + node.count; ++k)
                {
                    const Box &box = m_boxes[static_cast<size_t>(k)];
                    if (overlaps(box.lo, box.hi, segment, pad))
                        candidates.push_back(m_order[static_cast<size_t>(k)]);
                }
                continue;
            }
            if (depth + 2 > cs_stackDepth)
            {
                candidates.clear();
                return false;                              // (a balanced tree is far shallower; never happens)
            }
            stack[depth++] = node.start;                   // right
            stack[depth++] = index + 1;                    // left
        }
    }
    if (!m_always.empty())
        candidates.insert(candidates.end(), m_always.begin(), m_always.end());
    if (candidates.size() > 1)
        std::sort(candidates.begin(), candidates.end());
    return true;
}

size_t TriangleCandidateTree::getMemory() const
{
    return sizeof(*this) + m_nodes.capacity() * sizeof(Node) + m_order.capacity() * sizeof(int32_t) + m_boxes.capacity() * sizeof(Box) +
           m_always.capacity() * sizeof(int32_t);
}
