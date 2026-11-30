// ShapeUtils.h -- sharedMath "core" shape records, their member functions and the ShapeUtils namespace-level functions that are not
// defined in src/shared/collision.
//
// Contents:
//   ShapeUtils        transform(OrientedCylinder), transform_p2l(Segment3d), translate(Sphere / Cylinder / AxialBox),
//                     transform_rt(Sphere), transform_yt(Sphere), transform_t(Cylinder), transform_yt(AxialBox),
//                     transform_rt(Cylinder / OrientedCylinder / AxialBox), scale(OrientedCylinder / YawedBox / OrientedBox),
//                     inflate(Sphere / Cylinder)
//   Range             enclose (2, 3 or 4 ranges), random
//   Torus             transformToLocal, transformToWorld, rotateToLocal, rotateToWorld
//   Cylinder          top circle, base circle
//   OrientedBox       ctor(parts), ctor(AxialBox, Transform), ctor(AxialBox), ctor(YawedBox), getFacePlane,
//                     getLocalShape, getTransform_l2p, getTransform_p2l, transform / rotate to local / world, getCorner
//   YawedBox          ctor(AxialBox, yaw), getRangeY, getLocalShape, getTransform_l2p / p2l, transform / rotate to local / world
//   OrientedCylinder  ctor(Cylinder), ctor(Cylinder, Transform), getAxisSegment, base / top circle,
//                     getLocalShape, getTransform_l2p / p2l, transform / rotate to local / world
//   Ribbon3d          ctors, getPlane, getEdgeA / getEdgeB
//
// Layouts (sizes asserted):
//   OrientedCylinder  { Vector base @0; Vector axis @0xc (unit); float radius @0x18; float height @0x1c }                      0x20
//   YawedBox          { Vector base @0; Vector axisX @0xc; Vector axisZ @0x18; float extentX @0x24; extentZ @0x28; height @0x2c } 0x30
//   OrientedBox       { Vector center @0; axisX @0xc; axisY @0x18; axisZ @0x24; float extentX @0x30; extentY @0x34; extentZ @0x38 } 0x3c
//   Torus             { Vector center @0; axis @0xc; tangent @0x18; binormal @0x24; float majorRadius @0x30; minorRadius @0x34 }   0x38
//   OrientedCircle    { Vector center @0; Vector normal @0xc; float radius @0x18 }                                                  0x1c
//   Ribbon3d          { Vector pointA @0; pointB @0xc; dir @0x18 }                                                                 0x24
// The collision library's Cylinder {Vector m_base; float m_radius, m_height}, Segment3d {Vector m_begin, m_end}, Line3d {m_point, m_normal}
// and Plane3d {Vector point, normal} (src/shared/collision) are used through templates that only require those public members, so
// sharedMath does not depend on sharedCollision.
// x87 notes: every sum is evaluated with the original association (see the .cpp), intermediate values stay in extended precision
// (= double at the 53 bit precision control the client runs with) and are rounded to float only where the original stored them.
#ifndef SWG_SHARED_MATH_SHAPEUTILS_H
#define SWG_SHARED_MATH_SHAPEUTILS_H

#include "AxialBox.h"
#include "Range.h"
#include "Sphere.h"
#include "Transform.h"
#include "Vector.h"

