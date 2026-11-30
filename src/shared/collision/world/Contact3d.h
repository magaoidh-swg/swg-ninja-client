// Contact3d.h -- the first contact of a moving shape with a static one: when (as a fraction of the motion), where and with which surface normal.
//
#ifndef SWG_SHARED_COLLISION_WORLD_CONTACT3D_H
#define SWG_SHARED_COLLISION_WORLD_CONTACT3D_H

#include "AxialBox.h"
#include "MultiShape.h"
#include "ShapeUtils.h"
#include "Vector.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BaseExtent;
class CellProperty;

struct Contact
{
    Contact();   // the "no contact" record

    bool m_exists;
    bool m_resolvable;
    float m_time;
    Vector m_point;
    Vector m_normal;
    int m_surfaceId1;
    int m_surfaceId2;
    const CellProperty *m_cell;
    const BaseExtent *m_extent;
    const void *m_surface;

    static const Contact noContact;      // does not exist, resolvable, time FLT_MAX
    static const Contact cantResolve;    // does not exist, not resolvable, time FLT_MAX
};

SWG_ORIGINAL_LAYOUT(sizeof(Contact) == 0x34, "Contact is 13 words");

namespace Contact3d
{
    Contact findContact(const MultiShape &a, const Vector &velocity, const MultiShape &b);

    // the pair functions (sphere A), on the records findContact takes from the MultiShapes
    Contact contactSphereSphere(const Sphere &a, const Vector &v, const Sphere &b);
    Contact contactSphereCylinder(const Sphere &a, const Vector &v, const Cylinder &b);
    Contact contactSphereOrientedCylinder(const Sphere &a, const Vector &v, const OrientedCylinder &b);
    Contact contactSphereAxialBox(const Sphere &a, const Vector &v, const AxialBox &b);
    Contact contactSphereYawedBox(const Sphere &a, const Vector &v, const YawedBox &b);
    Contact contactSphereOrientedBox(const Sphere &a, const Vector &v, const OrientedBox &b);
    Contact contactCylinderSphere(const Cylinder &a, const Vector &v, const Sphere &b);
}

#endif
