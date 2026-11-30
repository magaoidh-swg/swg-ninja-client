// Volume.cpp -- see Volume.h.
#include "Volume.h"
#include "Transform.h"

Volume::Volume(int numberOfPlanes) : m_numberOfPlanes(numberOfPlanes), m_plane(new Plane[static_cast<size_t>(numberOfPlanes > 0 ? numberOfPlanes : 0)]) {}

// numberOfVertices + 1 planes -- plane 0 is the polygon's own plane, plane i is the side plane through
// the origin point and the edge (v[i-1], v[i]), the last one closes the loop with (v[n-1], v[0]).
Volume::Volume(const Vector &originPoint, int numberOfVertices, const Vector *vertexList)
    : m_numberOfPlanes(numberOfVertices + 1), m_plane(new Plane[static_cast<size_t>(numberOfVertices + 1)])
{
    m_plane[0].set(vertexList[0], vertexList[1], vertexList[2]);
    for (int i = 1; i < numberOfVertices; ++i)
        m_plane[i].set(originPoint, vertexList[i - 1], vertexList[i]);
    m_plane[numberOfVertices].set(originPoint, vertexList[numberOfVertices - 1], vertexList[0]);
}

// copy each plane and transform it (Plane::set(other, transform))
Volume::Volume(const Volume &rhs, const Transform &t)
    : m_numberOfPlanes(rhs.m_numberOfPlanes), m_plane(new Plane[static_cast<size_t>(rhs.m_numberOfPlanes)])
{
    for (int i = 0; i < m_numberOfPlanes; ++i)
        m_plane[i].set(rhs.m_plane[i], t);
}

Volume::~Volume() { delete[] m_plane; }

void Volume::setPlane(int index, const Plane &plane) { m_plane[index] = plane; }
const Plane &Volume::getPlane(int index) const { return m_plane[index]; }

bool Volume::contains(const Vector &p) const
{
    for (int i = 0; i < m_numberOfPlanes; ++i)
        if (m_plane[i].computeDistanceTo(p) > 0.0f)
            return false;
    return true;
}

bool Volume::contains(const Sphere &s) const
{
    const float negRadius = -s.getRadius();
    const Vector &c = s.getCenter();
    for (int i = 0; i < m_numberOfPlanes; ++i)
        if (m_plane[i].computeDistanceTo(c) > negRadius)
            return false;
    return true;
}

// DEVIATION: the original's inner loop is `for (j = 0; i < numberOfPoints; ++j)` -- it tests the plane
// index instead of the point index, so it either skips the plane entirely (i >= numberOfPoints) or walks off the
// end of the cloud until some garbage point is outside.  The reconstruction implements the evident intent: every
// plane against every point.
bool Volume::contains(const Vector *pointCloud, int numberOfPoints) const
{
    for (int i = 0; i < m_numberOfPlanes; ++i)
        for (int j = 0; j < numberOfPoints; ++j)
            if (m_plane[i].computeDistanceTo(pointCloud[j]) > 0.0f)
                return false;
    return true;
}

bool Volume::intersects(const Sphere &s) const
{
    const float radius = s.getRadius();
    const Vector &c = s.getCenter();
    for (int i = 0; i < m_numberOfPlanes; ++i)
        if (m_plane[i].computeDistanceTo(c) > radius)
            return false;
    return true;
}

// false only if both end points lie behind (distance < 0) the same plane
bool Volume::intersects(const Vector &start, const Vector &end) const
{
    for (int i = 0; i < m_numberOfPlanes; ++i)
        if (m_plane[i].computeDistanceTo(start) < 0.0f && m_plane[i].computeDistanceTo(end) < 0.0f)
            return false;
    return true;
}

// true if some plane has every point strictly in front of it
bool Volume::fastConservativeExcludes(const Vector *pointCloud, int numberOfPoints) const
{
    for (int i = 0; i < m_numberOfPlanes; ++i)
    {
        bool outside = true;
        for (int j = 0; outside && j < numberOfPoints; ++j)
            outside = m_plane[i].computeDistanceTo(pointCloud[j]) > 0.0f;
        if (outside)
            return true;
    }
    return false;
}

void Volume::transform(const Transform &t)
{
    for (int i = 0; i < m_numberOfPlanes; ++i)
        m_plane[i].transform(t);
}

// re-allocates if the plane counts differ, then plane[i] = transform(source.plane[i])
void Volume::transform(const Volume &source, const Transform &t)
{
    if (m_numberOfPlanes != source.m_numberOfPlanes)
    {
        delete[] m_plane;
        m_numberOfPlanes = source.m_numberOfPlanes;
        m_plane = new Plane[static_cast<size_t>(m_numberOfPlanes)];
    }
    for (int i = 0; i < m_numberOfPlanes; ++i)
        m_plane[i].set(source.m_plane[i], t);
}