#include <type_traits>
#include <utility>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace ShapeUtilsDetail
{
    // detection of the public members of the collision library's Cylinder / Segment3d / Line3d / Plane3d (no include of sharedCollision needed)
    template <class C, class = void> struct IsCylinder : std::false_type {};
    template <class C> struct IsCylinder<C, decltype((void)std::declval<const C &>().m_base, (void)std::declval<const C &>().m_radius, (void)std::declval<const C &>().m_height)> : std::true_type {};
    template <class S, class = void> struct IsSegment : std::false_type {};
    template <class S> struct IsSegment<S, decltype((void)std::declval<const S &>().m_begin, (void)std::declval<const S &>().m_end)> : std::true_type {};
    template <class L, class = void> struct IsLine : std::false_type {};
    template <class L> struct IsLine<L, decltype((void)std::declval<const L &>().m_point, (void)std::declval<const L &>().m_normal)> : std::true_type {};
    template <class P, class = void> struct IsPlane : std::false_type {};
    template <class P> struct IsPlane<P, decltype((void)std::declval<const P &>().point, (void)std::declval<const P &>().normal)> : std::true_type {};

    // frame helpers shared by the shape classes
    Vector rotateToWorldChain(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &v);      // temp = 0; += a1 vx; += a2 vy; += a3 vz
    Vector rotateToLocalZYX(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &v);         // dot(a_i, v) as ((z + y) + x)
    Vector rotateToLocalZXY(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &v);         // dot(a_i, v) as ((z + x) + y)
    Vector crossX87(const Vector &a, const Vector &b);
    Transform frameTransform(const Vector &a1, const Vector &a2, const Vector &a3, const Vector &t);        // columns a1 a2 a3, translation t
    Transform invertedTransform(const Transform &l2p);                                                      // identity.invert(l2p)

    // shared bodies (work on these float groups)
    void translateCylinderRaw(const Vector &base, const Vector &delta, Vector &outBase);
    void transformTCylinderRaw(const Vector &base, const Transform &t, Vector &outBase);
    void inflateCylinderRaw(const Vector &base, float radius, float height, float amount, Vector &outBase, float &outRadius, float &outHeight);
    void transformP2lSegmentRaw(const Vector &begin, const Vector &end, const Transform &t, float scale, Vector &outBegin, Vector &outEnd);
}

struct OrientedCircle
{
    Vector center;
    Vector normal;
    float  radius;

    OrientedCircle() : center(), normal(), radius(0.0f) {}
    OrientedCircle(const Vector &c, const Vector &n, float r) : center(c), normal(n), radius(r) {}   // outside the range, plain copy
};

struct OrientedCylinder
{
    Vector base;
    Vector axis;
    float  radius;
    float  height;

    OrientedCylinder() : base(), axis(), radius(0.0f), height(0.0f) {}
    OrientedCylinder(const Vector &b, const Vector &a, float r, float h) : base(b), axis(a), radius(r), height(h) {}
    // base copied, axis = unitY
    template <class Cyl, class = typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value>::type>
    explicit OrientedCylinder(const Cyl &c) : base(c.m_base), axis(Vector::unitY), radius(c.m_radius), height(c.m_height) {}
    // base transformed as a point, axis = unitY rotated
    template <class Cyl, class = typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value>::type>
    OrientedCylinder(const Cyl &c, const Transform &t) : base(), axis(), radius(c.m_radius), height(c.m_height) { init(c.m_base, t); }

    // base -> base + axis * height
    template <class Seg, class = typename std::enable_if<ShapeUtilsDetail::IsSegment<Seg>::value>::type>
    Seg getAxisSegment() const { Vector end; axisSegmentEnd(end); return Seg(base, end); }
    OrientedCircle getBaseCircle() const;
    OrientedCircle getTopCircle() const;
    template <class Cyl, class = typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value>::type>
    Cyl getLocalShape() const { Vector b; float r, h; localShape(b, r, h); return Cyl(b, r, h); }
    Transform getTransform_l2p() const;
    Transform getTransform_p2l() const;
    Vector transformToLocal(const Vector &v) const;
    Vector transformToWorld(const Vector &v) const;
    Vector rotateToLocal(const Vector &v) const;
    Vector rotateToWorld(const Vector &v) const;

private:
    void init(const Vector &cylinderBase, const Transform &t);
    void axisSegmentEnd(Vector &end) const;
    void localShape(Vector &outBase, float &outRadius, float &outHeight) const;
};

struct YawedBox
{
    Vector base;
    Vector axisX;
    Vector axisZ;
    float  extentX;
    float  extentZ;
    float  height;

    YawedBox() : base(), axisX(), axisZ(), extentX(0.0f), extentZ(0.0f), height(0.0f) {}
    YawedBox(const AxialBox &box, float yaw);

    Range getRangeY() const;
    AxialBox getLocalShape() const;
    Transform getTransform_l2p() const;
    Transform getTransform_p2l() const;
    Vector transformToLocal(const Vector &v) const;
    Vector transformToWorld(const Vector &v) const;
    Vector rotateToLocal(const Vector &v) const;
    Vector rotateToWorld(const Vector &v) const;
};

struct OrientedBox
{
    Vector center;
    Vector axisX;
    Vector axisY;
    Vector axisZ;
    float  extentX;
    float  extentY;
    float  extentZ;

