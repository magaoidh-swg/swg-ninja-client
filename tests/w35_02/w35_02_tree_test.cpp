// w35_02_tree_test.cpp -- [ClientImprovements] fastCollision: the fast mesh collision against the v1.0 loop, on synthetic meshes made
// to be hard for a bounding volume reject.
//
// Checks, at the retail 24 bit x87 precision control and at 53 bits:
//   * TriangleCandidateTree::classify: regular triangles get a box that holds them; slivers, degenerate and non-finite triangles and a stored normal that does not
//     match the corners are never ruled out; queryPad refuses non-finite segments;
//   * per mesh kind (a random soup, flat station-like hull panels with shared edges, a closed sphere, a fan of slivers and degenerate triangles, far-away and tiny
//     meshes, a mesh with huge coordinates) and per collision data class (simple and bucketed): segments of many kinds -- random, from a far camera to a point on a
//     triangle (the glow line of sight: the segment ends on the surface, just in front of it or just behind it), grazing the planes of triangles at tiny heights,
//     through edges and vertices, starting on the surface, long ones passing near, zero length, non-finite -- give identical results on both paths;
//   * the conservative bound itself: for a subset of segments, every triangle that the exact test reports as hit on its own is among the tree's candidates;
//   * the fast path tests fewer triangles (the counts of the run are printed).
#include "CollisionInfo.h"
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86; the x64 software control word -- _controlfp_s asserts on _MCW_PC in the x64 Debug runtime)
#include "FastCollision.h"
#include "IndexedTriangleList.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "TriangleCandidateTree.h"
#include "Vector.h"

