// AxialBox.cpp -- see AxialBox.h.
#include "AxialBox.h"

AxialBox::AxialBox() : m_min(Vector::maxXYZ), m_max(Vector::negativeMaxXYZ) {}

// per axis the smaller coordinate becomes min.
AxialBox::AxialBox(const Vector &a, const Vector &b)
{
    if (b.x <= a.x)
    {
        m_min.x = b.x;
        m_max.x = a.x;
    }
    else
    {
        m_min.x = a.x;
        m_max.x = b.x;
    }
    if (b.y <= a.y)
    {
        m_min.y = b.y;
        m_max.y = a.y;
    }
    else
    {
        m_min.y = a.y;
        m_max.y = b.y;
    }
    if (a.z < b.z)
    {
        m_min.z = a.z;
        m_max.z = b.z;
    }
    else
    {
        m_min.z = b.z;
        m_max.z = a.z;
    }
}

AxialBox::AxialBox(const Range &rX, const Range &rY, const Range &rZ)
    : m_min(rX.getMin(), rY.getMin(), rZ.getMin()), m_max(rX.getMax(), rY.getMax(), rZ.getMax()) {}

AxialBox::AxialBox(const AxialBox &a, const AxialBox &b) : m_min(a.m_min), m_max(a.m_max) { add(b); }

void AxialBox::clear()
{
    m_min = Vector::maxXYZ;
    m_max = Vector::negativeMaxXYZ;
}

// an empty box (max.x < min.x) is seeded with the point, otherwise it grows per axis (else-if on
// the max side, exactly like the original).
void AxialBox::add(const Vector &v)
{
    if (m_max.x < m_min.x)
    {
        addMin(v);
        addMax(v);
        return;
    }
    if (m_min.x <= v.x)
    {
        if (m_max.x < v.x)
            m_max.x = v.x;
    }
    else
        m_min.x = v.x;
    if (m_min.y <= v.y)
    {
        if (m_max.y < v.y)
            m_max.y = v.y;
    }
    else
        m_min.y = v.y;
    if (v.z < m_min.z)
        m_min.z = v.z;
    else if (m_max.z < v.z)
        m_max.z = v.z;
}

void AxialBox::addMin(const Vector &v)
{
    if (v.x < m_min.x) m_min.x = v.x;
    if (v.y < m_min.y) m_min.y = v.y;
    if (v.z < m_min.z) m_min.z = v.z;
}

void AxialBox::addMax(const Vector &v)
{
    if (m_max.x < v.x) m_max.x = v.x;
    if (m_max.y < v.y) m_max.y = v.y;
    if (m_max.z < v.z) m_max.z = v.z;
}

void AxialBox::add(const VertexList &vertices)
{
    for (size_t i = 0; i < vertices.size(); ++i)
        add(vertices[i]);
}

void AxialBox::add(const AxialBox &b)
{
    addMin(b.m_min);
    addMax(b.m_max);
}

// tests in the order z-min, x-min, y-min, z-max, x-max, y-max
bool AxialBox::contains(const Vector &v) const
{
    if (v.z < m_min.z) return false;
    if (v.x < m_min.x) return false;
    if (v.y < m_min.y) return false;
    if (v.z > m_max.z) return false;
    if (v.x > m_max.x) return false;
    if (v.y > m_max.y) return false;
    return true;
}

bool AxialBox::contains(const AxialBox &b) const { return contains(b.m_min) && contains(b.m_max); }

bool AxialBox::isEmpty() const { return m_max.x < m_min.x; }

Range AxialBox::getRangeX() const { return Range(m_min.x, m_max.x); }
Range AxialBox::getRangeY() const { return Range(m_min.y, m_max.y); }
Range AxialBox::getRangeZ() const { return Range(m_min.z, m_max.z); }

// all six interval-overlap tests (inclusive)
bool AxialBox::intersects(const AxialBox &o) const
{
    return o.m_min.x <= m_max.x && m_min.x <= o.m_max.x &&
           o.m_min.y <= m_max.y && m_min.y <= o.m_max.y &&
           o.m_min.z <= m_max.z && m_min.z <= o.m_max.z;
}

Vector AxialBox::getCorner(int c) const
{
    switch (c)
    {
    case 0: return Vector(m_min.x, m_min.y, m_min.z);
    case 1: return Vector(m_max.x, m_min.y, m_min.z);
    case 2: return Vector(m_min.x, m_min.y, m_max.z);
    case 3: return Vector(m_max.x, m_min.y, m_max.z);
    case 4: return Vector(m_min.x, m_max.y, m_min.z);
    case 5: return Vector(m_max.x, m_max.y, m_min.z);
    case 6: return Vector(m_min.x, m_max.y, m_max.z);
    case 7: return Vector(m_max.x, m_max.y, m_max.z);
    default: return Vector(0.0f, 0.0f, 0.0f);
    }
}
