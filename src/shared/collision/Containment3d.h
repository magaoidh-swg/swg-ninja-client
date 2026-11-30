// Containment3d.h -- the subset of sharedCollision's Containment1d / Containment3d and sharedMath's ShapeUtils that the
// extent classes call.
#ifndef SWG_SHARED_COLLISION_CONTAINMENT3D_H
#define SWG_SHARED_COLLISION_CONTAINMENT3D_H

#include "CollisionEnums.h"
#include "Shapes3d.h"
#include "AxialBox.h"
#include "Transform.h"
#include "MultiShape.h"
#include <vector>

namespace Containment1d
{
    int TestFloatBelow(float a, float b);
    int TestFloatAbove(float a, float b);
    int TestFloatRange(float value, const Range &range);
    int TestRangeRange(const Range &a, const Range &b);
}

namespace Containment
{
    inline bool isContainment(int c) { return c == CR_Inside || c == CR_TouchingInside || c == CR_Boundary; }
    int ComposeAxisTests(int a, int b);
    int ComposeAxisTests(int a, int b, int c);
}

namespace Containment3d
{
    int TestPointSphere(const Vector &point, const Sphere &sphere);
    int TestPointCylinder(const Vector &point, const Cylinder &cylinder);
    int TestSphereSphere(const Sphere &a, const Sphere &b);
    int TestPointABox(const Vector &point, const AxialBox &box);
    int TestPointYBox(const Vector &point, const YawedBox &box);           // YawedBox: include ShapeUtils.h
    int TestPointOBox(const Vector &point, const OrientedBox &box);        // OrientedBox: include ShapeUtils.h
    int TestPointShape(const Vector &point, const MultiShape &shape);

    AxialBox EncloseABox(const std::vector<Vector> &vertices);
    AxialBox EncloseABox(const Sphere &sphere);
    AxialBox EncloseABox(const Cylinder &cylinder);
    AxialBox EncloseABox(const AxialBox &a, const AxialBox &b);
    Sphere   EncloseSphere(const Cylinder &cylinder);
    Sphere   EncloseSphere(const AxialBox &box);
    Sphere   EncloseSphere(const Vector &a, const Vector &b);
    Sphere   EncloseSphere(const Sphere &s, const Vector &v);
    Sphere   EncloseSphere(const Sphere &a, const Sphere &b);
    Sphere   EncloseSphere(const std::vector<Vector> &vertices);
}

namespace ShapeUtils
{
    Sphere   transform(const Sphere &sphere, const Transform &tform, float scale);
    AxialBox transform(const AxialBox &box, const Transform &tform, float scale);
    Cylinder transform(const Cylinder &cylinder, const Transform &tform, float scale);
}

#endif
