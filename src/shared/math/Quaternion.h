// Quaternion.h -- unit quaternion (w,x,y,z).
#ifndef SWG_SHARED_MATH_QUATERNION_H
#define SWG_SHARED_MATH_QUATERNION_H

#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Transform;

class Quaternion
{
public:
    static const Quaternion identity;

    float w, x, y, z;

    Quaternion() : w(1.0f), x(0.0f), y(0.0f), z(0.0f) {}
    explicit Quaternion(const Transform &transform);
    Quaternion(float angle, const Vector &axis);
    Quaternion(float nw, float nx, float ny, float nz) : w(nw), x(nx), y(ny), z(nz) {}
    ~Quaternion() {}

    bool operator==(const Quaternion &r) const { return w == r.w && x == r.x && y == r.y && z == r.z; }
    bool operator!=(const Quaternion &r) const { return !(*this == r); }

    Quaternion operator-() const;
    Quaternion &operator+=(const Quaternion &r);
    Quaternion &operator-=(const Quaternion &r);
    Quaternion &operator*=(const Quaternion &r);
    Quaternion operator+(const Quaternion &r) const;
    Quaternion operator-(const Quaternion &r) const;
    Quaternion operator*(const Quaternion &r) const;

    // also zeroes the translation
    void getTransform(Transform *transform) const;
    void getTransformPreserveTranslation(Transform *transform) const;
    float getMagnitudeSquared() const { return w * w + x * x + y * y + z * z; }
    void normalize();
    Quaternion getComplexConjugate() const { return Quaternion(w, -x, -y, -z); }
    float dot(const Quaternion &r) const { return w * r.w + x * r.x + y * r.y + z * r.z; }
    Quaternion slerp(const Quaternion &other, float fractionOfOther) const;
};

SWG_PORTABLE_LAYOUT(sizeof(Quaternion) == 16, "Quaternion w,x,y,z");

#endif
