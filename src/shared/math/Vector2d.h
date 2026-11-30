// Vector2d.h -- 2-component float vector.
#ifndef SWG_SHARED_MATH_VECTOR2D_H
#define SWG_SHARED_MATH_VECTOR2D_H

#include "MathCommon.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Vector2d
{
public:
    float x, y;

    constexpr Vector2d() : x(0), y(0) {}
    constexpr Vector2d(float nx, float ny) : x(nx), y(ny) {}

    void set(float nx, float ny) { x = nx; y = ny; }
    void makeZero() { x = y = 0.0f; }
    bool isZero() const { return x == 0 && y == 0; }
    float dot(const Vector2d &v) const { return x * v.x + y * v.y; }
    float magnitudeSquared() const { return x * x + y * y; }
    float magnitude() const { return std::sqrt(magnitudeSquared()); }
    float magnitudeBetweenSquared(const Vector2d &v) const { return SharedMath::sqr(x - v.x) + SharedMath::sqr(y - v.y); }
    float magnitudeBetween(const Vector2d &v) const { return std::sqrt(magnitudeBetweenSquared(v)); }
    float theta() const { return std::atan2(x, y); }
    bool normalize()
    {
        const float mag = magnitude();
        if (mag < 0.00001f)
            return false;
        const float m = 1.0f / mag;
        x *= m;
        y *= m;
        return true;
    }

    Vector2d operator-() const { return Vector2d(-x, -y); }
    Vector2d operator+(const Vector2d &r) const { return Vector2d(x + r.x, y + r.y); }
    Vector2d operator-(const Vector2d &r) const { return Vector2d(x - r.x, y - r.y); }
    Vector2d operator*(float s) const { return Vector2d(x * s, y * s); }
    Vector2d operator/(float s) const { const float m = 1.0f / s; return Vector2d(x * m, y * m); }
    bool operator==(const Vector2d &r) const { return x == r.x && y == r.y; }
    bool operator!=(const Vector2d &r) const { return !(*this == r); }
    Vector2d &operator+=(const Vector2d &r) { x += r.x; y += r.y; return *this; }
    Vector2d &operator-=(const Vector2d &r) { x -= r.x; y -= r.y; return *this; }
    Vector2d &operator*=(float s) { x *= s; y *= s; return *this; }
    Vector2d &operator/=(float s) { const float m = 1.0f / s; x *= m; y *= m; return *this; }
    static Vector2d linearInterpolate(const Vector2d &a, const Vector2d &b, float t) { return Vector2d(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t); }
};

SWG_PORTABLE_LAYOUT(sizeof(Vector2d) == 8, "Vector2d is two floats");

#endif
