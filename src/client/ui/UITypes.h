// UITypes.h -- UIColor / UIPoint / UISize / UIFloatPoint / UIRect value types of the UI library.
#ifndef SWG_CLIENT_UI_UITYPES_H
#define SWG_CLIENT_UI_UITYPES_H

#include <cstdint>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

typedef int32_t UIScalar;        // `long` in the original (32 bit)
typedef uint32_t UITime;

struct UIColor
{
    UIColor() : r(0), g(0), b(0), a(0) {}
    UIColor(unsigned char nr, unsigned char ng, unsigned char nb) : r(nr), g(ng), b(nb), a(255) {}
    UIColor(unsigned char nr, unsigned char ng, unsigned char nb, unsigned char na) : r(nr), g(ng), b(nb), a(na) {}
    uint32_t FormatRGBA() const { return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b; }
    void Set(unsigned char nr, unsigned char ng, unsigned char nb, unsigned char na) { r = nr; g = ng; b = nb; a = na; }
    void Set(unsigned char nr, unsigned char ng, unsigned char nb) { Set(nr, ng, nb, 255); }
    void Set(const UIColor &c) { Set(c.r, c.g, c.b, c.a); }
    bool operator==(const UIColor &o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
    bool operator!=(const UIColor &o) const { return !(*this == o); }
    unsigned char r, g, b, a;
    static const UIColor white, black, red, yellow, green, cyan, blue, violet;
};

struct UIFloatPoint;

struct UIPoint
{
    UIPoint() : x(0), y(0) {}
    UIPoint(UIScalar nx, UIScalar ny) : x(nx), y(ny) {}
    void Set(UIScalar nx, UIScalar ny) { x = nx; y = ny; }
    UIPoint &operator+=(const UIPoint &r) { x += r.x; y += r.y; return *this; }
    UIPoint &operator-=(const UIPoint &r) { x -= r.x; y -= r.y; return *this; }
    bool operator==(const UIPoint &r) const { return x == r.x && y == r.y; }
    bool operator!=(const UIPoint &r) const { return !(*this == r); }
    UIScalar x, y;
    static const UIPoint zero, one;
};
typedef UIPoint UISize;

inline UIPoint operator+(const UIPoint &l, const UIPoint &r) { return UIPoint(l.x + r.x, l.y + r.y); }
inline UIPoint operator-(const UIPoint &l, const UIPoint &r) { return UIPoint(l.x - r.x, l.y - r.y); }

struct UIFloatPoint
{
    UIFloatPoint() : x(0.0f), y(0.0f) {}
    UIFloatPoint(float nx, float ny) : x(nx), y(ny) {}
    bool operator==(const UIFloatPoint &r) const { return x == r.x && y == r.y; }
    bool operator!=(const UIFloatPoint &r) const { return !(*this == r); }
    float x, y;
    static const UIFloatPoint zero, one;
};

struct UIRect
{
    UIRect() : left(0), top(0), right(0), bottom(0) {}
    UIRect(UIScalar l, UIScalar t, UIScalar r, UIScalar b) : left(l), top(t), right(r), bottom(b) {}
    UIRect(const UIPoint &pt, const UISize &s) : left(pt.x), top(pt.y), right(pt.x + s.x), bottom(pt.y + s.y) {}
    void Set(UIScalar l, UIScalar t, UIScalar r, UIScalar b) { left = l; top = t; right = r; bottom = b; }
    UIScalar Width() const { return right - left; }
    UIScalar Height() const { return bottom - top; }
    UISize Size() const { return UISize(right - left, bottom - top); }
    UIPoint Location() const { return UIPoint(left, top); }
    bool ContainsPoint(const UIPoint &p) const { return p.x >= left && p.x <= right && p.y >= top && p.y <= bottom; }
    bool operator==(const UIRect &o) const { return left == o.left && top == o.top && right == o.right && bottom == o.bottom; }
    bool operator!=(const UIRect &o) const { return !(*this == o); }
    void operator+=(const UIPoint &o) { left += o.x; right += o.x; top += o.y; bottom += o.y; }
    void operator-=(const UIPoint &o) { left -= o.x; right -= o.x; top -= o.y; bottom -= o.y; }
    UIScalar left, top, right, bottom;
    static const UIRect zero;
};

// x87 `fistp` as used by the CRT _ftol: truncates toward zero; out-of-range / NaN yields the "integer indefinite" 0x80000000.
inline int32_t UIFtol(double v)
{
    if (!(v > -2147483649.0 && v < 2147483648.0))
        return static_cast<int32_t>(0x80000000u);
    return static_cast<int32_t>(v);
}

SWG_PORTABLE_LAYOUT(sizeof(UIColor) == 4, "UIColor layout");
SWG_PORTABLE_LAYOUT(sizeof(UIPoint) == 8 && sizeof(UIRect) == 16, "UIPoint/UIRect layout");

#endif
