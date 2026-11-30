// MultiShape.h -- generic oriented sphere / cylinder / box record used by SimpleExtent and CollisionMesh bounds.
#ifndef SWG_SHARED_COLLISION_MULTISHAPE_H
#define SWG_SHARED_COLLISION_MULTISHAPE_H

#include "Shapes3d.h"
#include "AxialBox.h"
#include "Transform.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct OrientedCylinder;
struct YawedBox;
struct OrientedBox;

class MultiShape
{
public:
    enum BaseType { MSBT_Sphere = 0, MSBT_Cylinder = 1, MSBT_Box = 2, MSBT_Count = 3, MSBT_Invalid = 4 };
    enum ShapeType { MST_Sphere = 0, MST_Cylinder = 1, MST_OrientedCylinder = 2, MST_AxialBox = 3, MST_YawedBox = 4,
                     MST_OrientedBox = 5, MST_Count = 6, MST_Invalid = 7 };

    MultiShape();
    MultiShape(BaseType baseType, ShapeType shapeType, const Vector &center, const Vector &axisX, const Vector &axisY,
               const Vector &axisZ, float extentX, float extentY, float extentZ);
    MultiShape(BaseType baseType, const Vector &center, const Vector &axisX, const Vector &axisY, const Vector &axisZ,
               float extentX, float extentY, float extentZ);
    explicit MultiShape(const Sphere &sphere);
    explicit MultiShape(const Cylinder &cylinder);
    explicit MultiShape(const AxialBox &box);
    // the three constructors from the oriented sharedMath records (the client never calls them: no caller in the image, they complete the class)
    explicit MultiShape(const OrientedCylinder &cylinder);
    explicit MultiShape(const YawedBox &box);
    explicit MultiShape(const OrientedBox &box);

    BaseType getBaseType() const { return static_cast<BaseType>(m_baseType); }
    ShapeType getShapeType() const { return static_cast<ShapeType>(m_shapeType); }
    const Vector &getCenter() const { return m_center; }
    const Vector &getAxisX() const { return m_axisX; }
    const Vector &getAxisY() const { return m_axisY; }
    const Vector &getAxisZ() const { return m_axisZ; }
    float getExtentX() const { return m_extentX; }
    float getExtentY() const { return m_extentY; }
    float getExtentZ() const { return m_extentZ; }

    void updateShapeType();

    // SimpleExtent's vtable slot 15
    float calcAvoidanceRadius() const;
    Transform getTransform_p2l() const;

    Sphere getBoundingSphere() const;
    AxialBox getBoundingBox() const;
    Sphere getSphere() const;
    Cylinder getCylinder() const;
    OrientedCylinder getOrientedCylinder() const;   // base = centre - extentY * axisY, axis = normalize(axisY), radius extentX, height 2 extentY
    AxialBox getAxialBox() const;
    YawedBox getYawedBox() const;              // base = centre - extentY * axisY, axisX / axisZ, extentX / extentZ, height 2 extentY
    OrientedBox getOrientedBox() const;        // centre, the three axes, the three extents
    Sphere getLocalSphere() const;
    Cylinder getLocalCylinder() const;
    AxialBox getLocalAxialBox() const;
    Transform getTransform_l2p() const;

private:
    int m_baseType;
    int m_shapeType;
    Vector m_center;
    Vector m_axisX;
    Vector m_axisY;
    Vector m_axisZ;
    float m_extentX;
    float m_extentY;
    float m_extentZ;
};

SWG_ORIGINAL_LAYOUT(sizeof(MultiShape) == 0x44, "MultiShape is 0x44 bytes (SimpleExtent copies 0x11 dwords from +8)");

namespace ShapeUtils
{
    MultiShape translate(const MultiShape &shape, const Vector &t);
    MultiShape transform(const MultiShape &shape, const Transform &tform, float scale);
    Line3d transform_p2l(const Line3d &line, const Transform &l2p, float scale);
}

#endif
