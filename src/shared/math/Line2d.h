// Line2d.h -- 2D line {normal, c}: signed distance = normal.p + c.
#ifndef SWG_SHARED_MATH_LINE2D_H
#define SWG_SHARED_MATH_LINE2D_H

#include "Vector2d.h"
#include "X87Precision.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Line2d
{
public:
    Line2d() : m_normal(1.0f, 0.0f), m_c(0.0f) {}
    Line2d(const Vector2d &normal, float c) : m_normal(normal), m_c(c) {}
    Line2d(const Vector2d &p0, const Vector2d &p1) : m_normal(), m_c(0.0f) { set(p0, p1); }
    Line2d(float x0, float y0, float x1, float y1) : m_normal(), m_c(0.0f) { set(Vector2d(x0, y0), Vector2d(x1, y1)); }

    void set(const Vector2d &normal, float c) { m_normal = normal; m_c = c; }
    void set(const Vector2d &p0, const Vector2d &p1)
    {
        m_normal.set(-p1.y + p0.y, p1.x - p0.x);
        if (!m_normal.normalize())
            m_normal.set(1.0f, 0.0f);
        m_c = -m_normal.dot(p0);
    }
    const Vector2d &getNormal() const { return m_normal; }
    float getC() const { return m_c; }

    // the two products are formed and summed as x87 extended values, then the caller adds c
    float computeDistanceTo(const Vector2d &p) const
    {
        const X87::Rounder q;
        const double d = q(q(static_cast<double>(p.y) * m_normal.y) + q(static_cast<double>(p.x) * m_normal.x));
        return static_cast<float>(q(d + m_c));
    }
    Vector2d project(const Vector2d &p) const { return p - (m_normal * computeDistanceTo(p)); }

    bool findIntersection(const Vector2d &start, const Vector2d &end, Vector2d &intersection) const
    {
        // distances: first rounded to float, the second kept extended for the sign test and rounded for the quotient
        const X87::Rounder q;
        const double e0 = q(q(q(static_cast<double>(start.x) * m_normal.x) + q(static_cast<double>(m_normal.y) * start.y)) + m_c);
        const double e1 = q(q(q(static_cast<double>(end.x) * m_normal.x) + q(static_cast<double>(end.y) * m_normal.y)) + m_c);
        const float t0 = static_cast<float>(e0), t1 = static_cast<float>(e1);
        if (e1 * t0 > 0.0)
            return false;
        if (t0 == t1)
        {
            intersection = start;
            return true;
        }
        const double t = q(static_cast<double>(t0) / q(static_cast<double>(t0) - t1));
        intersection.x = static_cast<float>(q(q(q(static_cast<double>(end.x) - start.x) * t) + start.x));
        intersection.y = static_cast<float>(q(q(q(static_cast<double>(end.y) - start.y) * t) + start.y));
        return true;
    }

private:
    Vector2d m_normal;
    float    m_c;
};

SWG_PORTABLE_LAYOUT(sizeof(Line2d) == 12, "Line2d is {Vector2d normal; float c}");

#endif
