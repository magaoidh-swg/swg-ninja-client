// DeadReckoningModelOmniDirectional.cpp -- see DeadReckoningModelOmniDirectional.h.  computeTransform read from the assembly.
#include "DeadReckoningModelOmniDirectional.h"
#include "Quaternion.h"
#include "X87Math.h"

#include <cmath>

using X87Math::d;
using X87Math::f;

namespace
{
    const float cs_threshold = 9.999999747378752e-06f;
    const float cs_offsetScale = 0.10000000149011612f;

    // x87 (x*x + y*y) + z*z kept in extended precision (inlined Vector::magnitudeSquared)
    double magnitudeSquared(const Vector &v) { return (d(v.x) * d(v.x) + d(v.y) * d(v.y)) + d(v.z) * d(v.z); }

    // heading offset: normalised velocity (or the local k frame when the velocity is too small) * 0.1, each component stored as a float
    Vector headingOffset(const Vector &velocity, const Transform &transform)
    {
        Vector v = (magnitudeSquared(velocity) < d(cs_threshold)) ? Vector(transform.matrix[0][2], transform.matrix[1][2], transform.matrix[2][2]) : velocity;
        v.normalize();
        return Vector(f(d(v.x) * d(cs_offsetScale)), f(d(v.y) * d(cs_offsetScale)), f(d(v.z) * d(cs_offsetScale)));
    }
}

DeadReckoningModelOmniDirectional::DeadReckoningModelOmniDirectional() : DeadReckoningModel() {}

DeadReckoningModelOmniDirectional::~DeadReckoningModelOmniDirectional() {}

void DeadReckoningModelOmniDirectional::computeTransform(float t, Transform &transform_w) const
{
    // start.magnitudeBetweenSquared(end): unrounded differences, (dz*dz + dy*dy) + dx*dx; the square root is the x87 fsqrt
    {
        const double dx = d(m_startTransform.matrix[0][3]) - d(m_endTransform.matrix[0][3]);
        const double dy = d(m_startTransform.matrix[1][3]) - d(m_endTransform.matrix[1][3]);
        const double dz = d(m_startTransform.matrix[2][3]) - d(m_endTransform.matrix[2][3]);
        if (std::sqrt((dz * dz + dy * dy) + dx * dx) < d(cs_threshold))
        {
            transform_w = m_endTransform;
            return;
        }
    }

    const Vector startOffset = headingOffset(m_startVelocity, m_startTransform);
    const Vector endOffset = headingOffset(m_endVelocity, m_endTransform);

    const Vector startPosition = m_startTransform.getPosition_p();
    const Vector endPosition = m_endTransform.getPosition_p();
    const Vector vList[4] = {
        startPosition,
        Vector(f(d(startOffset.x) + d(startPosition.x)), f(d(startOffset.y) + d(startPosition.y)), f(d(startOffset.z) + d(startPosition.z))),
        Vector(f(d(endPosition.x) - d(endOffset.x)), f(d(endPosition.y) - d(endOffset.y)), f(d(endPosition.z) - d(endOffset.z))),
        endPosition
    };

    const Quaternion startOrientation(m_startTransform);
    const Quaternion endOrientation(m_endTransform);
    const Quaternion orientation(startOrientation.slerp(endOrientation, t));
    orientation.getTransform(&transform_w);
    transform_w.reorthonormalize();
    transform_w.setPosition_p(computePosition(vList, t));
}