    OrientedBox() : center(), axisX(), axisY(), axisZ(), extentX(0.0f), extentY(0.0f), extentZ(0.0f) {}
    OrientedBox(const Vector &c, const Vector &x, const Vector &y, const Vector &z, float ex, float ey, float ez)
        : center(c), axisX(x), axisY(y), axisZ(z), extentX(ex), extentY(ey), extentZ(ez) {}
    OrientedBox(const AxialBox &box, const Transform &t);
    explicit OrientedBox(const AxialBox &box);
    explicit OrientedBox(const YawedBox &box);

    // face 0..2 = +X +Y +Z, 3..5 = -X -Y -Z; the plane's point is the face centre and its normal the (normalised) outward axis.  An
    // invalid face gives point = normal = (0,0,0).
    template <class Plane, class = typename std::enable_if<ShapeUtilsDetail::IsPlane<Plane>::value>::type>
    Plane getFacePlane(int whichFace) const { Plane p; facePlane(whichFace, p.point, p.normal); return p; }
    AxialBox getLocalShape() const;
    Transform getTransform_l2p() const;
    Transform getTransform_p2l() const;
    Vector transformToLocal(const Vector &v) const;
    Vector transformToWorld(const Vector &v) const;
    Vector rotateToLocal(const Vector &v) const;
    Vector rotateToWorld(const Vector &v) const;
    // corner 0..7 = centre -/+ axisX * extentX (bit 0), -/+ axisZ * extentZ (bit 1), -/+ axisY * extentY (bit 2); any other
    // index gives (0, 0, 0)
    Vector getCorner(int whichCorner) const;

private:
    void facePlane(int whichFace, Vector &point, Vector &normal) const;
};

struct Torus
{
    Vector center;
    Vector axis;
    Vector tangent;
    Vector binormal;
    float  majorRadius;
    float  minorRadius;

    Torus() : center(), axis(), tangent(), binormal(), majorRadius(0.0f), minorRadius(0.0f) {}

    Vector transformToLocal(const Vector &v) const;
    Vector transformToWorld(const Vector &v) const;
    Vector rotateToLocal(const Vector &v) const;
    Vector rotateToWorld(const Vector &v) const;
};

struct Ribbon3d
{
    Vector pointA;
    Vector pointB;
    Vector dir;

    Ribbon3d() : pointA(), pointB(), dir() {}
    Ribbon3d(const Vector &a, const Vector &b, const Vector &d) : pointA(a), pointB(b), dir(d) {}
    template <class Seg>
    Ribbon3d(const Seg &seg, const Vector &d, typename std::enable_if<ShapeUtilsDetail::IsSegment<Seg>::value>::type * = nullptr)
        : pointA(seg.m_begin), pointB(seg.m_end), dir(d) {}
    template <class Line>
    Ribbon3d(const Line &line, const Vector &delta, typename std::enable_if<ShapeUtilsDetail::IsLine<Line>::value, int>::type * = nullptr)
        : pointA(line.m_point), pointB(), dir(line.m_normal) { setBFromDelta(line.m_point, delta); }

    // plane through pointA with normal normalize((pointB - pointA) x dir)
    template <class Plane, class = typename std::enable_if<ShapeUtilsDetail::IsPlane<Plane>::value>::type>
    Plane getPlane() const { Plane p; planeParts(p.point, p.normal); return p; }
    template <class Line, class = typename std::enable_if<ShapeUtilsDetail::IsLine<Line>::value>::type>
    Line getEdgeA() const { return Line(pointA, dir); }
    template <class Line, class = typename std::enable_if<ShapeUtilsDetail::IsLine<Line>::value>::type>
    Line getEdgeB() const { return Line(pointB, dir); }

private:
    void setBFromDelta(const Vector &point, const Vector &delta);
    void planeParts(Vector &point, Vector &normal) const;
};

SWG_PORTABLE_LAYOUT(sizeof(OrientedCircle) == 0x1c, "OrientedCircle is 7 floats");
SWG_PORTABLE_LAYOUT(sizeof(OrientedCylinder) == 0x20, "OrientedCylinder is 8 floats");
SWG_PORTABLE_LAYOUT(sizeof(YawedBox) == 0x30, "YawedBox is 12 floats");
SWG_PORTABLE_LAYOUT(sizeof(OrientedBox) == 0x3c, "OrientedBox is 15 floats");
SWG_PORTABLE_LAYOUT(sizeof(Torus) == 0x38, "Torus is 14 floats");
SWG_PORTABLE_LAYOUT(sizeof(Ribbon3d) == 0x24, "Ribbon3d is 9 floats");

