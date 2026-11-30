// Vector.cpp -- see Vector.h.
//
// Numerical fidelity: the client is x87 code.  Inside one C++ statement every temporary stays in an extended
// precision register (the process runs at 53 bit mantissa precision, which `double` reproduces bit for bit) and a
// value is rounded to float only where the compiler stored it to memory.  The functions below replay exactly those
// evaluation orders and store points, so they match the original bit for bit.
#include "Vector.h"
#include "X87Precision.h"
#include "Random.h"

#include <algorithm>

const Vector Vector::unitX(1.0f, 0.0f, 0.0f);
const Vector Vector::unitY(0.0f, 1.0f, 0.0f);
const Vector Vector::unitZ(0.0f, 0.0f, 1.0f);
const Vector Vector::negativeUnitX(-1.0f, 0.0f, 0.0f);
const Vector Vector::negativeUnitY(0.0f, -1.0f, 0.0f);
const Vector Vector::negativeUnitZ(0.0f, 0.0f, -1.0f);
const Vector Vector::zero(0.0f, 0.0f, 0.0f);
const Vector Vector::xyz111(1.0f, 1.0f, 1.0f);
const Vector Vector::maxXYZ(SharedMath::REAL_MAX, SharedMath::REAL_MAX, SharedMath::REAL_MAX);
const Vector Vector::negativeMaxXYZ(-SharedMath::REAL_MAX, -SharedMath::REAL_MAX, -SharedMath::REAL_MAX);
const float Vector::NORMALIZE_THRESHOLD = SharedMath::NORMALIZE_THRESHOLD;
const float Vector::NORMALIZED_EPSILON  = 1.0e-5f;

namespace
{
    // static init: (1 -/+ 2e) + e*e evaluated on the x87 stack.
    const float NORMALIZED_RANGE_SQUARED_MIN = static_cast<float>((1.0 - 2.0 * 1.0e-5f) + 1.0e-5f * 1.0e-5f);
    const float NORMALIZED_RANGE_SQUARED_MAX = static_cast<float>((1.0 + 2.0 * 1.0e-5f) + 1.0e-5f * 1.0e-5f);

    inline double d(float v) { return static_cast<double>(v); }
    inline double d(int v) { return static_cast<double>(v); }   // exact fild
    inline float f(double v) { return static_cast<float>(v); }
}

// The magnitude is sqrt((z*z + x*x) + y*y) in extended precision, the reciprocal 1.0/mag is NOT
// rounded to float, and each component becomes float(reciprocal * component).
bool Vector::normalize()
{
    // every x87 operation rounds to the control word precision (24 bits in the client) within the x87's exponent range (Rounder::full; the
    // squares of components beyond 1.8e19 -- the contacts of Contact3d at the time -REAL_MAX -- and their reciprocals leave the float range)
    const X87::Rounder r;
    const double mag = r.full(std::sqrt(r.full(r.full(r.full(d(z) * z) + r.full(d(x) * x)) + r.full(d(y) * y))));
    if (mag < d(SharedMath::NORMALIZE_THRESHOLD))      // fcom
        return false;
    const double inv = r.full(1.0 / mag);
    x = f(r.full(inv * x));
    y = f(r.full(inv * y));
    z = f(r.full(inv * z));
    return true;
}

namespace
{
    // |components| sorted ascending, combined as largest + (middle*0.34375 + smallest*0.25) in extended precision
    double approximateMag(const Vector &v)
    {
        const X87::Rounder r;                          // every x87 operation rounds to the control word precision (24 bits in the client)
        float minc = std::fabs(v.x), midc = std::fabs(v.y), maxc = std::fabs(v.z);
        if (midc < minc) std::swap(minc, midc);
        if (maxc < minc) std::swap(maxc, minc);
        if (maxc < midc) std::swap(maxc, midc);
        return r(d(maxc) + r(r(d(midc) * 0.34375f) + r(d(minc) * 0.25f)));
    }
}

float Vector::approximateMagnitude() const { return f(approximateMag(*this)); }

bool Vector::approximateNormalize()
{
    const X87::Rounder r;
    const double mag = approximateMag(*this);
    if (mag < d(SharedMath::NORMALIZE_THRESHOLD))
        return false;
    const double inv = r(1.0 / mag);
    x = f(r(inv * x));
    y = f(r(inv * y));
    z = f(r(inv * z));
    return true;
}

bool Vector::isNormalized() const
{
    const float m2 = magnitudeSquared();
    return m2 >= NORMALIZED_RANGE_SQUARED_MIN && m2 <= NORMALIZED_RANGE_SQUARED_MAX;
}

