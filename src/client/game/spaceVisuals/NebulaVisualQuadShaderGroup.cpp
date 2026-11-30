// NebulaVisualQuadShaderGroup.cpp -- see NebulaVisualQuadShaderGroup.h.
#include "NebulaVisualQuadShaderGroup.h"

#include "AxialBox.h"
#include "NebulaVisualQuad.h"
#include "Shader.h"
#include "StlportSort.h"

#include <cmath>

namespace
{
    struct QuadSortLess
    {
        // the comparator of the instantiated sort (and friends): *(float *)(a + 0x64) < *(float *)(b + 0x64)
        bool operator()(const NebulaVisualQuad *lhs, const NebulaVisualQuad *rhs) const { return lhs->getSort() < rhs->getSort(); }
    };
}

// the shader is fetched (users + 1), the vector is reserved
NebulaVisualQuadShaderGroup::NebulaVisualQuadShaderGroup(const Shader &shader, int reserveNumQuads, bool ownsQuads) :
    m_shader(&shader),
    m_nebulaVisualQuadVector(),
    m_ownsQuads(ownsQuads),
    m_sphere(),
    m_sphereDirty(true)
{
    m_shader->fetch();
    m_nebulaVisualQuadVector.reserve(static_cast<size_t>(reserveNumQuads));
}

NebulaVisualQuadShaderGroup::~NebulaVisualQuadShaderGroup()
{
    m_shader->release();
    m_shader = nullptr;
    if (m_ownsQuads)
    {
        for (NebulaVisualQuadVector::iterator i = m_nebulaVisualQuadVector.begin(); i != m_nebulaVisualQuadVector.end(); ++i)
            delete *i;
    }
    m_nebulaVisualQuadVector.clear();
}

// reserve(size + rhs.size) then insert(end, rhs.begin, rhs.end)
void NebulaVisualQuadShaderGroup::addDataFromShaderGroup(const NebulaVisualQuadShaderGroup &rhs)
{
    m_nebulaVisualQuadVector.reserve(m_nebulaVisualQuadVector.size() + rhs.m_nebulaVisualQuadVector.size());
    m_nebulaVisualQuadVector.insert(m_nebulaVisualQuadVector.end(), rhs.m_nebulaVisualQuadVector.begin(), rhs.m_nebulaVisualQuadVector.end());
}

// the box of the quad spheres' bounding cubes; the radius is |half extent| summed in the order y, z, x (fld y, fmul y, fld z, fmul z,
// faddp, fld x, fmul x, faddp)
void NebulaVisualQuadShaderGroup::computeSphere() const
{
    AxialBox box;
    for (NebulaVisualQuadVector::const_iterator i = m_nebulaVisualQuadVector.begin(); i != m_nebulaVisualQuadVector.end(); ++i)
    {
        const Sphere &sphere = (*i)->getSphere();
        const Vector &center = sphere.getCenter();
        const float radius = sphere.getRadius();
        const Vector offset(1.0f * radius, 1.0f * radius, 1.0f * radius);   // Vector::xyz111 * radius
        box.add(Vector(center.x - offset.x, center.y - offset.y, center.z - offset.z));
        box.add(Vector(offset.x + center.x, offset.y + center.y, offset.z + center.z));
    }

    const Vector &minimum = box.getMin();
    const Vector &maximum = box.getMax();
    const Vector size(maximum.x - minimum.x, maximum.y - minimum.y, maximum.z - minimum.z);
    const float reciprocal = 1.0f / 2.0f;                                                              // Vector::operator/(float) multiplies by 1 / divisor
    const Vector half(reciprocal * size.x, reciprocal * size.y, reciprocal * size.z);
    const float radiusSquared = half.y * half.y + half.z * half.z + half.x * half.x;
    m_sphere.set(Vector((maximum.x + minimum.x) * 0.5f, (maximum.y + minimum.y) * 0.5f, (maximum.z + minimum.z) * 0.5f), std::sqrt(radiusSquared));
    m_sphereDirty = false;
}

void NebulaVisualQuadShaderGroup::addQuad(const NebulaVisualQuad *quad)
{
    m_nebulaVisualQuadVector.push_back(quad);
}

// the sort key is the negated squared distance to the camera (far quads first), sorted with the STLport introsort of the original
void NebulaVisualQuadShaderGroup::sortQuads(const Vector &cameraPosition_w)
{
    if (m_nebulaVisualQuadVector.empty())
        return;

    for (NebulaVisualQuadVector::const_iterator i = m_nebulaVisualQuadVector.begin(); i != m_nebulaVisualQuadVector.end(); ++i)
    {
        const NebulaVisualQuad *const quad = *i;
        const Vector &center = quad->getSphere().getCenter();
        const float dx = cameraPosition_w.x - center.x;
        const float dy = cameraPosition_w.y - center.y;
        const float dz = cameraPosition_w.z - center.z;
        // summed (dz^2 + dy^2) + dx^2 (fld st(0) fmul st(1) = dz^2, fld st(2) fmul st(3) = dy^2, faddp, fld st(3) fmul st(4) = dx^2, faddp)
        quad->setSort(-((dz * dz + dy * dy) + dx * dx));
    }
    const NebulaVisualQuad **const first = &m_nebulaVisualQuadVector[0];
    StlportSort::sort(first, first + m_nebulaVisualQuadVector.size(), QuadSortLess());
}

bool NebulaVisualQuadShaderGroup::hasQuadWithinRangeSquared(const Vector &point, float rangeSquared) const
{
    for (NebulaVisualQuadVector::const_iterator i = m_nebulaVisualQuadVector.begin(); i != m_nebulaVisualQuadVector.end(); ++i)
    {
        const Vector &center = (*i)->getSphere().getCenter();
        const float dx = center.x - point.x;
        const float dy = center.y - point.y;
        const float dz = center.z - point.z;
        // summed (dz^2 + dy^2) + dx^2
        const float distanceSquared = (dz * dz + dy * dy) + dx * dx;
        if (distanceSquared < rangeSquared)
            return true;
    }
    return false;
}