namespace ShapeUtilsDetail
{
    void transformRtCylinderRaw(const Vector &base, float radius, float height, const Transform &t, OrientedCylinder &out);
}

namespace ShapeUtils
{
    OrientedCylinder transform(const OrientedCylinder &cylinder, const Transform &tform, float scaleFactor);

    Sphere   translate(const Sphere &sphere, const Vector &t);
    AxialBox translate(const AxialBox &box, const Vector &t);
    template <class Cyl>
    typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value, Cyl>::type translate(const Cyl &cylinder, const Vector &t)
    {
        Vector base;
        ShapeUtilsDetail::translateCylinderRaw(cylinder.m_base, t, base);
        return Cyl(base, cylinder.m_radius, cylinder.m_height);
    }

    Sphere transform_rt(const Sphere &sphere, const Transform &t);
    Sphere transform_yt(const Sphere &sphere, const Transform &t);
    template <class Cyl>
    typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value, Cyl>::type transform_t(const Cyl &cylinder, const Transform &t)
    {
        Vector base;
        ShapeUtilsDetail::transformTCylinderRaw(cylinder.m_base, t, base);
        return Cyl(base, cylinder.m_radius, cylinder.m_height);
    }
    YawedBox transform_yt(const AxialBox &box, const Transform &t);
    template <class Cyl>
    typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value, OrientedCylinder>::type transform_rt(const Cyl &cylinder, const Transform &t)
    {
        OrientedCylinder result;
        ShapeUtilsDetail::transformRtCylinderRaw(cylinder.m_base, cylinder.m_radius, cylinder.m_height, t, result);
        return result;
    }
    OrientedCylinder transform_rt(const OrientedCylinder &cylinder, const Transform &t);
    OrientedBox      transform_rt(const AxialBox &box, const Transform &t);

    template <class Seg>
    typename std::enable_if<ShapeUtilsDetail::IsSegment<Seg>::value, Seg>::type transform_p2l(const Seg &segment, const Transform &t, float scaleFactor)
    {
        Vector b, e;
        ShapeUtilsDetail::transformP2lSegmentRaw(segment.m_begin, segment.m_end, t, scaleFactor, b, e);
        return Seg(b, e);
    }

    OrientedCylinder scale(const OrientedCylinder &cylinder, float scaleFactor);
    YawedBox         scale(const YawedBox &box, float scaleFactor);
    OrientedBox      scale(const OrientedBox &box, float scaleFactor);

    Sphere inflate(const Sphere &sphere, float amount);
    template <class Cyl>
    typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value, Cyl>::type inflate(const Cyl &cylinder, float amount)
    {
        Vector base;
        float radius, height;
        ShapeUtilsDetail::inflateCylinderRaw(cylinder.m_base, cylinder.m_radius, cylinder.m_height, amount, base, radius, height);
        return Cyl(base, radius, height);
    }

    // the circles on top of / below a Cylinder as a Sphere record {center, radius}
    template <class Cyl>
    typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value, Sphere>::type getTopCircle(const Cyl &c)
    {
        return Sphere(Vector(c.m_base.x, static_cast<float>(static_cast<double>(c.m_height) + c.m_base.y), c.m_base.z), c.m_radius);
    }
    template <class Cyl>
    typename std::enable_if<ShapeUtilsDetail::IsCylinder<Cyl>::value, Sphere>::type getBaseCircle(const Cyl &c)
    {
        return Sphere(c.m_base, c.m_radius);
    }
}

namespace RangeUtils
{
    // Range::enclose.  This is the one body; sharedCollision's Intersect3d::EncloseRanges (2, 3 and 4 ranges) forward here
    Range enclose(const Range &a, const Range &b);
    Range enclose(const Range &a, const Range &b, const Range &c);                    // enclose(enclose(a, b), c)
    Range enclose(const Range &a, const Range &b, const Range &c, const Range &d);   // enclose(enclose(a, b), enclose(c, d))
    // a uniformly distributed value between the two ends (either order) of the range, drawn from the global sharedRandom
    float random(const Range &range);
}

#endif