// dz = line1.z - line0.z is stored to a float, the rest stays extended; the parameter r is rounded to
// float before it scales the direction (and that float is what *t receives).
Vector Vector::findClosestPointOnLine(const Vector &line0, const Vector &line1, float *t) const
{
    const X87::Rounder q;                                                 // every x87 operation rounds to the precision control
    const float dz = f(q(d(line1.z) - line0.z));                          // stored as a float by the original
    const double dx = q(d(line1.x) - line0.x);
    const double dy = q(d(line1.y) - line0.y);
    const double px = q(d(x) - line0.x);
    const double py = q(d(y) - line0.y);
    const double pz = q(d(z) - line0.z);
    const double numerator = q(q(q(pz * dz) + q(py * dy)) + q(px * dx));
    const double denominator = q(q(q(d(dz) * dz) + q(dx * dx)) + q(dy * dy));
    const float r = f(q(numerator / denominator));
    *t = r;
    const float sx = f(q(dx * r));
    const float sy = f(q(dy * r));
    return Vector(f(q(d(sx) + line0.x)), f(q(d(sy) + line0.y)), f(q(q(d(dz) * r) + line0.z)));
}

Vector Vector::findClosestPointOnLine(const Vector &line0, const Vector &line1) const
{
    float t;
    return findClosestPointOnLine(line0, line1, &t);
}

// Here dy (not dz) is stored as a float and the clamped parameter stays in extended precision.
Vector Vector::findClosestPointOnLineSegment(const Vector &startPoint, const Vector &endPoint) const
{
    const X87::Rounder q;
    const double dx = q(d(endPoint.x) - startPoint.x);
    const float dy = f(q(d(endPoint.y) - startPoint.y));                  // stored as a float by the original
    const double dz = q(d(endPoint.z) - startPoint.z);
    const double denominator = q(q(q(dz * dz) + q(d(dy) * dy)) + q(dx * dx));
    if (denominator < d(SharedMath::NORMALIZE_THRESHOLD))
        return startPoint;
    const double px = q(d(x) - startPoint.x);
    const double py = q(d(y) - startPoint.y);
    const double pz = q(d(z) - startPoint.z);
    double r = q(q(q(q(pz * dz) + q(py * dy)) + q(px * dx)) / denominator);
    if (r < 0.0) r = 0.0;
    else if (r > 1.0) r = 1.0;                                            // a NaN passes through unchanged
    const float sx = f(q(dx * r));
    const float sy = f(q(d(dy) * r));
    return Vector(f(q(d(sx) + startPoint.x)), f(q(d(sy) + startPoint.y)), f(q(q(dz * r) + startPoint.z)));
}

// distance accumulated and square-rooted in extended precision (the caller rounds when it stores).
float Vector::distanceToLine(const Vector &line0, const Vector &line1) const
{
    const Vector p = findClosestPointOnLine(line0, line1);
    const X87::Rounder q;
    const double dx = q(d(x) - p.x), dy = q(d(y) - p.y), dz = q(d(z) - p.z);
    return f(q(std::sqrt(q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx)))));
}

float Vector::distanceToLineSegment(const Vector &line0, const Vector &line1) const
{
    const Vector p = findClosestPointOnLineSegment(line0, line1);
    const X87::Rounder q;
    const double dx = q(d(x) - p.x), dy = q(d(y) - p.y), dz = q(d(z) - p.z);
    return f(q(std::sqrt(q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx)))));
}

bool Vector::withinEpsilon(const Vector &rhs, float epsilon) const
{
    return std::fabs(x - rhs.x) < epsilon && std::fabs(y - rhs.y) < epsilon && std::fabs(z - rhs.z) < epsilon;
}

namespace
{
    // One "same side of the edge a->b" test: cross(b-a, p-a). cross(b-a, q-a) >= 0.
    // x87 evaluation order of the original: every difference and every cross component is stored to a float
    // (Vector ctor / cross take and return float memory) but the cross products themselves
    // (a*b - c*d) are formed in extended precision (= double at PC_53), and the dot product is
    // (z*z' + y*y') + x*x' accumulated in extended precision and compared with 0.0f straight from the stack
    // (fcomp; "C0 set" = below or unordered fails).  The earlier float-rounded Vector::cross/dot differed from
    // the original in about 1 of 36,000 random inputs.
    void crossStored(const X87::Rounder &q, const Vector &a, const Vector &b, float out[3])
    {
        out[0] = static_cast<float>(q(q(static_cast<double>(a.y) * b.z) - q(static_cast<double>(a.z) * b.y)));
        out[1] = static_cast<float>(q(q(static_cast<double>(a.z) * b.x) - q(static_cast<double>(a.x) * b.z)));
        out[2] = static_cast<float>(q(q(static_cast<double>(a.x) * b.y) - q(static_cast<double>(a.y) * b.x)));
    }

