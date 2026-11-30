// dpvs.dll: the box and matrix helpers of the visibility query (the refined tests of an object)
// DpvsGeometry.cpp
//
#include "DpvsMath.h"
#include "DpvsVisibility.h"

#include "../../shared/foundation/X87Instructions.h"
#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    namespace
    {
        using X87::Ext;

        // the running minimum / maximum (ties and unordered values keep the side the machine code keeps)
        struct Extent
        {
            float minimum;
            float maximum;
            Extent(float a, float b) : minimum(belowOrUnordered(a, b) ? a : b), maximum(belowEqualOrUnordered(a, b) ? b : a) {}
            void add(float c)
            {
                if (!belowOrUnordered(minimum, c))
                    minimum = c;
                if (belowEqualOrUnordered(maximum, c))
                    maximum = c;
            }
        };
    }

    // the corners of a box (a 3x4: the half-extent axes in its columns, the centre in its translation) moved by `matrix`.  Corner k is the centre
    // minus the three axes plus twice axis 0 (bit 0 of k), axis 1 (bit 1) and axis 2 (bit 2): out[3k .. 3k + 2].
    void boxCorners(float out[24], const Matrix3x4 &box, const Matrix3x4 &matrix)
    {
        const X87::Rounder r;
        const float *const B = box.m;
        const float *const M = matrix.m;
        // the axes in the cell: S (x components) and U / T partly kept on the x87 stack, partly stored as floats
        const Ext S0 = (r.e(B[4]) * M[1] + r.e(B[0]) * M[0]) + r.e(M[2]) * B[8];
        const float S1 = ((r.e(B[9]) * M[2] + r.e(B[1]) * M[0]) + r.e(B[5]) * M[1]).toFloat();
        const Ext S2 = (r.e(B[6]) * M[1] + r.e(B[10]) * M[2]) + r.e(M[0]) * B[2];
        const float T0 = ((r.e(M[6]) * B[8] + r.e(B[4]) * M[5]) + r.e(M[4]) * B[0]).toFloat();
        const float T1 = ((r.e(B[9]) * M[6] + r.e(B[5]) * M[5]) + r.e(B[1]) * M[4]).toFloat();
        const float T2 = ((r.e(M[4]) * B[2] + r.e(B[10]) * M[6]) + r.e(B[6]) * M[5]).toFloat();
        const float U0 = ((r.e(M[10]) * B[8] + r.e(B[4]) * M[9]) + r.e(M[8]) * B[0]).toFloat();
        const float U1 = ((r.e(B[9]) * M[10] + r.e(M[9]) * B[5]) + r.e(M[8]) * B[1]).toFloat();
        const float U2 = ((r.e(M[8]) * B[2] + r.e(B[10]) * M[10]) + r.e(B[6]) * M[9]).toFloat();
        const float d0x = (S0 + S0).toFloat();
        const float d0y = (r.e(T0) + T0).toFloat();
        const float d0z = (r.e(U0) + U0).toFloat();
        const float d2x = (S2 + S2).toFloat();
        const float d2y = (r.e(T2) + T2).toFloat();
        const float d2z = (r.e(U2) + U2).toFloat();
        // corner 0: the moved centre minus the three axes
        const Ext tx = ((r.e(B[7]) * M[1] + r.e(B[11]) * M[2]) + r.e(M[0]) * B[3]) + M[3];
        const Ext x0 = tx - ((S2 + S1) + S0);
        const Ext ty = ((r.e(M[4]) * B[3] + r.e(B[11]) * M[6]) + r.e(B[7]) * M[5]) + M[7];
        const float y0 = (ty - ((r.e(T2) + T1) + T0)).toFloat();
        const Ext tz = ((r.e(M[8]) * B[3] + r.e(B[11]) * M[10]) + r.e(B[7]) * M[9]) + M[11];
        const float z0 = (tz - ((r.e(U2) + U1) + U0)).toFloat();
        out[1] = y0;
        out[2] = z0;
        out[0] = x0.toFloat();
        out[12] = (x0 + d2x).toFloat();
        out[13] = (r.e(y0) + d2y).toFloat();
        out[14] = (r.e(z0) + d2z).toFloat();
        // corner 1 (+ 2 axis 0) and 5 (+ 2 axis 2)
        const Ext x1 = x0 + d0x;
        const Ext y1 = r.e(y0) + d0y;               // also stored as a float: corner 5 adds to the stored float
        const float y1f = y1.toFloat();
        const float z1 = (r.e(z0) + d0z).toFloat();
        out[3] = x1.toFloat();
        out[5] = z1;
        out[4] = y1f;
        out[15] = (x1 + d2x).toFloat();
        out[16] = (r.e(y1f) + d2y).toFloat();
        out[17] = (r.e(z1) + d2z).toFloat();
        // corner 2 (+ 2 axis 1) and 6
        const Ext x2 = x0 + (r.e(S1) + S1);
        const float y2 = ((r.e(T1) + T1) + y0).toFloat();
        const float z2 = ((r.e(U1) + U1) + z0).toFloat();
        out[7] = y2;
        out[8] = z2;
        out[6] = x2.toFloat();
        out[18] = (x2 + d2x).toFloat();
        out[19] = (r.e(y2) + d2y).toFloat();
        out[20] = (r.e(z2) + d2z).toFloat();
        // corner 3 (+ 2 axis 0 + 2 axis 1) and 7
        const Ext x3 = x2 + d0x;
        const float y3 = (r.e(y2) + d0y).toFloat();  // stored as a float
        const float z3 = (r.e(z2) + d0z).toFloat();
        out[11] = z3;
        out[9] = x3.toFloat();
        out[10] = y3;
        out[21] = (x3 + d2x).toFloat();
        out[22] = (r.e(y3) + d2y).toFloat();
        out[23] = (r.e(z3) + d2z).toFloat();
    }

    // the bounds of the axis-aligned box [lo, hi] moved by `matrix` (each output axis: the eight corners' coordinates, minimum and maximum)
    void transformedBoxBounds(float outMinimum[3], float outMaximum[3], const float lo[3], const float hi[3], const Matrix3x4 &matrix)
    {
        const X87::Rounder r;
        const float *const m = matrix.m;
        const float dx = (r.e(hi[0]) - lo[0]).toFloat();   // stored as a float
        const float dy = (r.e(hi[1]) - lo[1]).toFloat();   // stored as a float
        const Ext dz = r.e(hi[2]) - lo[2];                 // stays on the x87 stack for the three rows
        {
            // row 0: the z step stored as a float
            const Ext ex = r.e(dx) * m[0];
            const float ez = (dz * m[2]).toFloat();
            const Ext base = ((r.e(lo[1]) * m[1] + r.e(lo[0]) * m[0]) + r.e(lo[2]) * m[2]) + m[3];
            const float c0 = base.toFloat();
            const float c1 = (base + ex).toFloat();
            const Ext c2r = r.e(dy) * m[1] + c0;
            const float c2 = c2r.toFloat();
            const float c3 = (c2r + ex).toFloat();
            Extent e(c0, c1);
            e.add(c2);
            e.add(c3);
            e.add((r.e(c0) + ez).toFloat());
            e.add((r.e(c1) + ez).toFloat());
            e.add((r.e(c2) + ez).toFloat());
            e.add((r.e(c3) + ez).toFloat());
            outMinimum[0] = e.minimum;
            outMaximum[0] = e.maximum;
        }
        // rows 1 and 2: the z step kept in a register
        const auto row = [&](int k, const Ext &base) {
            const Ext ez = dz * m[4 * k + 2];
            const Ext ex = r.e(dx) * m[4 * k];
            const float c0 = base.toFloat();
            const float c1 = (base + ex).toFloat();
            const Ext c2r = r.e(dy) * m[4 * k + 1] + c0;
            const float c2 = c2r.toFloat();
            const float c3 = (c2r + ex).toFloat();
            const float c4 = (r.e(c0) + ez).toFloat();
            const float c5 = (r.e(c1) + ez).toFloat();
            const float c6 = (r.e(c2) + ez).toFloat();
            const float c7 = (r.e(c3) + ez).toFloat();
            Extent e(c0, c1);
            e.add(c2);
            e.add(c3);
            e.add(c4);
            e.add(c5);
            e.add(c6);
            e.add(c7);
            outMinimum[k] = e.minimum;
            outMaximum[k] = e.maximum;
        };
        row(1, ((r.e(lo[0]) * m[4] + r.e(lo[1]) * m[5]) + r.e(lo[2]) * m[6]) + m[7]);
        row(2, ((r.e(lo[1]) * m[9] + r.e(m[8]) * lo[0]) + r.e(lo[2]) * m[10]) + m[11]);
    }

    // out = b * a as a 4x4 (the last row 0 0 0 1): out[4i + j] = (b[4i + 2] a[8 + j] + b[4i + 1] a[4 + j]) + b[4i] a[j] (b[4i + 3] for j = 3)
    void multiply4x4(Matrix4x4f &out, const Matrix3x4 &a, const Matrix3x4 &b)
    {
        const X87::Rounder r;
        const float *const A = a.m;
        const float *const B = b.m;
        float *const o = out.m;
        o[12] = 0.0f;
        o[13] = 0.0f;
        o[14] = 0.0f;
        o[15] = 1.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float *const row = B + 4 * i;
            for (int j = 0; j < 4; ++j)
            {
                const Ext sum = (r.e(row[2]) * A[8 + j] + r.e(row[1]) * A[4 + j]) + r.e(row[0]) * A[j];
                o[4 * i + j] = (j == 3 ? sum + row[3] : sum).toFloat();
            }
        }
    }

    // the box of `count` points (count > 0) moved by `matrix`: the 3x3 part first (each coordinate stored as a float), the minimum and maximum
    // (the maximum z kept in a register), the translation added at the end
    void boundsOfTransformedPoints(float outMinimum[3], float outMaximum[3], const float *points, const Matrix3x4 &matrix, i32 count)
    {
        if (count <= 0)
            return;
        const X87::Rounder r;
        const float *const m = matrix.m;
        float minimum[3] = {asFloat(kFloatMaxBits), asFloat(kFloatMaxBits), asFloat(kFloatMaxBits)};
        float maximum[2] = {asFloat(kFloatLowestBits), asFloat(kFloatLowestBits)};
        float maximumZ = asFloat(kFloatLowestBits);
        for (i32 k = 0; k < count; ++k, points += 3)
        {
            const double x = points[0], y = points[1], z = points[2];
            const float tx = ((r.e(z) * m[2] + r.e(y) * m[1]) + r.e(x) * m[0]).toFloat();
            const float ty = ((r.e(z) * m[6] + r.e(y) * m[5]) + r.e(x) * m[4]).toFloat();
            const float tz = ((r.e(z) * m[10] + r.e(y) * m[9]) + r.e(x) * m[8]).toFloat();
            if (!belowOrUnordered(minimum[0], tx))
                minimum[0] = tx;
            if (belowEqualOrUnordered(maximum[0], tx))
                maximum[0] = tx;
            if (!belowOrUnordered(minimum[1], ty))
                minimum[1] = ty;
            if (belowEqualOrUnordered(maximum[1], ty))
                maximum[1] = ty;
            if (!belowOrUnordered(minimum[2], tz))
                minimum[2] = tz;
            if (belowEqualOrUnordered(maximumZ, tz))
                maximumZ = tz;
        }
        outMinimum[0] = (r.e(minimum[0]) + m[3]).toFloat();
        outMaximum[0] = (r.e(maximum[0]) + m[3]).toFloat();
        outMinimum[1] = (r.e(minimum[1]) + m[7]).toFloat();
        outMaximum[1] = (r.e(maximum[1]) + m[7]).toFloat();
        outMinimum[2] = (r.e(minimum[2]) + m[11]).toFloat();
        outMaximum[2] = (r.e(maximumZ) + m[11]).toFloat();
    }

    // the box {min xyz, max xyz} of `count` points (count > 0: its caller checks) moved by `matrix`
    void boxOfTransformedPoints(float box[6], const float *points, const Matrix3x4 &matrix, i32 count)
    {
        float lo[3], hi[3];
        boundsOfTransformedPoints(lo, hi, points, matrix, count);
        box[0] = lo[0];
        box[1] = lo[1];
        box[2] = lo[2];
        box[3] = hi[0];
        box[4] = hi[1];
        box[5] = hi[2];
    }

    // false when the model box (moved by `matrix`) lies behind (distance <= 0, or unordered) one of the planes of `mask`, all eight corners
    bool boxInFrontOfPlanes(const Matrix3x4 &box, const Matrix3x4 &matrix, const float (*planes)[4], u32 mask)
    {
        if (mask == 0)
            return true;
        float corners[24];
        boxCorners(corners, box, matrix);
        const X87::Rounder r;
        for (; mask != 0; mask >>= 1, ++planes)
        {
            if ((mask & 1) == 0)
                continue;
            const float *const p = *planes;
            bool front = false;
            for (int k = 0; k < 8 && !front; ++k)
            {
                const float *const c = corners + 3 * k;
                const Ext d = ((r.e(p[2]) * c[2] + r.e(p[1]) * c[1]) + r.e(p[0]) * c[0]) + p[3];
                front = !belowEqualOrUnordered(d.v, 0.0);
            }
            if (!front)
                return false;
        }
        return true;
    }

    // does a model box moved by an object's matrix touch an axis-aligned box?  The box in the model box's unit frame must reach [-1, 1] on every
    // axis (its inverse), and the box of the model box's moved corners must overlap the box.
    bool modelBoxTouchesBox(const Matrix3x4 &modelBox, const Matrix3x4 &objectToCell, const float box[6])
    {
        Matrix3x4 m;
        multiply3x4(m, modelBox, objectToCell);
        inverse3x4(m, m);                                   // in place, as the original (it reads every element before it writes one)
        float lo[3], hi[3];
        transformedBoxBounds(lo, hi, box, box + 3, m);
        for (int k = 0; k < 3; ++k)
            if (belowEqualOrUnordered(hi[k], -1.0))
                return false;
        for (int k = 0; k < 3; ++k)
            if (!belowOrUnordered(lo[k], 1.0))
                return false;
        float corners[24];
        boxCorners(corners, modelBox, objectToCell);
        float minimum[3], maximum[3];
        boundsOfPoints(minimum, maximum, corners, 8);
        for (int k = 0; k < 3; ++k)
            if (belowEqualOrUnordered(maximum[k], box[k]))
                return false;
        for (int k = 0; k < 3; ++k)
            if (!belowOrUnordered(minimum[k], box[3 + k]))
                return false;
        return true;
    }

    // the oriented box of points (MeshModel slot 8): a search over rotations -- an axis by two angles a, b and an angle c about it, each in
    // [0, pi/2) on a grid of 4 steps, then 9 times narrowed around the best (start best - 0.7792 step, end best + 0.7456 step, step * 0.5123) -- for the
    // smallest surface of the box of the rotated points (a rotation is given up as soon as its partial box is already larger); the six extreme points of
    // each rotation are moved to the front of the work copy so that the next rotations meet a large box early.  The result: the box of the best rotation
    // (its half extents at least 1e-5 of the largest, at least 1e-20) as a 3x4 (the axes scaled by the half extents, the centre in the translation).
    // The sines and cosines are the x87 instructions (X87::Instr); a sine kept on the x87 stack enters the next products as the 53-bit double the routine
    // returns, not with its 64 bits (risks).
    void fitBox(Matrix3x4 &out, const float *points, i32 count)
    {
        const X87::Rounder r;
        const float halfPi = asFloat(kFloatHalfPiBits);                // pi * 0.5 (a static set on the first call)
        float *const work = static_cast<float *>(g_temporary.push(count * 12));
        for (i32 k = 0; k < count; ++k)
        {
            work[3 * k] = points[3 * k];
            work[3 * k + 1] = points[3 * k + 1];
            work[3 * k + 2] = points[3 * k + 2];
        }
        float best = asFloat(kFloatMaxBits);                           // the smallest surface
        float limit[3] = {halfPi, halfPi, halfPi};
        const float step0 = (r.e(halfPi) * 0.25).toFloat();
        float step[3] = {step0, step0, step0};
        float bestAngle[3] = {0.0f, 0.0f, 0.0f};
        float R[12] = {1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0};   // the rotation being tried
        float B[12] = {1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0};   // the best one
        float startB = 0.0f, startC = 0.0f;
        i32 extreme[6] = {0, 0, 0, 0, 0, 0};                           // the points of the minimum / maximum x, y, z of the last rotation
        Ext startA = r.e(0.0);
        for (i32 round = 10; round != 0; --round)
        {
            Ext aRegister = startA;                                    // the loop compares the x87 value; the angle is the stored float
            float a = aRegister.toFloat();
            while (belowOrUnordered(aRegister.v, limit[0]))
            {
                const float ca = X87::Instr::fcosToFloat(a);
                const float sa = X87::Instr::fsinToFloat(a);
                Ext b = r.e(startB);
                if (belowOrUnordered(startB, limit[1]))
                {
                    do
                    {
                        const Ext sb = r.e(X87::Instr::fsin(b.v));
                        const float k1 = (sb * ca).toFloat();
                        const float k2 = (sb * sa).toFloat();
                        const float k3 = X87::Instr::fcosToFloat(b.v);
                        Ext c = r.e(startC);
                        if (belowOrUnordered(startC, limit[2]))
                        {
                            const float kk1 = (r.e(k1) * k1).toFloat();
                            const float om1 = (r.e(1.0) - kk1).toFloat();
                            const float kk2 = (r.e(k2) * k2).toFloat();
                            const float om2 = (r.e(1.0) - kk2).toFloat();
                            const float kk3 = (r.e(k3) * k3).toFloat();
                            const float om3 = (r.e(1.0) - kk3).toFloat();
                            do
                            {
                                // the rotation by c about (k1, k2, k3)
                                const Ext cc = r.e(X87::Instr::fcos(c.v));
                                float minimum[3] = {asFloat(kFloatMaxBits), asFloat(kFloatMaxBits), asFloat(kFloatMaxBits)};
                                float maximum[2] = {asFloat(kFloatLowestBits), asFloat(kFloatLowestBits)};
                                const Ext sc = r.e(X87::Instr::fsin(c.v));
                                R[0] = (r.e(om1) * cc + kk1).toFloat();
                                const Ext t = r.e(1.0) - cc;
                                const float q12 = ((r.e(k2) * t) * k1).toFloat();
                                const Ext s3 = r.e(k3) * sc;
                                const float s3f = s3.toFloat();
                                R[1] = (s3 + q12).toFloat();
                                const Ext tk3 = t * k3;
                                const float q13 = (tk3 * k1).toFloat();
                                const float s2 = (r.e(k2) * sc).toFloat();
                                R[2] = (r.e(q13) - s2).toFloat();
                                R[4] = (r.e(q12) - s3f).toFloat();
                                R[5] = (r.e(om2) * cc + kk2).toFloat();
                                const float q23 = (r.e(k2) * tk3).toFloat();
                                const Ext s1 = sc * k1;
                                R[6] = (s1 + q23).toFloat();
                                R[8] = (r.e(s2) + q13).toFloat();
                                R[9] = (r.e(q23) - s1).toFloat();
                                R[10] = (r.e(om3) * cc + kk3).toFloat();
                                Ext maximumZ = r.e(static_cast<double>(asFloat(kFloatLowestBits)));
                                for (i32 i = 0; i < count; ++i)
                                {
                                    const float *const p = work + 3 * i;
                                    bool changed = false;
                                    const Ext x = (r.e(R[1]) * p[1] + r.e(R[0]) * p[0]) + r.e(R[2]) * p[2];
                                    const float y = ((r.e(R[5]) * p[1] + r.e(R[6]) * p[2]) + r.e(R[4]) * p[0]).toFloat();
                                    const float z = ((r.e(R[9]) * p[1] + r.e(R[10]) * p[2]) + r.e(R[8]) * p[0]).toFloat();
                                    if (belowOrUnordered(x.v, minimum[0]))
                                    {
                                        minimum[0] = x.toFloat();
                                        changed = true;
                                        extreme[0] = i;
                                    }
                                    if (!belowEqualOrUnordered(x.v, maximum[0]))
                                    {
                                        maximum[0] = x.toFloat();
                                        changed = true;
                                        extreme[1] = i;
                                    }
                                    if (belowOrUnordered(y, minimum[1]))
                                    {
                                        minimum[1] = y;
                                        changed = true;
                                        extreme[2] = i;
                                    }
                                    if (!belowEqualOrUnordered(y, maximum[1]))
                                    {
                                        maximum[1] = y;
                                        changed = true;
                                        extreme[3] = i;
                                    }
                                    if (belowOrUnordered(z, minimum[2]))
                                    {
                                        minimum[2] = z;
                                        changed = true;
                                        extreme[4] = i;
                                    }
                                    if (!belowEqualOrUnordered(z, maximumZ.v))
                                    {
                                        extreme[5] = i;
                                        maximumZ = r.e(z);
                                        changed = true;
                                    }
                                    if (!changed)
                                        continue;
                                    // the surface of the box so far: already not smaller than the best, the rotation is given up
                                    const Ext dx = r.e(maximum[0]) - minimum[0];
                                    const Ext dy = r.e(maximum[1]) - minimum[1];
                                    const Ext dz = maximumZ - minimum[2];
                                    const Ext half = (dy + dx) * dz + dy * dx;
                                    if (!belowOrUnordered((half + half).v, best))
                                        break;
                                }
                                if (count >= 6)
                                    for (int k = 0; k < 6; ++k)
                                    {
                                        float t3[3];
                                        std::memcpy(t3, work + 3 * k, 12);
                                        std::memcpy(work + 3 * k, work + 3 * extreme[k], 12);
                                        std::memcpy(work + 3 * extreme[k], t3, 12);
                                    }
                                const float ex = (r.e(maximum[0]) - minimum[0]).toFloat();
                                const float ey = (r.e(maximum[1]) - minimum[1]).toFloat();
                                const Ext half = (maximumZ - minimum[2]) * (r.e(ey) + ex) + r.e(ey) * ex;
                                const Ext surface = half + half;
                                if (belowOrUnordered(surface.v, best))
                                {
                                    bestAngle[1] = b.toFloat();
                                    bestAngle[2] = c.toFloat();
                                    std::memcpy(B, R, sizeof(B));
                                    best = surface.toFloat();
                                    bestAngle[0] = a;
                                }
                                c = c + step[2];
                            } while (belowOrUnordered(c.v, limit[2]));
                        }
                        b = b + step[1];
                    } while (belowOrUnordered(b.v, limit[1]));
                }
                aRegister = r.e(step[0]) + a;
                a = aRegister.toFloat();
            }
            // the grid narrowed around the best rotation
            const Ext narrowA = r.e(step[0]) * static_cast<double>(asFloat(0x3f477bc0u));
            const float narrowB = (r.e(step[1]) * static_cast<double>(asFloat(0x3f477bc0u))).toFloat();
            const float narrowC = (r.e(step[2]) * static_cast<double>(asFloat(0x3f477bc0u))).toFloat();
            startA = r.e(bestAngle[0]) - narrowA;
            startB = (r.e(bestAngle[1]) - narrowB).toFloat();
            startC = (r.e(bestAngle[2]) - narrowC).toFloat();
            const Ext wideA = r.e(step[0]) * static_cast<double>(asFloat(0x3f3ee254u));
            const float wideB = (r.e(step[1]) * static_cast<double>(asFloat(0x3f3ee254u))).toFloat();
            const float wideC = (r.e(step[2]) * static_cast<double>(asFloat(0x3f3ee254u))).toFloat();
            const Ext endA = wideA + bestAngle[0];
            limit[1] = (r.e(wideB) + bestAngle[1]).toFloat();
            limit[2] = (r.e(wideC) + bestAngle[2]).toFloat();
            limit[0] = endA.toFloat();
            for (float &s : step)
                s = (r.e(s) * static_cast<double>(asFloat(0x3f0328b4u))).toFloat();
        }
        // the box of the points (the caller's, not the work copy) in the best rotation
        const float B02 = B[2], B12 = B[6];                            // kept on the x87 stack
        float minX = asFloat(kFloatMaxBits), minY = asFloat(kFloatMaxBits), minZ = asFloat(kFloatMaxBits);
        float maxX = asFloat(kFloatLowestBits), maxY = asFloat(kFloatLowestBits);
        float maxZ = asFloat(kFloatLowestBits);
        for (i32 i = 0; i < count; ++i)
        {
            const float *const p = points + 3 * i;
            const Ext x = (r.e(B[1]) * p[1] + r.e(B02) * p[2]) + r.e(B[0]) * p[0];
            const float y = ((r.e(B[4]) * p[0] + r.e(B12) * p[2]) + r.e(B[5]) * p[1]).toFloat();
            const float z = ((r.e(B[10]) * p[2] + r.e(B[8]) * p[0]) + r.e(B[9]) * p[1]).toFloat();
            if (!belowOrUnordered(minX, x.v))
                minX = x.toFloat();
            if (belowEqualOrUnordered(maxX, x.v))
                maxX = x.toFloat();
            if (!belowOrUnordered(minY, y))
                minY = y;
            if (belowEqualOrUnordered(maxY, y))
                maxY = y;
            if (!belowOrUnordered(minZ, z))
                minZ = z;
            if (belowEqualOrUnordered(maxZ, z))
                maxZ = z;
        }
        const Ext sumX = r.e(maxX) + minX;
        const float sumY = (r.e(maxY) + minY).toFloat();
        const float sumZ = (r.e(maxZ) + minZ).toFloat();
        const float cx = (sumX * 0.5).toFloat();
        const float cy = (r.e(sumY) * 0.5).toFloat();
        const float cz = (r.e(sumZ) * 0.5).toFloat();
        float hx = (r.e(maxX) - cx).toFloat();
        float hy = (r.e(maxY) - cy).toFloat();
        Ext hz = r.e(maxZ) - cz;
        Ext largest = r.e(belowEqualOrUnordered(hx, hy) ? hy : hx);
        if (belowEqualOrUnordered(largest.v, hz.v))
            largest = hz;
        const Ext scaled = largest * static_cast<double>(asFloat(kFloat1em5Bits));
        float epsilon = scaled.toFloat();
        if (belowEqualOrUnordered(scaled.v, static_cast<double>(asFloat(kFloat1em20Bits))))
            epsilon = asFloat(kFloat1em20Bits);
        if (belowEqualOrUnordered(hx, epsilon))
            hx = epsilon;
        if (belowEqualOrUnordered(hy, epsilon))
            hy = epsilon;
        if (belowEqualOrUnordered(hz.v, epsilon))
            hz = r.e(epsilon);
        float o[12];
        o[0] = (r.e(hx) * B[0]).toFloat();
        o[1] = (r.e(B[4]) * hy).toFloat();
        o[2] = (r.e(B[8]) * hz).toFloat();
        o[3] = ((r.e(B[8]) * cz + r.e(B[4]) * cy) + r.e(cx) * B[0]).toFloat();
        o[4] = (r.e(hx) * B[1]).toFloat();
        o[5] = (r.e(B[5]) * hy).toFloat();
        o[6] = (r.e(B[9]) * hz).toFloat();
        o[7] = ((r.e(B[9]) * cz + r.e(B[5]) * cy) + r.e(cx) * B[1]).toFloat();
        o[8] = (r.e(hx) * B02).toFloat();
        o[9] = (r.e(hy) * B12).toFloat();
        o[10] = (r.e(B[10]) * hz).toFloat();
        o[11] = ((r.e(B[10]) * cz + r.e(cy) * B12) + r.e(cx) * B02).toFloat();
        std::memcpy(out.m, o, sizeof(o));
        g_temporary.pop();
    }
}
