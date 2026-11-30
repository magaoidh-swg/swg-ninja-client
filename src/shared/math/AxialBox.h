// AxialBox.h -- axis aligned bounding box {min, max}.
#ifndef SWG_SHARED_MATH_AXIALBOX_H
#define SWG_SHARED_MATH_AXIALBOX_H

#include "Vector.h"
#include "Range.h"
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AxialBox
{
public:
    typedef std::vector<Vector> VertexList;

    AxialBox();
    AxialBox(const Vector &cornerA, const Vector &cornerB);
    AxialBox(const Range &rX, const Range &rY, const Range &rZ);
    AxialBox(const AxialBox &boxA, const AxialBox &boxB);

    void clear();
    void add(const Vector &v);
    void addMin(const Vector &v);
    void addMax(const Vector &v);
    void add(const VertexList &vertices);
    void add(const AxialBox &box);
    bool contains(const Vector &v) const;
    bool contains(const AxialBox &box) const;
    bool isEmpty() const;
    Range getRangeX() const;
    Range getRangeY() const;
    Range getRangeZ() const;
    bool intersects(const AxialBox &other) const;

    const Vector &getMin() const { return m_min; }
    const Vector &getMax() const { return m_max; }
    void setMin(const Vector &v) { m_min = v; }
    void setMax(const Vector &v) { m_max = v; }
    float getWidth() const { return m_max.x - m_min.x; }
    float getHeight() const { return m_max.y - m_min.y; }
    float getDepth() const { return m_max.z - m_min.z; }
    Vector getSize() const { return m_max - m_min; }
    Vector getCenter() const { return (m_max + m_min) / 2.0f; }
    Vector getDelta() const { return (m_max - m_min) / 2.0f; }
    float getRadius() const { return getDelta().magnitude(); }
    float getRadiusSquared() const { return getDelta().magnitudeSquared(); }
    Vector getBase() const { return Vector((m_min.x + m_max.x) / 2.0f, m_min.y, (m_min.z + m_max.z) / 2.0f); }
    Vector getCorner(int whichCorner) const;
    float getVolume() const { return (m_max.x - m_min.x) * (m_max.y - m_min.y) * (m_max.z - m_min.z); }
    float getArea() const { const Vector v = getSize(); return ((v.x * v.y) + (v.y * v.z) + (v.z * v.x)) * 2.0f; }
    const Vector &getAxisX() const { return Vector::unitX; }
    const Vector &getAxisY() const { return Vector::unitY; }
    const Vector &getAxisZ() const { return Vector::unitZ; }
    float getExtentX() const { return (m_max.x - m_min.x) / 2.0f; }
    float getExtentY() const { return (m_max.y - m_min.y) / 2.0f; }
    float getExtentZ() const { return (m_max.z - m_min.z) / 2.0f; }

protected:
    Vector m_min;
    Vector m_max;
};

SWG_PORTABLE_LAYOUT(sizeof(AxialBox) == 24, "AxialBox is {Vector min; Vector max}");

#endif
