// Rectangle2d.h -- axis aligned 2D rectangle {x0,y0,x1,y1}.
#ifndef SWG_SHARED_MATH_RECTANGLE2D_H
#define SWG_SHARED_MATH_RECTANGLE2D_H

#include "Vector2d.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Line2d;

class Rectangle2d
{
public:
    float x0, y0, x1, y1;

    Rectangle2d() : x0(0), y0(0), x1(0), y1(0) {}
    Rectangle2d(float nx0, float ny0, float nx1, float ny1) : x0(nx0), y0(ny0), x1(nx1), y1(ny1) {}

    void set(float nx0, float ny0, float nx1, float ny1) { x0 = nx0; y0 = ny0; x1 = nx1; y1 = ny1; }
    float getWidth() const { return std::fabs(x1 - x0); }
    float getHeight() const { return std::fabs(y1 - y0); }
    Vector2d getCenter() const;
    bool isWithin(float x, float y) const;
    bool isWithin(const Vector2d &p) const;
    bool isVector2d() const { return x0 == x1 && y0 == y1; }
    void expand(float x, float y)
    {
        if (x < x0) x0 = x;
        if (y < y0) y0 = y;
        if (x > x1) x1 = x;
        if (y > y1) y1 = y;
    }
    void expand(const Vector2d &p);
    void expand(const Rectangle2d &r)
    {
        expand(r.x0, r.y0);
        expand(r.x1, r.y0);
        expand(r.x0, r.y1);
        expand(r.x1, r.y1);
    }
    void translate(float x, float y) { x0 += x; y0 += y; x1 += x; y1 += y; }
    void translate(const Vector2d &p);
    void scale(float scalar);
    bool intersects(const Rectangle2d &o) const { return !(x1 < o.x0 || x0 > o.x1 || y1 < o.y0 || y0 > o.y1); }
    bool contains(const Rectangle2d &o) const { return o.x0 >= x0 && o.x1 <= x1 && o.y0 >= y0 && o.y1 <= y1; }
    bool intersects(const Line2d &line) const;
    bool operator==(const Rectangle2d &r) const { return x0 == r.x0 && x1 == r.x1 && y0 == r.y0 && y1 == r.y1; }
    bool operator!=(const Rectangle2d &r) const { return !(*this == r); }
};

SWG_PORTABLE_LAYOUT(sizeof(Rectangle2d) == 16, "Rectangle2d is four floats");

#endif