    bool sameSide(const Vector &p1, const Vector &p2, const Vector &a, const Vector &b)
    {
        const Vector ba(b - a);
        const Vector pa(p1 - a);
        const Vector qa(p2 - a);
        const X87::Rounder q;
        float c1[3], c2[3];
        crossStored(q, ba, pa, c1);
        crossStored(q, ba, qa, c2);
        const double dot = q(q(q(static_cast<double>(c2[2]) * c1[2]) + q(static_cast<double>(c2[1]) * c1[1])) + q(static_cast<double>(c2[0]) * c1[0]));
        return dot >= 0.0;
    }
}
// this = point, (v0,v1,v2) = triangle.  Binary order: edge(v1->v2) vs v0, edge(v2->v0) vs v1
// edge(v0->v1) vs v2.
bool Vector::inPolygon(const Vector &v0, const Vector &v1, const Vector &v2) const
{
    return sameSide(*this, v0, v1, v2) && sameSide(*this, v1, v2, v0) && sameSide(*this, v2, v0, v1);
}

// The original computes `size - 1` as unsigned and loops while 1 < i < size-1; one or two vertices
// give false, an empty vector (size-1 = 0xffffffff) would run off the array -- we return false (documented deviation).
bool Vector::inPolygon(const std::vector<Vector> &poly) const
{
    if (poly.size() < 3)
        return false;
    const size_t n = poly.size() - 1;
    for (size_t i = 1; i < n; ++i)
        if (inPolygon(poly[0], poly[i], poly[i + 1]))
            return true;
    return false;
}

// x87 math.  lz = cos(rand1 * PI / 2^31), t = rand2 * 2PI / 2^31, r = sqrt(1 - lz^2).
Vector Vector::randomUnit()
{
    const int n1 = Random::random();
    const X87::Rounder q;
    const float lz = f(std::cos(q(q.mul(d(n1), d(SharedMath::PI)) * d(SharedMath::ONE_OVER_RAND_MAX))));   // fcos is not rounded to the precision control
    const int n2 = Random::random();
    const double t = q(q.mul(d(n2), d(SharedMath::PI_TIMES_2)) * d(SharedMath::ONE_OVER_RAND_MAX));
    const double r = q(std::sqrt(q(1.0 - q(d(lz) * d(lz)))));
    Vector v;
    v.x = f(q(std::cos(t) * r));
    v.y = f(q(std::sin(t) * r));
    v.z = lz;
    return v;
}

// NOTE the original draws the three randoms in the order (y, x, z); each is an exact fild of the
// integer, scaled by (2*halfSide) * 2^-31 and offset by -halfSide.
Vector Vector::randomCube(float halfSideLength)
{
    const X87::Rounder q;
    const float lo = -halfSideLength;                                     // stored as a float
    const double range = q(d(halfSideLength) - lo);
    const int ny = Random::random();
    const int nx = Random::random();
    const int nz = Random::random();
    Vector v;
    v.y = f(q(q(q.mul(d(ny), range) * SharedMath::ONE_OVER_RAND_MAX) + lo));
    v.x = f(q(q(q.mul(d(nx), range) * SharedMath::ONE_OVER_RAND_MAX) + lo));
    v.z = f(q(q(q.mul(d(nz), range) * SharedMath::ONE_OVER_RAND_MAX) + lo));
    return v;
}

// picks the unit axis least aligned with `direction` and returns normalize(direction x axis).
Vector Vector::perpendicular(const Vector &dir)
{
    const float id = f(std::fabs((d(Vector::unitX.y) * dir.y + d(Vector::unitX.x) * dir.x) + d(Vector::unitX.z) * dir.z));
    const float jd = f(std::fabs((d(Vector::unitY.y) * dir.y + d(Vector::unitY.x) * dir.x) + d(Vector::unitY.z) * dir.z));
    const double kd = std::fabs((d(Vector::unitZ.y) * dir.y + d(Vector::unitZ.x) * dir.x) + d(Vector::unitZ.z) * dir.z);
    const Vector *axis;
    if (id <= jd && id <= kd)
        axis = &Vector::unitX;
    else if (jd <= id && jd <= kd)
        axis = &Vector::unitY;
    else
        axis = &Vector::unitZ;
    // dir x axis, every component stored to a float before the in-place normalize
    Vector result(f(d(axis->z) * dir.y - d(axis->y) * dir.z),
                  f(d(axis->x) * dir.z - d(axis->z) * dir.x),
                  f(d(axis->y) * dir.x - d(axis->x) * dir.y));
    result.normalize();
    return result;
}
