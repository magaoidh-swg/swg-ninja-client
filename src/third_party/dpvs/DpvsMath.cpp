// dpvs.dll: the matrix and box helpers of the database part
// DpvsMath.cpp
//
#include "DpvsMath.h"
#include "DpvsLibrary.h"

#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    namespace
    {
        inline u32 bitsOf(float f)
        {
            u32 b;
            std::memcpy(&b, &f, 4);
            return b;
        }
        inline float floatOf(u32 b)
        {
            float f;
            std::memcpy(&f, &b, 4);
            return f;
        }
        inline float toFloat(double v) { return static_cast<float>(v); }
    }

    // the application's Matrix4x4 to the library's 3x4 (format 0: transposed)
    void fromApplicationMatrix(Matrix3x4 &out, const float in[16])
    {
        u32 *const o = reinterpret_cast<u32 *>(out.m);
        const u32 *const i = reinterpret_cast<const u32 *>(in);
        if (g_matrixFormat0)
        {
            o[0] = i[0];
            o[1] = i[4];
            o[2] = i[8];
            o[3] = i[12];
            o[4] = i[1];
            o[5] = i[5];
            o[6] = i[9];
            o[7] = i[13];
            o[8] = i[2];
            o[9] = i[6];
            o[10] = i[10];
            o[11] = i[14];
            return;
        }
        for (int k = 0; k < 12; ++k)
            o[k] = i[k];
    }

    // a box {min xyz, max xyz} with an empty extent (min == max, or unordered) gets its max one ulp larger
    void fixDegenerateBox(float box[6])
    {
        for (int axis = 0; axis < 3; ++axis)
        {
            const float a = box[axis];
            const float b = box[axis + 3];
            if (!(a < b) && !(a > b))       // equal or unordered
            {
                const u32 bits = bitsOf(b);
                box[axis + 3] = floatOf(bits - ((bits >> 30) & 2u) + 1u);
            }
        }
    }

    // the 3x4 of a box: half extents on the diagonal (at least 1e-7 of the largest, at least 1e-12), centre in the translation
    void boxToMatrix(Matrix3x4 &out, const float box[6])
    {
        const X87::Rounder q;
        const float cx = toFloat(q(q(static_cast<double>(box[3]) + box[0]) * 0.5));
        const float cy = toFloat(q(q(static_cast<double>(box[4]) + box[1]) * 0.5));
        const double cz = q(q(static_cast<double>(box[5]) + box[2]) * 0.5);
        float hx = toFloat(q(q(static_cast<double>(box[3]) - box[0]) * 0.5));
        float hy = toFloat(q(q(static_cast<double>(box[4]) - box[1]) * 0.5));
        double hz = q(q(static_cast<double>(box[5]) - box[2]) * 0.5);
        double largest = hx;
        if (!(hx > hy))
            largest = hy;
        if (!(largest > hz))
            largest = hz;
        const double e = q(largest * static_cast<double>(1e-07f));
        float epsilon = toFloat(e);
        if (!(e > static_cast<double>(1e-12f)))
            epsilon = floatOf(0x2b8cbcccu);
        if (!(hx > epsilon))
            hx = epsilon;
        if (!(hy > epsilon))
            hy = epsilon;
        if (!(hz > epsilon))
            hz = epsilon;
        out.m[0] = hx;
        out.m[1] = 0.0f;
        out.m[2] = 0.0f;
        out.m[3] = cx;
        out.m[4] = 0.0f;
        out.m[5] = hy;
        out.m[6] = 0.0f;
        out.m[7] = cy;
        out.m[8] = 0.0f;
        out.m[9] = 0.0f;
        out.m[10] = toFloat(hz);
        out.m[11] = toFloat(cz);
    }

    // the bounding sphere of a 3x4 box: the translation and the length of the three axis lengths
    void sphereOfBox(float out[4], const Matrix3x4 &b)
    {
        const X87::Rounder q;
        const float *const m = b.m;
        auto column = [&](int c) {
            const double m0 = m[c], m1 = m[c + 4], m2 = m[c + 8];
            return q.sqrt(q.e(q(q(q(m2 * m2) + q(m0 * m0)) + q(m1 * m1)))).v;
        };
        const double a = column(0);
        const double bb = column(1);
        const double c = column(2);
        out[0] = m[3];
        out[2] = m[11];
        out[1] = m[7];
        out[3] = toFloat(q.sqrt(q.e(q(q(q(c * c) + q(bb * bb)) + q(a * a)))).v);
    }

    // the largest distance from a point to a set of points (the running maximum of the squares is kept as a float)
    double maximumDistance(const float center[3], const float *points, i32 count)
    {
        const X87::Rounder q;
        double maximum = 0.0;
        const double cx = center[0], cy = center[1], cz = center[2];
        for (i32 i = 0; i < count; ++i)
        {
            const double dx = q(points[3 * i] - cx);
            const double dy = q(points[3 * i + 1] - cy);
            const double dz = q(points[3 * i + 2] - cz);
            const double d = q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx));
            if (d > maximum)                          // the maximum is kept when d is below, equal or unordered
                maximum = static_cast<double>(toFloat(d));
        }
        return q.sqrt(q.e(maximum)).v;
    }

    // the box of a set of points (two loops, selected by the CPU detection's CMOV flag; they differ for equal values of different sign and for NaNs)
    void boundsOfPoints(float minimum[3], float maximum[3], const float *points, u32 count)
    {
        if (cpuFlags() & 2)
        {
            if ((count & 0x3fffffffu) == 0)
                return;
            float lo[3] = {points[0], points[1], points[2]};
            float hi[3] = {points[0], points[1], points[2]};
            for (u32 i = 1; i < count; ++i)
                for (int a = 0; a < 3; ++a)
                {
                    const float v = points[3 * i + a];
                    if (v < lo[a] || v != v || lo[a] != lo[a])      // fucomi / fcmovb: below or unordered
                        lo[a] = v;
                    if (v > hi[a])                                   // fcmovnbe
                        hi[a] = v;
                }
            for (int a = 0; a < 3; ++a)
            {
                minimum[a] = lo[a];
                maximum[a] = hi[a];
            }
            return;
        }
        float lo[3] = {points[0], points[1], points[2]};
        float hi[3] = {points[0], points[1], points[2]};
        for (i32 i = 1; i < static_cast<i32>(count); ++i)
            for (int a = 0; a < 3; ++a)
            {
                const float v = points[3 * i + a];
                if (lo[a] >= v)                                     // kept when below or unordered
                    lo[a] = v;
                if (!(hi[a] > v))                                   // replaced when below, equal or unordered
                    hi[a] = v;
            }
        for (int a = 0; a < 3; ++a)
        {
            minimum[a] = lo[a];
            maximum[a] = hi[a];
        }
    }

    void boxOfPoints(float box[6], const float *points, i32 count)
    {
        float lo[3], hi[3];
        boundsOfPoints(lo, hi, points, static_cast<u32>(count));
        box[0] = lo[0];
        box[1] = lo[1];
        box[2] = lo[2];
        box[3] = hi[0];
        box[4] = hi[1];
        box[5] = hi[2];
    }

    // the box of the points and a sphere around them (centre of the box, the largest distance * 1.0000009537)
    void sphereAndBoxOfPoints(float sphere[4], float box[6], const float *points, i32 count)
    {
        const X87::Rounder q;
        boxOfPoints(box, points, count);
        float center[3];
        center[0] = toFloat(q(q(static_cast<double>(box[3]) + box[0]) * 0.5));
        const double cy = q(q(static_cast<double>(box[4]) + box[1]) * 0.5);
        center[1] = toFloat(cy);
        center[2] = toFloat(q(q(static_cast<double>(box[5]) + box[2]) * 0.5));
        sphere[0] = center[0];
        sphere[2] = center[2];
        sphere[1] = toFloat(cy);
        const double r = maximumDistance(center, points, count);
        sphere[3] = toFloat(q(r * static_cast<double>(floatOf(0x3f800008u))));
    }

    // Are the three axes of a 3x4 of (about) the same length? (|len0^2 - len1^2| and |len0^2 - len2^2| at most 0.001 * len0^2; unordered passes)
    bool isUniformScale(const Matrix3x4 &matrix)
    {
        const X87::Rounder q;
        const float *const m = matrix.m;
        auto lengthSquared = [&](int c) {
            const double m0 = m[c], m1 = m[c + 4], m2 = m[c + 8];
            return q(q(q(m0 * m0) + q(m1 * m1)) + q(m2 * m2));
        };
        const double l0 = lengthSquared(0);
        const float tolerance = toFloat(q(l0 * static_cast<double>(0.001f)));
        const double d1 = q(l0 - lengthSquared(1));
        if ((d1 < 0 ? -d1 : d1) > tolerance)
            return false;
        const double d2 = q(l0 - lengthSquared(2));
        return !((d2 < 0 ? -d2 : d2) > tolerance);
    }

    // the plane through three points (normalised; all zero when the normal's square length is below FLT_MIN or unordered)
    void planeOfTriangle(float out[4], const float a[3], const float b[3], const float c[3])
    {
        const X87::Rounder q;
        const double e1x = q(static_cast<double>(b[0]) - a[0]);
        const double e1y = q(static_cast<double>(b[1]) - a[1]);
        const double e1z = q(static_cast<double>(b[2]) - a[2]);
        const float e2x = toFloat(q(static_cast<double>(c[0]) - a[0]));
        const float e2y = toFloat(q(static_cast<double>(c[1]) - a[1]));
        const double e2z = q(static_cast<double>(c[2]) - a[2]);
        const float nx = toFloat(q(q(e2z * e1y) - q(e2y * e1z)));
        const float ny = toFloat(q(q(e2x * e1z) - q(e2z * e1x)));
        const double nz = q(q(e1x * e2y) - q(e2x * e1y));
        const double lengthSquared = q(q(q(nz * nz) + q(static_cast<double>(ny) * ny)) + q(static_cast<double>(nx) * nx));
        if (!(lengthSquared >= static_cast<double>(floatOf(0x00800000u))))
        {
            out[0] = out[1] = out[2] = out[3] = 0.0f;
            return;
        }
        const double inverse = q(1.0 / q.sqrt(q.e(lengthSquared)).v);
        const float px = toFloat(q(inverse * nx));
        const double py = q(inverse * ny);
        const float pz = toFloat(q(inverse * nz));
        const double s = q(q(py * a[1]) + q(static_cast<double>(px) * a[0]));
        const float d = toFloat(-q(s + q(static_cast<double>(pz) * a[2])));
        out[2] = pz;
        out[3] = d;
        out[0] = px;
        out[1] = toFloat(py);
    }

    // the inverse of a 3x4 (affine)
    void inverse3x4(Matrix3x4 &result, const Matrix3x4 &matrix)
    {
        const X87::Rounder q;
        const float *const m = matrix.m;
        float *const o = result.m;
        const double m4 = m[4], m5 = m[5], m6 = m[6], m10 = m[10], m9 = m[9], m8 = m[8];
        const double c0 = q(q(m10 * m5) - q(m9 * m6));
        const float c1 = toFloat(q(q(m8 * m6) - q(m10 * m4)));
        const float c2 = toFloat(q(q(m9 * m4) - q(m8 * m5)));
        const double determinant = q(q(q(static_cast<double>(m[2]) * c2) + q(static_cast<double>(m[1]) * c1)) + q(static_cast<double>(m[0]) * c0));
        const double inverse = q(1.0 / determinant);
        const float inverseF = toFloat(inverse);
        const double r0 = q(c0 * inverse);
        const float r4 = toFloat(q(static_cast<double>(inverseF) * c1));
        const float r8 = toFloat(q(static_cast<double>(inverseF) * c2));
        const float a0 = toFloat(q(static_cast<double>(inverseF) * m[0]));
        const float a1 = toFloat(q(static_cast<double>(inverseF) * m[1]));
        const float a2 = toFloat(q(static_cast<double>(inverseF) * m[2]));
        const double nm3 = -static_cast<double>(m[3]);
        const double m7 = m[7], m11 = m[11];
        const double r1 = q(q(static_cast<double>(a2) * m9) - q(static_cast<double>(a1) * m10));
        const float r2 = toFloat(q(q(static_cast<double>(a1) * m6) - q(static_cast<double>(a2) * m5)));
        o[0] = toFloat(r0);
        o[1] = toFloat(r1);
        o[2] = r2;
        o[3] = toFloat(q(q(q(nm3 * r0) - q(r1 * m7)) - q(static_cast<double>(r2) * m11)));
        o[4] = r4;
        const float r5 = toFloat(q(q(static_cast<double>(a0) * m10) - q(static_cast<double>(a2) * m8)));
        o[5] = r5;
        const double r6 = q(q(static_cast<double>(a2) * m4) - q(static_cast<double>(a0) * m6));
        o[6] = toFloat(r6);
        o[7] = toFloat(q(q(q(nm3 * r4) - q(static_cast<double>(r5) * m7)) - q(r6 * m11)));
        o[8] = r8;
        const float r9 = toFloat(q(q(static_cast<double>(a1) * m8) - q(static_cast<double>(a0) * m9)));
        o[9] = r9;
        const double r10 = q(q(static_cast<double>(a0) * m5) - q(static_cast<double>(a1) * m4));
        o[10] = toFloat(r10);
        o[11] = toFloat(q(q(q(nm3 * r8) - q(static_cast<double>(r9) * m7)) - q(r10 * m11)));
    }

    // the inverse of a general 4x4 (cofactors)
    void inverse4x4(Matrix4x4f &result, const Matrix4x4f &matrix)
    {
        const X87::Rounder q;
        const float *const f = matrix.m;
        float *const o = result.m;
        const double m0 = f[0], m1 = f[1], m2 = f[2], m3 = f[3], m4 = f[4], m5 = f[5], m6 = f[6], m7 = f[7];
        const double m8 = f[8], m9 = f[9], m10 = f[10], m11 = f[11], m12 = f[12], m13 = f[13], m14 = f[14], m15 = f[15];
        auto d2 = [&](double a, double b, double c, double d) { return q(q(a * b) - q(c * d)); };
        const double A = d2(m8, m13, m9, m12);
        const double B = d2(m8, m14, m10, m12);
        const double C = d2(m8, m15, m11, m12);
        const float D = toFloat(d2(m9, m14, m10, m13));
        const double E = d2(m9, m15, m11, m13);
        const double F = d2(m10, m15, m11, m14);
        const float c0 = toFloat(q(q(q(F * m5) - q(E * m6)) + q(static_cast<double>(D) * m7)));
        const float c1 = toFloat(-q(q(q(F * m4) - q(C * m6)) + q(B * m7)));
        const float c2 = toFloat(q(q(q(E * m4) - q(C * m5)) + q(A * m7)));
        const double c3 = -q(q(q(static_cast<double>(D) * m4) - q(B * m5)) + q(A * m6));
        const double determinant = q(q(q(q(c3 * m3) + q(static_cast<double>(c2) * m2)) + q(static_cast<double>(c1) * m1)) + q(static_cast<double>(c0) * m0));
        const double inverse = q(1.0 / determinant);
        const double iv = toFloat(inverse);
        o[0] = toFloat(q(inverse * c0));
        o[4] = toFloat(q(iv * c1));
        o[8] = toFloat(q(iv * c2));
        o[12] = toFloat(q(iv * toFloat(c3)));
        o[1] = toFloat(-q(q(q(q(F * m1) - q(E * m2)) + q(static_cast<double>(D) * m3)) * iv));
        o[5] = toFloat(q(q(q(q(F * m0) - q(C * m2)) + q(B * m3)) * iv));
        o[9] = toFloat(-q(q(q(q(E * m0) - q(C * m1)) + q(A * m3)) * iv));
        o[13] = toFloat(q(q(q(q(static_cast<double>(D) * m0) - q(B * m1)) + q(A * m2)) * iv));
        const float G = toFloat(d2(m4, m15, m7, m12));
        const float H = toFloat(d2(m4, m13, m5, m12));
        const double I = d2(m4, m14, m6, m12);
        const double J = d2(m5, m14, m6, m13);
        const double K = d2(m5, m15, m7, m13);
        const double L = d2(m6, m15, m7, m14);
        o[2] = toFloat(q(q(q(q(L * m1) - q(K * m2)) + q(J * m3)) * iv));
        o[6] = toFloat(-q(q(q(q(L * m0) - q(static_cast<double>(G) * m2)) + q(I * m3)) * iv));
        o[10] = toFloat(q(q(q(q(K * m0) - q(static_cast<double>(G) * m1)) + q(static_cast<double>(H) * m3)) * iv));
        o[14] = toFloat(-q(q(q(q(J * m0) - q(I * m1)) + q(static_cast<double>(H) * m2)) * iv));
        const double P = d2(m9, m4, m8, m5);
        const double Q = d2(m10, m4, m8, m6);
        const double R = d2(m11, m4, m8, m7);
        const float S = toFloat(d2(m10, m5, m9, m6));
        const double T = d2(m11, m5, m9, m7);
        const double U = d2(m11, m6, m10, m7);
        o[3] = toFloat(-q(q(q(q(U * m1) - q(T * m2)) + q(static_cast<double>(S) * m3)) * iv));
        o[7] = toFloat(q(q(q(q(U * m0) - q(R * m2)) + q(Q * m3)) * iv));
        o[11] = toFloat(-q(q(q(q(T * m0) - q(R * m1)) + q(P * m3)) * iv));
        o[15] = toFloat(q(q(q(q(static_cast<double>(S) * m0) - q(Q * m1)) + q(P * m2)) * iv));
    }

    // the inverse of a 4x4: the 3x4 inverse when the last row is (0 0 0 1) (+-0 allowed), else the general one
    void inverseOf4x4(Matrix4x4f &result, const Matrix4x4f &matrix)
    {
        const u32 *const bits = reinterpret_cast<const u32 *>(matrix.m);
        if ((bits[12] & 0x7fffffffu) == 0 && (bits[13] & 0x7fffffffu) == 0 && (bits[14] & 0x7fffffffu) == 0 && bits[15] == 0x3f800000u)
        {
            inverse3x4(*reinterpret_cast<Matrix3x4 *>(result.m), *reinterpret_cast<const Matrix3x4 *>(matrix.m));
            result.m[12] = 0.0f;
            result.m[13] = 0.0f;
            result.m[14] = 0.0f;
            result.m[15] = 1.0f;
            return;
        }
        inverse4x4(result, matrix);
    }

    // Used for 12 and for 16 floats: magnitudes below 0x26901d7e (about 1e-15) become +0.
    void flushTiny(float *values, int count)
    {
        u32 *const bits = reinterpret_cast<u32 *>(values);
        for (int i = 0; i < count; ++i)
            if ((bits[i] & 0x7fffffffu) < 0x26901d7eu)
                bits[i] = 0;
    }
}
