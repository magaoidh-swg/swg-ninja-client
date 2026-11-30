// Rectangle2d.cpp -- see Rectangle2d.h.
#include "Rectangle2d.h"
#include "Line2d.h"
#include "X87Precision.h"

// no abs: x0 + (x1 - x0) * 0.5
Vector2d Rectangle2d::getCenter() const
{
    const X87::Rounder q;
    return Vector2d(static_cast<float>(q(q(q(static_cast<double>(x1) - x0) * 0.5f) + x0)),
                    static_cast<float>(q(q(q(static_cast<double>(y1) - y0) * 0.5f) + y0)));
}

// handles both corner orderings; bounds inclusive
bool Rectangle2d::isWithin(float x, float y) const
{
    const float lx = (x0 < x1) ? x0 : x1, hx = (x0 < x1) ? x1 : x0;
    const float ly = (y0 < y1) ? y0 : y1, hy = (y0 < y1) ? y1 : y0;
    return lx <= x && x <= hx && ly <= y && y <= hy;
}

bool Rectangle2d::isWithin(const Vector2d &p) const { return isWithin(p.x, p.y); }

void Rectangle2d::expand(const Vector2d &p) { expand(p.x, p.y); }

void Rectangle2d::translate(const Vector2d &p)
{
    x0 = p.x + x0;
    y0 = p.y + y0;
    x1 = p.x + x1;
    y1 = p.y + y1;
}

// scale about the centre
void Rectangle2d::scale(float s)
{
    const Vector2d c = getCenter();
    const X87::Rounder q;
    x0 = static_cast<float>(q(q(q(static_cast<double>(x0) - c.x) * s) + c.x));
    y0 = static_cast<float>(q(q(q(static_cast<double>(y0) - c.y) * s) + c.y));
    x1 = static_cast<float>(q(q(q(static_cast<double>(x1) - c.x) * s) + c.x));
    y1 = static_cast<float>(q(q(q(static_cast<double>(y1) - c.y) * s) + c.y));
}

namespace
{
    // Used: is v inside [min(a,b), max(a,b)] (inclusive)
    inline bool withinRange(float a, float v, float b)
    {
        if (a > b)
        {
            const float t = a;
            a = b;
            b = t;
        }
        return a <= v && v <= b;
    }

    bool edgeHit(const Line2d &line, const Vector2d &a, const Vector2d &b)
    {
        Vector2d hit;
        return line.findIntersection(a, b, hit) && withinRange(a.x, hit.x, b.x) && withinRange(a.y, hit.y, b.y);
    }
}

// does the infinite line cross any of the four edges (v0->v1->v2->v3->v0)?
bool Rectangle2d::intersects(const Line2d &line) const
{
    const Vector2d v0(x0, y0), v1(x1, y0), v2(x1, y1), v3(x0, y1);
    return edgeHit(line, v0, v1) || edgeHit(line, v1, v2) || edgeHit(line, v2, v3) || edgeHit(line, v3, v0);
}