#include <float.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // field by field, bit for bit (a memcmp over sizeof(CollisionInfo) also compares the padding, which is 4 uninitialised bytes on x64)
    bool sameCollisionInfo(const CollisionInfo &a, const CollisionInfo &b)
    {
        return a.m_object == b.m_object && std::memcmp(&a.m_point, &b.m_point, sizeof(Vector)) == 0 && std::memcmp(&a.m_normal, &b.m_normal, sizeof(Vector)) == 0 &&
               std::memcmp(&a.m_time, &b.m_time, sizeof(float)) == 0;
    }

    typedef ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate LSPT;

    int s_failures = 0;
    long long s_checks = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            if (s_failures <= 40)
                std::printf("FAIL: %s\n", what.c_str());
        }
    }

    // ---- deterministic random numbers (xorshift64*) ----
    uint64_t s_state = 0x9e3779b97f4a7c15ull;
    uint64_t next()
    {
        s_state ^= s_state >> 12;
        s_state ^= s_state << 25;
        s_state ^= s_state >> 27;
        return s_state * 0x2545f4914f6cdd1dull;
    }
    double uniform() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }
    float range(double lo, double hi) { return static_cast<float>(lo + (hi - lo) * uniform()); }
    int below(int n) { return static_cast<int>(next() % static_cast<uint64_t>(n)); }
    Vector randomUnit()
    {
        for (;;)
        {
            const double x = 2.0 * uniform() - 1.0, y = 2.0 * uniform() - 1.0, z = 2.0 * uniform() - 1.0;
            const double l = std::sqrt(x * x + y * y + z * z);
            if (l > 0.05 && l <= 1.0)
                return Vector(static_cast<float>(x / l), static_cast<float>(y / l), static_cast<float>(z / l));
        }
    }
    Vector add(const Vector &a, const Vector &b, float s) { return Vector(a.x + b.x * s, a.y + b.y * s, a.z + b.z * s); }
    Vector cross(const Vector &a, const Vector &b) { return Vector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
    Vector normalised(const Vector &v)
    {
        const double l = std::sqrt(static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y + static_cast<double>(v.z) * v.z);
        return l > 0.0 ? Vector(static_cast<float>(v.x / l), static_cast<float>(v.y / l), static_cast<float>(v.z / l)) : Vector(0.0f, 0.0f, 1.0f);
    }

    // ---- meshes ----
    struct Mesh
    {
        std::string name;
        std::vector<Vector> vertices;
        std::vector<int32_t> indices;
        int triangles() const { return static_cast<int>(indices.size() / 3); }
    };

    int addVertex(Mesh &m, const Vector &v)
    {
        m.vertices.push_back(v);
        return static_cast<int>(m.vertices.size()) - 1;
    }
    void addTriangle(Mesh &m, int a, int b, int c)
    {
        m.indices.push_back(a);
        m.indices.push_back(b);
        m.indices.push_back(c);
    }

    Mesh soup(int count, float extent, float size, const Vector &offset)
    {
        Mesh m;
        m.name = "soup";
        for (int i = 0; i < count; ++i)
        {
            const Vector c(offset.x + range(-extent, extent), offset.y + range(-extent, extent), offset.z + range(-extent, extent));
            const float s = size * range(0.1, 1.0);
            const int a = addVertex(m, Vector(c.x + range(-s, s), c.y + range(-s, s), c.z + range(-s, s)));
            const int b = addVertex(m, Vector(c.x + range(-s, s), c.y + range(-s, s), c.z + range(-s, s)));
            const int d = addVertex(m, Vector(c.x + range(-s, s), c.y + range(-s, s), c.z + range(-s, s)));
            addTriangle(m, a, b, d);
        }
        return m;
    }

    // flat panels with shared edges and vertices (a station hull): a box of grids plus a few slanted plates
    Mesh hull(int cells, float half, const Vector &offset)
    {
        Mesh m;
        m.name = "hull";
        for (int face = 0; face < 6; ++face)
        {
            const int axis = face / 2;
            const float sign = (face % 2) ? 1.0f : -1.0f;
            const int base = static_cast<int>(m.vertices.size());
            for (int j = 0; j <= cells; ++j)
                for (int i = 0; i <= cells; ++i)
                {
                    const float u = -half + 2.0f * half * static_cast<float>(i) / static_cast<float>(cells);
                    const float v = -half + 2.0f * half * static_cast<float>(j) / static_cast<float>(cells);
                    float p[3];
                    p[axis] = sign * half;
                    p[(axis + 1) % 3] = u;
                    p[(axis + 2) % 3] = v;
                    addVertex(m, Vector(offset.x + p[0], offset.y + p[1], offset.z + p[2]));
                }
            for (int j = 0; j < cells; ++j)
                for (int i = 0; i < cells; ++i)
                {
                    const int a = base + j * (cells + 1) + i, b = a + 1, c = a + (cells + 1), d = c + 1;
                    if (sign > 0.0f) { addTriangle(m, a, b, d); addTriangle(m, a, d, c); }
                    else             { addTriangle(m, a, d, b); addTriangle(m, a, c, d); }
                }
        }
        for (int k = 0; k < 8; ++k)
        {
            const Vector c(offset.x + range(-half, half), offset.y + half * 1.5f, offset.z + range(-half, half));
            const Vector u = randomUnit(), v = normalised(cross(u, randomUnit()));
            const float s = half * 0.3f;
            const int a = addVertex(m, add(add(c, u, -s), v, -s)), b = addVertex(m, add(add(c, u, s), v, -s));
            const int d = addVertex(m, add(add(c, u, s), v, s)), e = addVertex(m, add(add(c, u, -s), v, s));
            addTriangle(m, a, b, d);
            addTriangle(m, a, d, e);
        }
        return m;
    }

    Mesh sphere(int rings, int sectors, float radius, const Vector &offset)
    {
        Mesh m;
        m.name = "sphere";
        for (int r = 0; r <= rings; ++r)
            for (int s = 0; s <= sectors; ++s)
            {
                const double theta = 3.14159265358979 * r / rings, phi = 2.0 * 3.14159265358979 * s / sectors;
                addVertex(m, Vector(offset.x + static_cast<float>(radius * std::sin(theta) * std::cos(phi)), offset.y + static_cast<float>(radius * std::cos(theta)),
                                    offset.z + static_cast<float>(radius * std::sin(theta) * std::sin(phi))));
            }
        for (int r = 0; r < rings; ++r)
            for (int s = 0; s < sectors; ++s)
            {
                const int a = r * (sectors + 1) + s, b = a + 1, c = a + sectors + 1, d = c + 1;
                addTriangle(m, a, c, b);
                addTriangle(m, b, c, d);
            }
        return m;
    }

    // slivers (long and thin at every aspect ratio), degenerate triangles (collinear corners, repeated corners) and ordinary ones mixed
    Mesh slivers(int count, float extent, const Vector &offset)
    {
        Mesh m;
        m.name = "slivers";
        for (int i = 0; i < count; ++i)
        {
            const Vector c(offset.x + range(-extent, extent), offset.y + range(-extent, extent), offset.z + range(-extent, extent));
            const Vector u = randomUnit(), w = normalised(cross(u, randomUnit()));
            const float length = range(0.5, 20.0);
            const int kind = below(6);
            const float thin = kind == 0 ? 0.0f : kind == 1 ? length * 1e-7f : kind == 2 ? length * 1e-4f : kind == 3 ? length * 0.004f : kind == 4 ? length * 0.012f : length * 0.3f;
            const int a = addVertex(m, add(c, u, -length));
            const int b = addVertex(m, add(c, u, length));
            const int d = addVertex(m, add(add(c, u, range(-length, length)), w, thin));
            if (below(10) == 0)
                addTriangle(m, a, a, b);              // a repeated corner
            else
                addTriangle(m, a, b, d);
        }
        return m;
    }

    struct Segment
    {
        Vector start;
        Vector end;
        int kind;
    };

    // a point on triangle t (barycentric; sometimes exactly a corner or on an edge)
    Vector pointOn(const Mesh &m, int t)
    {
        const Vector &a = m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3])];
        const Vector &b = m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3 + 1])];
        const Vector &c = m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3 + 2])];
        const int mode = below(8);
        if (mode == 0)
            return a;
        double u = uniform(), v = uniform();
        if (u + v > 1.0) { u = 1.0 - u; v = 1.0 - v; }
        if (mode == 1)
            v = 0.0;                                  // on an edge
        return Vector(static_cast<float>(a.x + u * (b.x - a.x) + v * (c.x - a.x)), static_cast<float>(a.y + u * (b.y - a.y) + v * (c.y - a.y)),
                      static_cast<float>(a.z + u * (b.z - a.z) + v * (c.z - a.z)));
    }

    Vector triangleNormal(const Mesh &m, int t)
    {
        const Vector &a = m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3])];
        const Vector &b = m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3 + 1])];
        const Vector &c = m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3 + 2])];
        return normalised(cross(Vector(b.x - a.x, b.y - a.y, b.z - a.z), Vector(c.x - a.x, c.y - a.y, c.z - a.z)));
    }

    std::vector<Segment> segments(const Mesh &m, int count)
    {
        Vector lo = m.vertices[0], hi = m.vertices[0];
        for (const Vector &v : m.vertices)
        {
            lo = Vector(std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z));
            hi = Vector(std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z));
        }
        const Vector centre((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f);
        const float size = std::max(std::max(hi.x - lo.x, hi.y - lo.y), hi.z - lo.z) + 1e-3f;
        std::vector<Segment> out;
        for (int i = 0; i < count; ++i)
        {
            Segment s;
            s.kind = below(12);
            const int t = below(m.triangles());
            const Vector p = pointOn(m, t);
            const Vector n = triangleNormal(m, t);
            switch (s.kind)
            {
                case 0:   // random through the bounds
                    s.start = Vector(range(lo.x - size * 0.5, hi.x + size * 0.5), range(lo.y - size * 0.5, hi.y + size * 0.5), range(lo.z - size * 0.5, hi.z + size * 0.5));
                    s.end = Vector(range(lo.x - size * 0.5, hi.x + size * 0.5), range(lo.y - size * 0.5, hi.y + size * 0.5), range(lo.z - size * 0.5, hi.z + size * 0.5));
                    break;
                case 1:   // a far camera to a point on the surface (the glow line of sight)
                case 2:
                {
                    const Vector d = randomUnit();
                    s.start = add(p, d, range(size, 4000.0));
                    s.end = p;
                    if (s.kind == 2)
                        s.end = add(p, n, range(-1e-3, 1e-3) * (below(2) ? 1.0f : 1e-4f));   // just in front of / behind it
                    break;
                }
                case 3:   // grazing the plane of a triangle at a tiny height, crossing it
                {
                    const Vector u = normalised(cross(n, randomUnit()));
                    const float h = size * static_cast<float>(std::pow(10.0, -range(2.0, 8.0)));
                    s.start = add(add(p, u, range(0.1, 2.0) * size), n, h);
                    s.end = add(add(p, u, -range(0.1, 2.0) * size), n, -h * range(0.0, 2.0));
                    break;
                }
                case 4:   // through a corner exactly (from both sides)
                {
                    const Vector &a = m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3 + below(3)])];
                    const Vector d = randomUnit();
                    s.start = add(a, d, range(0.01, 3.0) * size);
                    s.end = add(a, d, -range(0.01, 3.0) * size);
                    break;
                }
                case 5:   // starting on the surface
                    s.start = p;
                    s.end = add(p, randomUnit(), range(0.1, 2.0) * size);
                    break;
                case 6:   // a long segment passing near the mesh
                {
                    const Vector d = randomUnit();
                    const Vector q = add(centre, randomUnit(), range(0.0, 1.0) * size);
                    s.start = add(q, d, 5000.0f);
                    s.end = add(q, d, -5000.0f);
                    break;
                }
                case 7:   // along the normal through the point (the hit code runs)
                    s.start = add(p, n, range(1e-4, 2.0) * size);
                    s.end = add(p, n, -range(1e-4, 2.0) * size);
                    break;
                case 8:   // zero length, on and off the surface
                    s.start = s.end = below(2) ? p : add(p, n, 0.01f);
                    break;
                case 10:  // from near the surface (a camera inside the mesh: the cockpit) to a far point in any direction (the glow line of sight)
                    s.start = add(p, n, range(1e-4, 0.3) * size);
                    s.end = add(s.start, randomUnit(), range(500.0, 5000.0));
                    break;
                case 11:  // from near the surface through the triangle to a far point behind it
                    s.start = add(p, n, range(1e-5, 0.5) * size);
                    s.end = add(add(p, n, -range(500.0, 5000.0)), randomUnit(), range(0.0, 0.01) * size);
                    break;
                default:  // non-finite (now and then) or a short random one inside
                    if (below(4) == 0)
                    {
                        s.start = p;
                        const float bad = below(2) ? std::numeric_limits<float>::quiet_NaN() : std::numeric_limits<float>::infinity();
                        s.end = Vector(below(3) == 0 ? bad : p.x, below(3) == 1 ? bad : p.y + 1.0f, bad);
                    }
                    else
                    {
                        s.start = add(centre, randomUnit(), range(0.0, 0.6) * size);
                        s.end = add(s.start, randomUnit(), range(0.0, 0.6) * size);
                    }
                    break;
            }
            out.push_back(s);
        }
        return out;
    }

    // ---- the two paths ----
    struct Totals
    {
        long long collides = 0, hits = 0, looped = 0, tested = 0, perTriangleChecks = 0;
    };

    std::string describe(const Mesh &m, const char *kind, const Segment &s)
    {
        char text[400];
        uint32_t b[6];
        std::memcpy(&b[0], &s.start, 12);
        std::memcpy(&b[3], &s.end, 12);
        std::snprintf(text, sizeof text, "%s %s (%d triangles), segment kind %d: start %08x %08x %08x end %08x %08x %08x", m.name.c_str(), kind, m.triangles(), s.kind,
                      b[0], b[1], b[2], b[3], b[4], b[5]);
        return text;
    }

    IndexedTriangleList *listOf(const Mesh &m)
    {
        IndexedTriangleList *list = new IndexedTriangleList;
        list->getVertices() = m.vertices;
        list->getIndices() = m.indices;
        return list;
    }

    void compareMesh(const Mesh &m, int segmentCount, int perTriangleSegments, Totals &totals)
    {
        const std::vector<Segment> list = segments(m, segmentCount);
        for (int kind = 0; kind < 2; ++kind)
        {
            const bool bucketed = kind == 1;
            std::unique_ptr<LSPT::CollisionData> data;
            if (bucketed)
                data.reset(new LSPT::BucketedCollisionData(listOf(m)));
            else
                data.reset(new LSPT::SimpleCollisionData(listOf(m)));
            LSPT::CollisionAccelerator *const accelerator = LSPT::createCollisionAccelerator(*data);
            check(accelerator != nullptr, m.name + (bucketed ? " bucketed" : " simple") + ": an accelerator is built");
            if (!accelerator)
                continue;
            for (const Segment &s : list)
            {
                CollisionInfo a, b;
                a.m_object = b.m_object = reinterpret_cast<const Object *>(static_cast<uintptr_t>(0x1234));
                a.m_point = b.m_point = s.end;
                a.m_normal = b.m_normal = Vector(7.0f, -3.0f, 0.5f);
                a.m_time = b.m_time = 0.25f;
                LSPT::setCountingTriangles(true);
                const bool ra = data->collide(s.start, a.m_point, a);
                LSPT::setCountingTriangles(true);
                const bool rb = LSPT::collideAccelerated(*data, *accelerator, s.start, b.m_point, b);
                uint64_t looped = 0, tested = 0;
                LSPT::getLastCollideCounts(looped, tested);
                LSPT::setCountingTriangles(false);
                ++totals.collides;
                totals.hits += ra ? 1 : 0;
                totals.looped += static_cast<long long>(looped);
                totals.tested += static_cast<long long>(tested);
                check(ra == rb && sameCollisionInfo(a, b), "fast collide == v1.0 collide: " + describe(m, bucketed ? "bucketed" : "simple", s));
            }

            // the bound itself (simple data: tree 0 holds the mesh's triangles in their order): a triangle that hits on its own is a candidate
            if (!bucketed)
            {
                std::vector<std::unique_ptr<LSPT::SimpleCollisionData> > single;
                for (int t = 0; t < m.triangles(); ++t)
                {
                    Mesh one;
                    for (int k = 0; k < 3; ++k)
                        addVertex(one, m.vertices[static_cast<size_t>(m.indices[static_cast<size_t>(t) * 3 + k])]);
                    addTriangle(one, 0, 1, 2);
                    single.emplace_back(new LSPT::SimpleCollisionData(listOf(one)));
                }
                std::vector<int> candidates;
                for (int i = 0; i < perTriangleSegments && i < static_cast<int>(list.size()); ++i)
                {
                    const Segment &s = list[static_cast<size_t>(i)];
                    if (!LSPT::queryCandidates(*accelerator, 0, s.start, s.end, candidates))
                        continue;                       // (a segment the tree does not answer for: every triangle is tested)
                    for (int t = 0; t < m.triangles(); ++t)
                    {
                        CollisionInfo info;
                        info.m_point = s.end;
                        if (!single[static_cast<size_t>(t)]->collide(s.start, info.m_point, info))
                            continue;
                        ++totals.perTriangleChecks;
                        check(std::binary_search(candidates.begin(), candidates.end(), t),
                              "a triangle that hits on its own is a candidate: triangle " + std::to_string(t) + " of " + describe(m, "simple", s));
                    }
                }
            }
            LSPT::destroyCollisionAccelerator(accelerator);
        }
    }

    void testClassify()
    {
        const Vector n(0.0f, 0.0f, 100.0f);
        const TriangleCandidateTree::TriangleBounds equilateral = TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0.5f, 0.8660254f, 0), n);
        check(equilateral.regular, "classify: an equilateral triangle is regular");
        check(equilateral.lo[0] < 0.0 && equilateral.hi[0] > 1.0 && equilateral.lo[2] < 0.0 && equilateral.hi[2] > 0.0, "classify: the box holds the triangle");
        check(equilateral.margin >= 0.05 && equilateral.margin < 0.06, "classify: the margin of an equilateral triangle is about 0.05 of its longest edge");
        check(!TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0.5f, 0.001f, 0), n).regular, "classify: a sliver (rho 0.001) is always tested");
        check(TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0.5f, 0.02f, 0), n).regular, "classify: rho 0.02 is regular");
        check(!TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(2, 0, 0), n).regular, "classify: collinear corners are always tested");
        check(!TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(0, 0, 0), Vector(1, 1, 0), n).regular, "classify: a repeated corner is always tested");
        check(!TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0), Vector(0, 1, 0)).regular, "classify: a stored normal in the plane is always tested");
        check(!TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0), Vector(0, 0, 0)).regular, "classify: a zero stored normal is always tested");
        check(TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0), Vector(0, 0, -3)).regular, "classify: the stored normal's sign and length do not matter");
        check(!TriangleCandidateTree::classify(Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, std::numeric_limits<float>::quiet_NaN(), 0), n).regular, "classify: a NaN corner is always tested");
        TriangleCandidateTree::Pad pad;
        check(!TriangleCandidateTree::queryPad(Vector(0, 0, 0), Vector(std::numeric_limits<float>::infinity(), 0, 0), 1.0, pad), "queryPad: an infinite end is refused");
        check(!TriangleCandidateTree::queryPad(Vector(std::numeric_limits<float>::quiet_NaN(), 0, 0), Vector(1, 0, 0), 1.0, pad), "queryPad: a NaN start is refused");
        // |start|_1 = 6, |end|_1 = 15, |end - start|_1 = 11: base 3e-5 * (10 + 6) + 1e-6, slope 3e-5 * (15 + 11)
        check(TriangleCandidateTree::queryPad(Vector(1, 2, 3), Vector(-4, 5, 6), 10.0, pad) && std::fabs(pad.base - 4.81e-4) < 1e-9 && std::fabs(pad.slope - 7.8e-4) < 1e-9,
              "queryPad: base and slope are 3e-5 of the magnitudes");
        // a tree of one regular and one sliver: the sliver is a candidate of every query, the regular one only near it
        const Vector corners[6] = { Vector(0, 0, 0), Vector(1, 0, 0), Vector(0, 1, 0), Vector(10, 10, 0), Vector(30, 10, 0), Vector(20, 10.00001f, 0) };
        const Vector normals[2] = { Vector(0, 0, 100), Vector(0, 0, 100) };
        TriangleCandidateTree tree;
        tree.build(corners, normals, 2);
        check(tree.getAlwaysTestedCount() == 1, "tree: the sliver is always tested");
        std::vector<int> candidates;
        check(tree.query(Vector(-50, -50, 5), Vector(-50, -40, -5), candidates) && candidates.size() == 1 && candidates[0] == 1, "tree: a far segment gets the sliver only");
        check(tree.query(Vector(0.2f, 0.2f, 5), Vector(0.2f, 0.2f, -5), candidates) && candidates.size() == 2 && candidates[0] == 0 && candidates[1] == 1,
              "tree: a segment through the regular triangle gets both, in order");
        check(!tree.query(Vector(0, 0, 0), Vector(std::numeric_limits<float>::quiet_NaN(), 0, 0), candidates), "tree: a NaN segment is not answered");
    }

    void runAll(const char *precision)
    {
        std::printf("== x87 precision control %s\n", precision);
        Totals totals;
        struct Case { Mesh mesh; int segments; int perTriangle; };
        std::vector<Case> cases;
        s_state = 0x9e3779b97f4a7c15ull;
        cases.push_back({ soup(40, 5.0f, 2.0f, Vector(0, 0, 0)), 4000, 4000 });
        cases.push_back({ soup(600, 40.0f, 6.0f, Vector(3.0f, -2.0f, 1.0f)), 3000, 1500 });
        cases.push_back({ hull(6, 30.0f, Vector(0, 0, 0)), 4000, 2000 });
        cases.push_back({ hull(16, 120.0f, Vector(-25.0f, 10.0f, 40.0f)), 3000, 300 });
        cases.push_back({ sphere(12, 24, 15.0f, Vector(0, 0, 0)), 4000, 2000 });
        cases.push_back({ slivers(300, 25.0f, Vector(0, 0, 0)), 4000, 4000 });
        cases.push_back({ soup(200, 2.0f, 0.4f, Vector(5000.0f, -3000.0f, 7000.0f)), 3000, 3000 });      // far from the object origin
        cases.push_back({ soup(150, 0.02f, 0.004f, Vector(0.001f, 0, 0)), 3000, 3000 });                  // tiny
        cases.push_back({ hull(4, 2000.0f, Vector(150000.0f, 0, -90000.0f)), 3000, 3000 });              // huge coordinates
        cases.push_back({ sphere(6, 10, 0.5f, Vector(0, 0, 0)), 3000, 3000 });                            // fewer than 65 triangles
        for (Case &c : cases)
        {
            const long long before = totals.collides;
            compareMesh(c.mesh, c.segments, c.perTriangle, totals);
            std::printf("  %-8s %5d triangles: %lld collides compared\n", c.mesh.name.c_str(), c.mesh.triangles(), totals.collides - before);
        }
        std::printf("  %lld collides (%lld hits), triangles the v1.0 loops test %lld, the fast path %lld (%.1f %%); %lld per-triangle bound checks\n", totals.collides,
                    totals.hits, totals.looped, totals.tested, totals.looped ? 100.0 * static_cast<double>(totals.tested) / static_cast<double>(totals.looped) : 0.0,
                    totals.perTriangleChecks);
        check(totals.hits > 1000, std::string("enough hits to compare (") + precision + ")");
        check(totals.tested * 2 < totals.looped, std::string("the fast path tests fewer than half the triangles (") + precision + ")");
        check(totals.perTriangleChecks > 5000, std::string("enough per-triangle bound checks (") + precision + ")");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testClassify();
    unsigned int cw = 0;
    swgTestControlfp(&cw, _PC_24, _MCW_PC);           // the retail client's precision control (FloatingPointUnit::install)
    runAll("24 bit (retail)");
    swgTestControlfp(&cw, _PC_53, _MCW_PC);
    runAll("53 bit");
    std::printf("w35_02_tree_test: %lld checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
