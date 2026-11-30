// DeadReckoningModel.cpp -- see DeadReckoningModel.h.
#include "DeadReckoningModel.h"
#include "X87Math.h"

#include <cmath>

using X87Math::d;
using X87Math::f;

namespace
{
    const float cs_clampLow = 0.0f;
    const float cs_clampHigh = 1.0f;

    // the 0..1 clamp used by computeVelocity / computePosition: t < 0 -> 0, t > 1 -> 1, otherwise (also NaN) t
    float clamp01(float t)
    {
        if (t < cs_clampLow)
            return cs_clampLow;
        if (t > cs_clampHigh)
            return cs_clampHigh;
        return t;
    }
}

DeadReckoningModel::DeadReckoningModel()
: m_startTransform(), m_startVelocity(0.0f, 0.0f, 0.0f), m_endTransform(), m_endVelocity(0.0f, 0.0f, 0.0f)
{
}

DeadReckoningModel::~DeadReckoningModel() {}

void DeadReckoningModel::set(const Transform &startTransform_w, const Vector &startVelocity_w, const Transform &endTransform_w,
                             const Vector &endVelocity_w)
{
    m_startTransform = startTransform_w;
    m_startVelocity = startVelocity_w;
    m_endTransform = endTransform_w;
    m_endVelocity = endVelocity_w;
}

void DeadReckoningModel::computeTransform(float, Transform &) const {}

// 50 samples t = i * (1/49f).  dx is stored as a float, dy / dz stay in extended precision; length = float(sqrt((dz*dz + dy*dy) + dx*dx) + length)
float DeadReckoningModel::computeLength() const
{
    float lastX = m_startTransform.matrix[0][3];
    float lastY = m_startTransform.matrix[1][3];
    float lastZ = m_startTransform.matrix[2][3];
    float length = 0.0f;
    const float step = 0.020408162847161293f;
    for (int i = 0; i < 50; ++i)
    {
        Transform s(Transform::IF_none);
        computeTransform(f(static_cast<double>(i) * d(step)), s);
        const float px = s.matrix[0][3], py = s.matrix[1][3], pz = s.matrix[2][3];
        const float dx = f(d(lastX) - d(px));
        const double dy = d(lastY) - d(py);
        const double dz = d(lastZ) - d(pz);
        length = f(std::sqrt((dz * dz + dy * dy) + d(dx) * d(dx)) + d(length));
        lastX = px;
        lastY = py;
        lastZ = pz;
    }
    return length;
}

// componentwise (end - start) * t + start, each result stored as a float
void DeadReckoningModel::computeVelocity(float t, Vector &velocity_w) const
{
    const double ct = d(clamp01(t));
    velocity_w.x = f((d(m_endVelocity.x) - d(m_startVelocity.x)) * ct + d(m_startVelocity.x));
    velocity_w.y = f((d(m_endVelocity.y) - d(m_startVelocity.y)) * ct + d(m_startVelocity.y));
    velocity_w.z = f((d(m_endVelocity.z) - d(m_startVelocity.z)) * ct + d(m_startVelocity.z));
}

// cubic Bezier-style basis per component.  With a = ((p3 - 3 p2) + 3 p1) - p0, b = (3 p2 - 6 p1) + 3 p0, c = 3 p1 - 3 p0
//   result = p0 + (((a t t t) + (b t t)) + (c t)).
// x and y round the product 3 p0 to a float (the original spills it to the stack); z keeps it unrounded (in an x87 register in the original).
Vector DeadReckoningModel::computePosition(const Vector *vList, float t) const
{
    const double ct = d(clamp01(t));
    Vector out;
    {
        const double p0 = d(vList[0].x), p1 = d(vList[1].x), p2 = d(vList[2].x), p3 = d(vList[3].x);
        const double threeP0 = d(f(3.0 * p0));
        const double a = ((p3 - 3.0 * p2) + 3.0 * p1) - p0;
        const double b = ((3.0 * p2 - 6.0 * p1) + threeP0);
        const double c = 3.0 * p1 - threeP0;
        out.x = f(p0 + (((a * ct * ct * ct) + (b * ct * ct)) + (c * ct)));
    }
    {
        const double p0 = d(vList[0].y), p1 = d(vList[1].y), p2 = d(vList[2].y), p3 = d(vList[3].y);
        const double threeP0 = d(f(3.0 * p0));
        const double a = ((p3 - 3.0 * p2) + 3.0 * p1) - p0;
        const double b = ((3.0 * p2 - 6.0 * p1) + threeP0);
        const double c = 3.0 * p1 - threeP0;
        out.y = f(p0 + (((a * ct * ct * ct) + (b * ct * ct)) + (c * ct)));
    }
    {
        const double p0 = d(vList[0].z), p1 = d(vList[1].z), p2 = d(vList[2].z), p3 = d(vList[3].z);
        const double threeP0 = 3.0 * p0;
        const double a = ((p3 - 3.0 * p2) + 3.0 * p1) - p0;
        const double b = ((3.0 * p2 - 6.0 * p1) + threeP0);
        const double c = 3.0 * p1 - threeP0;
        out.z = f((((a * ct * ct * ct) + (b * ct * ct)) + (c * ct)) + p0);
    }
    return out;
}
