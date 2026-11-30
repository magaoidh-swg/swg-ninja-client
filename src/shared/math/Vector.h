// Vector.h -- 3-component float vector.
#ifndef SWG_SHARED_MATH_VECTOR_H
#define SWG_SHARED_MATH_VECTOR_H

#include "MathCommon.h"
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Vector
{
public:
    static const Vector unitX, unitY, unitZ;
    static const Vector negativeUnitX, negativeUnitY, negativeUnitZ;
    static const Vector zero, xyz111, maxXYZ, negativeMaxXYZ;
    static const float  NORMALIZE_THRESHOLD;   // 1e-5
    static const float  NORMALIZED_EPSILON;    // 1e-5

    float x, y, z;

    constexpr Vector() : x(0), y(0), z(0) {}
    constexpr Vector(float nx, float ny, float nz) : x(nx), y(ny), z(nz) {}

    void set(float nx, float ny, float nz) { x = nx; y = ny; z = nz; }
    void makeZero() { x = y = z = 0.0f; }

    bool normalize();
    bool approximateNormalize();
    bool isNormalized() const;   // inline in the original

    Vector findClosestPointOnLine(const Vector &line0, const Vector &line1) const;
    Vector findClosestPointOnLine(const Vector &line0, const Vector &line1, float *t) const;
    Vector findClosestPointOnLineSegment(const Vector &startPoint, const Vector &endPoint) const;
    float  distanceToLine(const Vector &line0, const Vector &line1) const;
    float  distanceToLineSegment(const Vector &line0, const Vector &line1) const;

    float dot(const Vector &v) const { return x * v.x + y * v.y + z * v.z; }
    Vector cross(const Vector &r) const { return Vector(y * r.z - z * r.y, z * r.x - x * r.z, x * r.y - y * r.x); }
    float magnitudeSquared() const { return x * x + y * y + z * z; }
    float magnitude() const { return std::sqrt(magnitudeSquared()); }
    float approximateMagnitude() const;
    float magnitudeBetweenSquared(const Vector &v) const { return SharedMath::sqr(x - v.x) + SharedMath::sqr(y - v.y) + SharedMath::sqr(z - v.z); }
    float magnitudeBetween(const Vector &v) const { return std::sqrt(magnitudeBetweenSquared(v)); }
    float magnitudeXZBetweenSquared(const Vector &v) const { return SharedMath::sqr(x - v.x) + SharedMath::sqr(z - v.z); }
    float magnitudeXZBetween(const Vector &v) const { return std::sqrt(magnitudeXZBetweenSquared(v)); }
    float magnitudeXYBetweenSquared(const Vector &v) const { return SharedMath::sqr(x - v.x) + SharedMath::sqr(y - v.y); }
    float magnitudeXYBetween(const Vector &v) const { return std::sqrt(magnitudeXYBetweenSquared(v)); }
    float magnitudeYZBetweenSquared(const Vector &v) const { return SharedMath::sqr(y - v.y) + SharedMath::sqr(z - v.z); }
    float magnitudeYZBetween(const Vector &v) const { return std::sqrt(magnitudeYZBetweenSquared(v)); }
    float theta() const { return std::atan2(x, z); }
    float phi() const { return std::atan2(-y, std::sqrt(x * x + z * z)); }

    Vector operator-() const { return Vector(-x, -y, -z); }
    Vector &operator-=(const Vector &r) { x -= r.x; y -= r.y; z -= r.z; return *this; }
    Vector &operator+=(const Vector &r) { x += r.x; y += r.y; z += r.z; return *this; }
    Vector &operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    Vector &operator/=(float s) { const float m = 1.0f / s; x *= m; y *= m; z *= m; return *this; }
    Vector operator+(const Vector &r) const { return Vector(x + r.x, y + r.y, z + r.z); }
    Vector operator-(const Vector &r) const { return Vector(x - r.x, y - r.y, z - r.z); }
    Vector operator*(float s) const { return Vector(x * s, y * s, z * s); }
    Vector operator/(float s) const { const float m = 1.0f / s; return Vector(x * m, y * m, z * m); }
    friend Vector operator*(float s, const Vector &v) { return Vector(v.x * s, v.y * s, v.z * s); }
    bool operator==(const Vector &r) const { return x == r.x && y == r.y && z == r.z; }
    bool operator!=(const Vector &r) const { return !(*this == r); }

    Vector reflectOutgoing(const Vector &incident) const { return (*this) * (2.0f * dot(incident)) - incident; }
    Vector reflectIncoming(const Vector &incident) const { return reflectOutgoing(-incident); }

    bool withinEpsilon(const Vector &rhs, float epsilon) const;
    bool inPolygon(const Vector &v0, const Vector &v1, const Vector &v2) const;
    bool inPolygon(const std::vector<Vector> &convexPolygonVertices) const;

    static Vector midpoint(const Vector &a, const Vector &b) { return Vector((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f); }
    static Vector linearInterpolate(const Vector &a, const Vector &b, float t) { return Vector(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t); }
    // use the global Random generator
    static Vector randomUnit();
    static Vector randomCube(float halfSideLength = 1.0f);
    static Vector perpendicular(const Vector &direction);
};

SWG_PORTABLE_LAYOUT(sizeof(Vector) == 12, "Vector layout (x@0,y@4,z@8) recovered");

#endif
