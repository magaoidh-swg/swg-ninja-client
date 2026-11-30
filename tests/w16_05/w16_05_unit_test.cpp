// w16_05_unit_test.cpp -- geometric checks of the oriented-shape collision code: the expectations are worked out
// independently (local coordinates computed here with plain dot products, distances from the box geometry), not by calling the code under test twice.
#include "Containment3d.h"
#include "Intersect3d.h"
#include "MultiShape.h"
#include "ShapeTests.h"
#include "ShapeUtils.h"
#include "SimpleExtent.h"
#include "Transform.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const char *what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            if (s_failures <= 20)
                std::printf("FAIL: %s\n", what);
        }
    }

    uint64_t s_rng = 0x1234567890ABCDEFull;
    float rndRange(float lo, float hi)
    {
        s_rng ^= s_rng << 13;
        s_rng ^= s_rng >> 7;
        s_rng ^= s_rng << 17;
        return lo + (hi - lo) * static_cast<float>((s_rng >> 16) & 0xffffff) / 16777216.0f;
    }

    // a box rotated by yaw / pitch / roll and placed at `center`, through ShapeUtils::transform as the extents of the world are
    MultiShape rotatedBox(const Vector &center, float ex, float ey, float ez, float yaw, float pitch, float roll)
    {
        Transform t;
        t.yaw_l(yaw);
        t.pitch_l(pitch);
        t.roll_l(roll);
        t.setPosition_p(center);
        return ShapeUtils::transform(MultiShape(AxialBox(Vector(-ex, -ey, -ez), Vector(ex, ey, ez))), t, 1.0f);
    }

    double dot(const Vector &a, const Vector &b) { return static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y + static_cast<double>(a.z) * b.z; }

    // the corners from the axes, independently of getCorner
    void corners(const MultiShape &s, Vector out[8])
    {
        for (int i = 0; i < 8; ++i)
        {
            const float sx = (i & 1) ? 1.0f : -1.0f, sy = (i & 4) ? 1.0f : -1.0f, sz = (i & 2) ? 1.0f : -1.0f;
            out[i] = s.getCenter() + s.getAxisX() * (sx * s.getExtentX()) + s.getAxisY() * (sy * s.getExtentY()) + s.getAxisZ() * (sz * s.getExtentZ());
        }
    }

    void testBoundingBoxes()
    {
        for (int i = 0; i < 2000; ++i)
        {
            const bool yawOnly = (i & 1) != 0;
            const MultiShape s = rotatedBox(Vector(rndRange(-5000, 5000), rndRange(-100, 100), rndRange(-5000, 5000)), rndRange(0.1f, 5), rndRange(0.1f, 5), rndRange(0.1f, 5),
                                            rndRange(-3.1f, 3.1f), yawOnly ? 0.0f : rndRange(-1.5f, 1.5f), yawOnly ? 0.0f : rndRange(-1.5f, 1.5f));
            check(s.getShapeType() == (yawOnly ? MultiShape::MST_YawedBox : MultiShape::MST_OrientedBox) || s.getShapeType() == MultiShape::MST_AxialBox, "rotated box type");
            const AxialBox box = s.getBoundingBox();
            Vector c[8];
            corners(s, c);
            // every corner inside the box (within float rounding of the world coordinates) and every face of the box touched by a corner
            const float tol = 2e-3f;
            bool inside = true;
            float minX = c[0].x, maxX = c[0].x, minY = c[0].y, maxY = c[0].y, minZ = c[0].z, maxZ = c[0].z;
            for (int k = 0; k < 8; ++k)
            {
                inside = inside && c[k].x >= box.getMin().x - tol && c[k].x <= box.getMax().x + tol && c[k].y >= box.getMin().y - tol && c[k].y <= box.getMax().y + tol &&
                         c[k].z >= box.getMin().z - tol && c[k].z <= box.getMax().z + tol;
                minX = std::fmin(minX, c[k].x); maxX = std::fmax(maxX, c[k].x);
                minY = std::fmin(minY, c[k].y); maxY = std::fmax(maxY, c[k].y);
                minZ = std::fmin(minZ, c[k].z); maxZ = std::fmax(maxZ, c[k].z);
            }
            check(inside, "the bounding box of an oriented box contains its corners");
            check(std::fabs(minX - box.getMin().x) <= tol && std::fabs(maxX - box.getMax().x) <= tol && std::fabs(minY - box.getMin().y) <= tol &&
                  std::fabs(maxY - box.getMax().y) <= tol && std::fabs(minZ - box.getMin().z) <= tol && std::fabs(maxZ - box.getMax().z) <= tol,
                  "the bounding box of an oriented box is tight");
            // the extent the spatial database and the walk harness ask for
            const SimpleExtent extent(s);
            const AxialBox fromExtent = extent.getBoundingBox();
            check(fromExtent.getMin() == box.getMin() && fromExtent.getMax() == box.getMax(), "SimpleExtent::getBoundingBox of an oriented shape");
        }
        // a 1 x 0.6 box turned by 45 degrees: about 1.13 m wide, where the axis aligned stand-in said 1 m
        const MultiShape turned = rotatedBox(Vector(0, 0, 0), 0.5f, 1.0f, 0.3f, 0.785398f, 0.0f, 0.0f);
        const AxialBox b = turned.getBoundingBox();
        check(std::fabs((b.getMax().x - b.getMin().x) - 1.1314f) < 1e-3f && std::fabs((b.getMax().z - b.getMin().z) - 1.1314f) < 1e-3f, "45 degree box width");
    }

    void testPointsAndClosest()
    {
        for (int i = 0; i < 2000; ++i)
        {
            const MultiShape s = rotatedBox(Vector(rndRange(-50, 50), rndRange(-5, 5), rndRange(-50, 50)), rndRange(0.5f, 5), rndRange(0.5f, 5), rndRange(0.5f, 5),
                                            rndRange(-3.1f, 3.1f), (i & 1) ? 0.0f : rndRange(-1.5f, 1.5f), (i & 1) ? 0.0f : rndRange(-1.5f, 1.5f));
            const float u = rndRange(-1.6f, 1.6f), v = rndRange(-1.6f, 1.6f), w = rndRange(-1.6f, 1.6f);
            const Vector p = s.getCenter() + s.getAxisX() * (u * s.getExtentX()) + s.getAxisY() * (v * s.getExtentY()) + s.getAxisZ() * (w * s.getExtentZ());
            const bool clearlyInside = std::fabs(u) < 0.98f && std::fabs(v) < 0.98f && std::fabs(w) < 0.98f;
            const bool clearlyOutside = std::fabs(u) > 1.02f || std::fabs(v) > 1.02f || std::fabs(w) > 1.02f;
            const int result = Containment3d::TestPointShape(p, s);
            if (clearlyInside)
                check(result == CR_Inside, "a point inside an oriented box");
            if (clearlyOutside)
                check(result == CR_Outside, "a point outside an oriented box");
            // the closest point: inside it is the point; outside it lies on the box, at the distance of the clamped local coordinates
            const Vector closest = ShapeTests::closestPoint(p, s);
            const double lx = dot(closest - s.getCenter(), s.getAxisX()), ly = dot(closest - s.getCenter(), s.getAxisY()), lz = dot(closest - s.getCenter(), s.getAxisZ());
            check(std::fabs(lx) <= s.getExtentX() + 1e-3 && std::fabs(ly) <= s.getExtentY() + 1e-3 && std::fabs(lz) <= s.getExtentZ() + 1e-3, "the closest point is on the box");
            const double cu = std::fmax(-1.0, std::fmin(1.0, u)), cv = std::fmax(-1.0, std::fmin(1.0, v)), cw = std::fmax(-1.0, std::fmin(1.0, w));
            const double expected = std::sqrt(((u - cu) * s.getExtentX()) * ((u - cu) * s.getExtentX()) + ((v - cv) * s.getExtentY()) * ((v - cv) * s.getExtentY()) +
                                              ((w - cw) * s.getExtentZ()) * ((w - cw) * s.getExtentZ()));
            const double distance = ShapeTests::distancePointShape(p, s);
            check(std::fabs(distance - expected) < 2e-3, "the distance to an oriented box");
        }
    }

    void testRays()
    {
        for (int i = 0; i < 2000; ++i)
        {
            const MultiShape s = rotatedBox(Vector(rndRange(-50, 50), rndRange(-5, 5), rndRange(-50, 50)), rndRange(0.5f, 5), rndRange(0.5f, 5), rndRange(0.5f, 5),
                                            rndRange(-3.1f, 3.1f), (i & 1) ? 0.0f : rndRange(-1.5f, 1.5f), (i & 1) ? 0.0f : rndRange(-1.5f, 1.5f));
            // from outside along -X of the box towards its centre: the +X face, at the distance minus the extent
            const float away = rndRange(1.0f, 20.0f);
            const Vector origin = s.getCenter() + s.getAxisX() * (s.getExtentX() + away);
            const Ray3d ray(origin, -s.getAxisX());
            Intersect3d::ResultData data(true);
            const bool hit = Intersect3d::intersectRayShapeWithData(ray, s, &data);
            check(hit, "a ray towards an oriented box hits it");
            if (hit)
            {
                check(std::fabs(data.m_length - away) < 2e-3f, "the hit distance on an oriented box");
                check(dot(data.m_surfaceNormal, s.getAxisX()) > 0.999, "the hit normal of an oriented box is the face's");
            }
            // the same ray turned away misses
            const Ray3d away1(origin, s.getAxisX());
            check(!Intersect3d::intersectRayShapeWithData(away1, s, nullptr), "a ray away from an oriented box misses");
        }
    }

    void testOverlaps()
    {
        for (int i = 0; i < 2000; ++i)
        {
            const MultiShape s = rotatedBox(Vector(rndRange(-50, 50), rndRange(-5, 5), rndRange(-50, 50)), rndRange(0.5f, 5), rndRange(0.5f, 5), rndRange(0.5f, 5),
                                            rndRange(-3.1f, 3.1f), (i & 1) ? 0.0f : rndRange(-1.5f, 1.5f), (i & 1) ? 0.0f : rndRange(-1.5f, 1.5f));
            // a sphere beside the +Z face: overlapping when its radius exceeds the gap
            const float gap = rndRange(0.1f, 2.0f);
            const Vector center = s.getCenter() + s.getAxisZ() * (s.getExtentZ() + gap);
            const MultiShape touching(Sphere(center, gap + 0.05f)), apart(Sphere(center, gap - 0.05f));
            if (s.getShapeType() == MultiShape::MST_YawedBox || s.getShapeType() == MultiShape::MST_OrientedBox)
            {
                check(ShapeTests::overlap(touching, s) == CR_Overlap, "a sphere reaching into an oriented box overlaps it");
                check(ShapeTests::overlap(apart, s) == CR_Outside, "a sphere short of an oriented box does not overlap it");
                // the original only knows sphere pairs and some cylinder pairs: two boxes never overlap
                check(ShapeTests::overlap(s, s) == CR_Outside, "box / box pairs answer 0");
            }
        }
    }
}

int main()
{
    testBoundingBoxes();
    testPointsAndClosest();
    testRays();
    testOverlaps();
    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    std::printf(s_failures ? "FAILED\n" : "PASSED\n");
    return s_failures ? 1 : 0;
}
