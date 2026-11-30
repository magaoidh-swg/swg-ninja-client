// dpvs.dll: the screen rectangle of a portal (its mesh and its box seen by the camera) and the camera through it
// DpvsPortal.cpp
//
#include "DpvsVisibility.h"
#include "DpvsOcclusion.h"

#include "DpvsMath.h"

namespace dpvs
{
    namespace
    {
        using X87::Ext;

        inline Ext absolute(const Ext &v)
        {
            Ext a = v;
            a.v = std::fabs(a.v);
            return a;
        }

        // the eye in the unit frame of `a` moved by `b`: P = b * a, then -P^-1 t by the cofactors, scaled by -1 / det
        void eyeInProduct(float out[3], const Matrix3x4 &a, const Matrix3x4 &b)
        {
            const X87::Rounder r;
            const float *const A = a.m;
            const float *const B = b.m;
            const Ext p00 = (r.e(A[4]) * B[1] + r.e(A[0]) * B[0]) + r.e(B[2]) * A[8];
            const Ext p01 = (r.e(A[9]) * B[2] + r.e(A[1]) * B[0]) + r.e(A[5]) * B[1];
            const Ext p02 = (r.e(A[6]) * B[1] + r.e(A[10]) * B[2]) + r.e(B[0]) * A[2];
            const float p10 = ((r.e(B[6]) * A[8] + r.e(A[4]) * B[5]) + r.e(B[4]) * A[0]).toFloat();
            const float p11 = ((r.e(A[9]) * B[6] + r.e(A[5]) * B[5]) + r.e(A[1]) * B[4]).toFloat();
            const Ext p12 = (r.e(B[4]) * A[2] + r.e(A[10]) * B[6]) + r.e(A[6]) * B[5];
            const float p20 = ((r.e(B[10]) * A[8] + r.e(A[4]) * B[9]) + r.e(B[8]) * A[0]).toFloat();
            const float p21 = ((r.e(A[9]) * B[10] + r.e(B[9]) * A[5]) + r.e(B[8]) * A[1]).toFloat();
            const Ext p22 = (r.e(B[8]) * A[2] + r.e(A[10]) * B[10]) + r.e(A[6]) * B[9];
            const float t0 = (((r.e(A[11]) * B[2] + r.e(A[3]) * B[0]) + r.e(A[7]) * B[1]) + B[3]).toFloat();
            const float t1 = (((r.e(A[11]) * B[6] + r.e(A[7]) * B[5]) + r.e(A[3]) * B[4]) + B[7]).toFloat();
            const float t2 = (((r.e(A[11]) * B[10] + r.e(A[7]) * B[9]) + r.e(B[8]) * A[3]) + B[11]).toFloat();
            const float c0 = (p22 * p11 - r.e(p21) * p12).toFloat();
            const float c1 = (r.e(p20) * p12 - p22 * p10).toFloat();
            const Ext c2 = r.e(p21) * p10 - r.e(p20) * p11;
            const float c2f = c2.toFloat();
            const float s = (-1.0 / ((c2 * p02 + r.e(c1) * p01) + r.e(c0) * p00)).toFloat();
            out[0] = (((((r.e(p21) * p02 - p22 * p01) * t1) + (p12 * p01 - r.e(p11) * p02) * t2) + r.e(c0) * t0) * s).toFloat();
            out[1] = ((((p22 * p00 - r.e(p20) * p02) * t1 + (r.e(p10) * p02 - p12 * p00) * t2) + r.e(c1) * t0) * s).toFloat();
            out[2] = ((((r.e(p20) * p01 - r.e(p21) * p00) * t1 + (r.e(p11) * p00 - r.e(p10) * p01) * t2) + r.e(c2f) * t0) * s).toFloat();
        }

        // the eye in the box's unit frame {x, y, z, 1}; orthographic: the camera's direction {x, y, z, 0} (minus the third column of the inverse)
        void boxEyeImpl(float out[4], const Matrix3x4 &box, const Matrix3x4 &objectToCamera)
        {
            if (g_view.orthographic)
            {
                Matrix3x4 m;
                multiply3x4(m, box, objectToCamera);
                inverse3x4(m, m);
                out[3] = 0.0f;
                out[0] = -m.m[2];
                out[2] = -m.m[10];
                out[1] = -m.m[6];
                return;
            }
            float e[3];
            eyeInProduct(e, box, objectToCamera);
            out[0] = e[0];
            out[1] = e[1];
            out[2] = e[2];
            out[3] = 1.0f;
        }

        // the polygon `in` (n points) clipped by a plane (kept: distance >= 0); 0 when every point is outside (distance <= 0)
        i32 polygonClip(float *out, const float *in, const float plane[4], i32 n)
        {
            if (n <= 0)
                return 0;
            const X87::Rounder r;
            float d[32];                           // -distance of each point
            bool allOutside = true;
            for (i32 k = 0; k < n; ++k)
            {
                const float *const v = in + 3 * k;
                const Ext m = -(((r.e(v[0]) * plane[0] + r.e(v[2]) * plane[2]) + r.e(v[1]) * plane[1]) + plane[3]);
                d[k] = m.toFloat();
                if (belowOrUnordered(m.v, 0.0))
                    allOutside = false;
            }
            if (allOutside)
                return 0;
            i32 count = 0;
            bool outside = !belowEqualOrUnordered(d[0], 0.0);
            for (i32 i = 0; i < n; ++i)
            {
                const i32 j = i + 1 == n ? 0 : i + 1;
                const bool outsideI = outside;
                outside = !belowEqualOrUnordered(d[j], 0.0);
                i32 a, b;                          // a outside, b inside: the point on the edge from a toward b
                if (!outsideI)
                {
                    std::memcpy(out + 3 * count++, in + 3 * i, 12);
                    if (!outside)
                        continue;
                    a = j;
                    b = i;
                }
                else
                {
                    if (outside)
                        continue;
                    a = i;
                    b = j;
                }
                const Ext t = r.e(d[a]) / (r.e(d[a]) - d[b]);
                const float *const va = in + 3 * a;
                const float *const vb = in + 3 * b;
                float *const o = out + 3 * count++;
                o[0] = ((r.e(vb[0]) - va[0]) * t + va[0]).toFloat();
                o[1] = ((r.e(vb[1]) - va[1]) * t + va[1]).toFloat();
                o[2] = ((r.e(vb[2]) - va[2]) * t + va[2]).toFloat();
            }
            return count;
        }

        // points through a projection to the viewport's pixels {x, y, depth 0 .. 1} (`out` may be `in`)
        void pixelProjectImpl(float *out, const float *in, i32 n, const Matrix4x4f &projection, const float viewport[4])
        {
            const X87::Rounder r;
            const Ext sxr = (r.e(viewport[1]) - viewport[0]) * 0.5;
            const float sx = sxr.toFloat();
            const float ox = (sxr + viewport[0]).toFloat();
            const Ext h = r.e(viewport[3]) - viewport[2];
            const float sy = (h * -0.5).toFloat();
            const float oy = (h * 0.5 + viewport[2]).toFloat();
            const float *const m = projection.m;
            for (i32 k = 0; k < n; ++k)
            {
                const double x = in[3 * k], y = in[3 * k + 1], z = in[3 * k + 2];
                const Ext iw = 1.0 / (((r.e(z) * m[14] + r.e(y) * m[13]) + r.e(x) * m[12]) + m[15]);
                float *const o = out + 3 * k;
                o[0] = (((((r.e(z) * m[2] + r.e(y) * m[1]) + r.e(x) * m[0]) + m[3]) * iw) * sx + ox).toFloat();
                o[1] = (((((r.e(z) * m[6] + r.e(y) * m[5]) + r.e(x) * m[4]) + m[7]) * iw) * sy + oy).toFloat();
                o[2] = (((((r.e(z) * m[10] + r.e(y) * m[9]) + r.e(x) * m[8]) + m[11]) * iw + 1.0) * 0.5).toFloat();
            }
        }

        // the depth range (0 .. 1) of a box from the clip-space z / |w| of its eight corners (the box's axes in the clip space's z and w rows
        // a perspective projection, m[15] = +-0, takes the camera's z as w); a corner with w = 0 counts as -1
        void boxDepthRange(float depth[2], const Matrix3x4 &objectToCamera, const ImpCamera *camera, const Matrix3x4 &box)
        {
            const X87::Rounder r;
            const float *const P = camera->projection.m;
            float Z0, Z1, Z2, Zt, W0, W1, W2, Wt;
            if ((asBits(P[15]) & 0x7fffffffu) == 0)
            {
                const float *const m = objectToCamera.m;
                const float *const b = box.m;
                W0 = ((r.e(b[8]) * m[10] + r.e(b[4]) * m[9]) + r.e(b[0]) * m[8]).toFloat();
                W1 = ((r.e(b[9]) * m[10] + r.e(b[5]) * m[9]) + r.e(b[1]) * m[8]).toFloat();
                W2 = ((r.e(b[10]) * m[10] + r.e(b[6]) * m[9]) + r.e(b[2]) * m[8]).toFloat();
                Wt = (((r.e(b[11]) * m[10] + r.e(b[7]) * m[9]) + r.e(b[3]) * m[8]) + m[11]).toFloat();
                Z0 = (r.e(W0) * P[10]).toFloat();
                Z1 = (r.e(W1) * P[10]).toFloat();
                Z2 = (r.e(W2) * P[10]).toFloat();
                Zt = (r.e(Wt) * P[10] + P[11]).toFloat();
            }
            else
            {
                Matrix4x4f c;
                multiply4x4(c, box, objectToCamera);
                for (int j = 0; j < 4; ++j)
                {
                    const double x = c.m[j], y = c.m[4 + j], z = c.m[8 + j], w = c.m[12 + j];
                    c.m[j] = (((r.e(x) * P[0] + r.e(y) * P[1]) + r.e(w) * P[3]) + r.e(z) * P[2]).toFloat();
                    c.m[4 + j] = (((r.e(w) * P[7] + r.e(z) * P[6]) + r.e(x) * P[4]) + r.e(y) * P[5]).toFloat();
                    c.m[8 + j] = (((r.e(z) * P[10] + r.e(x) * P[8]) + r.e(w) * P[11]) + r.e(y) * P[9]).toFloat();
                    c.m[12 + j] = (((r.e(y) * P[13] + r.e(z) * P[14]) + r.e(w) * P[15]) + r.e(x) * P[12]).toFloat();
                }
                Z0 = c.m[8];
                Z1 = c.m[9];
                Z2 = c.m[10];
                Zt = c.m[11];
                W0 = c.m[12];
                W1 = c.m[13];
                W2 = c.m[14];
                Wt = c.m[15];
            }
            Ext lowest = r.e(static_cast<double>(asFloat(kFloatMaxBits)));
            float highest = asFloat(kFloatLowestBits);
            const auto corner = [&](const Ext &w, const Ext &z) {
                const Ext aw = absolute(w);
                const Ext q = equalOrUnordered(aw.v, 0.0) ? r.e(-1.0) : z / aw;
                const float qf = q.toFloat();
                if (!belowEqualOrUnordered(q.v, highest))
                    highest = qf;
                if (belowOrUnordered(q.v, lowest.v))
                    lowest = r.e(qf);
            };
            const Ext ar = r.e(Wt) - W0;
            const float A = ar.toFloat();
            const Ext br = ar - W1;
            const float B = br.toFloat();
            corner(br - W2, ((r.e(Zt) - Z0) - Z1) - Z2);
            corner(r.e(B) + W2, ((r.e(Zt) - Z0) - Z1) + Z2);
            corner((r.e(A) + W1) - W2, ((r.e(Zt) - Z0) + Z1) - Z2);
            corner((r.e(A) + W2) + W1, ((r.e(Zt) - Z0) + Z2) + Z1);
            const Ext cr = (r.e(Wt) + W0) - W1;
            const float C = cr.toFloat();
            corner(cr - W2, ((r.e(Zt) + Z0) - Z1) - Z2);
            corner(r.e(C) + W2, ((r.e(Zt) + Z0) - Z1) + Z2);
            corner(((r.e(Wt) + W1) + W0) - W2, ((r.e(Zt) + Z1) + Z0) - Z2);
            corner(((r.e(Wt) + W2) + W1) + W0, ((r.e(Zt) + Z2) + Z1) + Z0);
            depth[0] = ((lowest + 1.0) * 0.5).toFloat();
            depth[1] = ((r.e(highest) + 1.0) * 0.5).toFloat();
        }

        // the corner indices of the box's six faces
        const i32 kBoxFaces[6][4] = {{0, 2, 6, 4}, {1, 0, 4, 5}, {1, 3, 2, 0}, {1, 5, 7, 3}, {2, 3, 7, 6}, {6, 7, 5, 4}};

        // the pixel rectangle {x0, x1, y0, y1} and the depth range of a box (a 3x4 in the object, `objectToCamera` its object's matrix) seen by
        // the camera: the whole viewport when the eye is inside it; else its faces clipped by the side planes 2 .. 6, a face reaching behind plane 1 (the
        // near plane) giving the whole viewport and the corners' depth range; false when nothing is left
        bool boxScreenRectImpl(float rect[4], float depth[2], const Matrix3x4 &objectToCamera, ImpCamera *camera, const Matrix3x4 &box)
        {
            const X87::Rounder r;
            float corners[24];
            boxCorners(corners, box, objectToCamera);
            float eye[4];
            boxEyeImpl(eye, box, objectToCamera);
            const double nw = -static_cast<double>(eye[3]);
            u32 outside = belowOrUnordered(eye[0], nw) ? 1u : 0u;
            if (!belowEqualOrUnordered(eye[0], eye[3]))
                outside |= 8;
            if (belowOrUnordered(eye[1], nw))
                outside |= 2;
            if (!belowEqualOrUnordered(eye[1], eye[3]))
                outside |= 0x10;
            if (belowOrUnordered(eye[2], nw))
                outside |= 4;
            if (!belowEqualOrUnordered(eye[2], eye[3]))
                outside |= 0x20;
            const float *const P = camera->projection.m;
            const float *const vp = camera->viewportPixels;
            if (outside == 0)
            {
                std::memcpy(rect, vp, 16);
                Ext largest = r.e(-1.0);
                for (int k = 0; k < 8; ++k)
                {
                    const float *const c = corners + 3 * k;
                    const Ext z = ((r.e(P[9]) * c[1] + r.e(P[8]) * c[0]) + r.e(P[10]) * c[2]) + P[11];
                    const Ext w = ((r.e(P[14]) * c[2] + r.e(P[13]) * c[1]) + r.e(P[12]) * c[0]) + P[15];
                    if (belowEqualOrUnordered(z.v, (-w).v))
                        continue;
                    const Ext q = z / w;
                    const float qf = q.toFloat();
                    if (!belowEqualOrUnordered(q.v, largest.v))
                        largest = r.e(qf);
                }
                if (!belowEqualOrUnordered(largest.v, 1.0))
                    largest = r.e(1.0);
                depth[0] = 0.0f;
                depth[1] = ((largest + 1.0) * 0.5).toFloat();
                return true;
            }
            float maxX = vp[0], minX = vp[1], maxY = vp[2], minY = vp[3];
            float maxZ = 0.0f, minZ = 1.0f;
            bool any = false;
            const float *const nearPlane = camera->planes[1];
            for (const i32 *face : kBoxFaces)
            {
                float bufferA[30], bufferB[30];
                float *in = bufferA;
                float *out = bufferB;
                for (int k = 0; k < 4; ++k)
                    std::memcpy(in + 3 * k, corners + 3 * face[k], 12);
                i32 n = 4;
                bool left = true;
                for (int plane = 2; plane <= 6; ++plane)
                {
                    n = polygonClip(out, in, camera->planes[plane], n);
                    if (n == 0)
                    {
                        left = false;
                        break;
                    }
                    float *const t = in;
                    in = out;
                    out = t;
                }
                if (!left)
                    continue;
                any = true;
                for (i32 k = 0; k < n; ++k)
                {
                    const float *const v = in + 3 * k;
                    const Ext d = ((r.e(v[0]) * nearPlane[0] + r.e(v[2]) * nearPlane[2]) + r.e(v[1]) * nearPlane[1]) + nearPlane[3];
                    if (!belowOrUnordered(d.v, 0.0))
                        continue;
                    // a face reaches behind the near plane: the whole viewport, the depth range of the corners
                    std::memcpy(rect, vp, 16);
                    boxDepthRange(depth, objectToCamera, camera, box);
                    Ext d0 = r.e(depth[0]);
                    if (belowEqualOrUnordered(d0.v, 0.0))
                        d0 = r.e(0.0);
                    depth[0] = d0.toFloat();
                    Ext d1 = r.e(depth[1]);
                    if (!belowOrUnordered(d1.v, 1.0))
                        d1 = r.e(1.0);
                    depth[1] = d1.toFloat();
                    if (belowOrUnordered(d1.v, 0.0))
                        depth[1] = 0.0f;
                    if (belowOrUnordered(depth[1], d0.v))
                        depth[0] = depth[1];
                    return true;
                }
                pixelProjectImpl(in, in, n, camera->projection, vp);
                for (i32 k = 0; k < n; ++k)
                {
                    const float x = in[3 * k], y = in[3 * k + 1], z = in[3 * k + 2];
                    if (belowOrUnordered(x, minX))
                        minX = x;
                    if (belowOrUnordered(y, minY))
                        minY = y;
                    if (belowOrUnordered(z, minZ))
                        minZ = z;
                    if (!belowEqualOrUnordered(x, maxX))
                        maxX = x;
                    if (!belowEqualOrUnordered(y, maxY))
                        maxY = y;
                    if (!belowEqualOrUnordered(z, maxZ))
                        maxZ = z;
                }
            }
            if (!any)
                return false;
            if (belowEqualOrUnordered(minZ, 0.0))
                minZ = 0.0f;
            if (!belowOrUnordered(maxZ, 1.0))
                maxZ = 1.0f;
            if (!belowEqualOrUnordered(minZ, maxZ))
                return false;
            rect[0] = minX;
            rect[1] = (r.e(maxX) + 1.0).toFloat();
            rect[2] = minY;
            rect[3] = (r.e(maxY) + 1.0).toFloat();
            depth[1] = maxZ;
            depth[0] = minZ;
            return true;
        }

        // the rectangle of the model box of the object being tested (g_view.object; the view's depth range at +0x24)
        bool meshObjectBoxRect(float rect[4])
        {
            g_view.flags |= 0x10;
            ImpObject *const o = g_view.object;
            ImpCamera *const camera = g_view.camera;
            const Matrix3x4 *const box = modelBox(o->model);
            const Matrix3x4 *const m = objectToCamera(o, camera);
            return boxScreenRectImpl(rect, viewDepth(), *m, camera, *box);
        }

        // out = p * a (the 3x4 with the row 0 0 0 1)
        void projectionProductGeneral(Matrix4x4f &out, const Matrix3x4 &a, const Matrix4x4f &p)
        {
            const X87::Rounder r;
            const float *const A = a.m;
            const float *const P = p.m;
            for (int i = 0; i < 4; ++i)
            {
                const float *const row = P + 4 * i;
                for (int j = 0; j < 4; ++j)
                {
                    const Ext sum = (r.e(row[2]) * A[8 + j] + r.e(row[1]) * A[4 + j]) + r.e(row[0]) * A[j];
                    out.m[4 * i + j] = (j == 3 ? sum + row[3] : sum).toFloat();
                }
            }
        }

        // out = p * a; a projection with p[15] = +-0 takes the shape of a perspective one (only p[0], p[2], p[5], p[6], p[10], p[11] used, the
        // last row the third row of a)
        void projectionProduct(Matrix4x4f &out, const Matrix3x4 &a, const Matrix4x4f &p)
        {
            const float *const P = p.m;
            if (asBits(P[15]) & 0x7fffffffu)
            {
                projectionProductGeneral(out, a, p);
                return;
            }
            const X87::Rounder r;
            const float *const A = a.m;
            float *const o = out.m;
            o[0] = (r.e(A[0]) * P[0] + r.e(P[2]) * A[8]).toFloat();
            o[1] = (r.e(P[2]) * A[9] + r.e(P[0]) * A[1]).toFloat();
            o[2] = (r.e(P[2]) * A[10] + r.e(P[0]) * A[2]).toFloat();
            o[3] = (r.e(P[2]) * A[11] + r.e(P[0]) * A[3]).toFloat();
            o[4] = (r.e(P[6]) * A[8] + r.e(P[5]) * A[4]).toFloat();
            o[5] = (r.e(P[6]) * A[9] + r.e(P[5]) * A[5]).toFloat();
            o[6] = (r.e(P[6]) * A[10] + r.e(P[5]) * A[6]).toFloat();
            o[7] = (r.e(P[6]) * A[11] + r.e(P[5]) * A[7]).toFloat();
            o[8] = (r.e(P[10]) * A[8]).toFloat();
            o[9] = (r.e(P[10]) * A[9]).toFloat();
            o[10] = (r.e(P[10]) * A[10]).toFloat();
            o[11] = (r.e(P[10]) * A[11] + P[11]).toFloat();
            o[12] = A[8];
            o[13] = A[9];
            o[14] = A[10];
            o[15] = A[11];
        }

        // the bounds of points through a 4x4 (x / w, y / w, z / w); true (bounds unfinished) as soon as a point is at or behind w (z <= -w)
        bool projectedBounds(float minimum[3], float maximum[3], const float *points, const Matrix4x4f &matrix, i32 count)
        {
            for (int k = 0; k < 3; ++k)
            {
                minimum[k] = asFloat(kFloatMaxBits);
                maximum[k] = asFloat(kFloatLowestBits);
            }
            const X87::Rounder r;
            const float *const M = matrix.m;
            for (i32 i = 0; i < count; ++i, points += 3)
            {
                const double x = points[0], y = points[1], z = points[2];
                const Ext zc = ((r.e(M[10]) * z + r.e(M[9]) * y) + r.e(M[8]) * x) + M[11];
                const Ext wc = ((r.e(M[14]) * z + r.e(M[13]) * y) + r.e(M[12]) * x) + M[15];
                if (belowEqualOrUnordered(zc.v, (-wc).v))
                    return true;
                const Ext iw = 1.0 / wc;
                const float p[3] = {((((r.e(M[2]) * z + r.e(M[1]) * y) + r.e(M[0]) * x) + M[3]) * iw).toFloat(),
                                    ((((r.e(M[6]) * z + r.e(M[5]) * y) + r.e(M[4]) * x) + M[7]) * iw).toFloat(), (zc * iw).toFloat()};
                for (int k = 0; k < 3; ++k)
                {
                    if (!belowOrUnordered(minimum[k], p[k]))
                        minimum[k] = p[k];
                    if (belowEqualOrUnordered(maximum[k], p[k]))
                        maximum[k] = p[k];
                }
            }
            return false;
        }
    }

    // shared with the box silhouettes (DpvsSilhouette.cpp)
    void eyeInBox(float out[4], const Matrix3x4 &box, const Matrix3x4 &objectToCamera) { boxEyeImpl(out, box, objectToCamera); }
    void projectToPixels(float *out, const float *in, i32 n, const Matrix4x4f &projection, const float viewport[4]) { pixelProjectImpl(out, in, n, projection, viewport); }
    bool boxScreenRect(float rect[4], float depth[2], const Matrix3x4 &objectToCamera, ImpCamera *camera, const Matrix3x4 &box)
    {
        return boxScreenRectImpl(rect, depth, objectToCamera, camera, box);
    }

    // shared with the node occlusion test
    i32 clipPolygonByPlane(float *out, const float *in, const float plane[4], i32 n) { return polygonClip(out, in, plane, n); }

    // shared with the mesh occluders' silhouette (DpvsMeshSilhouette.cpp)
    void projectionTimes(Matrix4x4f &out, const Matrix3x4 &a, const Matrix4x4f &projection) { projectionProduct(out, a, projection); }

    // shared with the occluders
    void depthRangeOfBox(float depth[2], const Matrix3x4 &objectToCamera, const ImpCamera *camera, const Matrix3x4 &box)
    {
        boxDepthRange(depth, objectToCamera, camera, box);
    }

    // MeshModel slot 2, the pixel rectangle of the mesh of the object being tested: its box's rectangle, narrowed to the mesh's
    // projected vertices when none of them is behind the camera (the view's depth range narrowed too); false when nothing is left
    bool meshScreenRectangle(ImpModel *self, void *argument)
    {
        float *const rect = static_cast<float *>(argument);
        ++statistic(kStatMeshScreenRects);
        ImpCamera *const camera = g_view.camera;
        const Matrix3x4 *const m = objectToCamera(g_view.object, camera);
        if (!meshObjectBoxRect(rect))
            return false;
        ModelVertices v = {nullptr, 0};
        self->vtable->getCounts(self, &v);
        Matrix4x4f product;
        projectionProduct(product, *m, camera->projection);
        float minimum[3] = {0, 0, 0}, maximum[3] = {0, 0, 0};
        if (!projectedBounds(minimum, maximum, v.vertices, product, v.count))
        {
            const X87::Rounder r;
            const Ext nearDepth = (r.e(minimum[2]) + 1.0) * 0.5;
            const Ext farDepth = (r.e(maximum[2]) + 1.0) * 0.5;
            const float farF = farDepth.toFloat();
            if (belowOrUnordered(farDepth.v, 0.0))
                return false;
            float *const depth = viewDepth();
            if (!belowEqualOrUnordered(nearDepth.v, depth[0]))
                depth[0] = nearDepth.toFloat();
            if (!belowEqualOrUnordered(depth[1], farF))
                depth[1] = farF;
            if (belowEqualOrUnordered(depth[1], depth[0]))
                depth[1] = depth[0];
            const float *const vp = g_view.viewport;
            const Ext sxr = (r.e(vp[1]) - vp[0]) * 0.5;
            const float sx = sxr.toFloat();
            const Ext ox = sxr + vp[0];
            const Ext h = r.e(vp[3]) - vp[2];
            const float sy = (h * -0.5).toFloat();
            const float oy = (h * 0.5 + vp[2]).toFloat();
            const float x0 = (r.e(minimum[0]) * sx + ox).toFloat();
            const float x1 = ((r.e(maximum[0]) * sx + ox) + 1.0).toFloat();
            const float y0 = (r.e(maximum[1]) * sy + oy).toFloat();
            const float y1 = ((r.e(minimum[1]) * sy + oy) + 1.0).toFloat();
            if (belowEqualOrUnordered(rect[0], x0))
                rect[0] = x0;
            if (!belowOrUnordered(rect[1], x1))
                rect[1] = x1;
            if (belowEqualOrUnordered(rect[1], rect[0]))
                return false;
            if (belowEqualOrUnordered(rect[2], y0))
                rect[2] = y0;
            if (!belowOrUnordered(rect[3], y1))
                rect[3] = y1;
            if (belowEqualOrUnordered(rect[3], rect[2]))
                return false;
        }
        if (g_debugFlags & 8)
            unimplemented(0x61a0917b, "the debug rectangle of a mesh (the library's debug flags; never set by the client)");
        return true;
    }

    // the pixel rectangle of an object (a portal or region: its model's slot 2; else its box model's); with one the view's flags 0x10 set, 0x8000
    // cleared
    bool objectScreenRect(ImpObject *o, float rect[4])
    {
        const bool ok = ((o->flags >> 22) & 1) ? o->model->vtable->slot2(o->model, rect) : boxModelScreenRect(o->model, rect);
        if (ok)
            g_view.flags = (g_view.flags | 0x10) & 0xffff7fffu;
        return ok;
    }

    // slot 1 of a physical portal's table: the portal is both keys of its path record; the current camera's matrix in the target cell
    // (worldToCell of the target * cellToWorld of the camera's cell * cameraToCell)
    bool portalCameraThrough(ImpObject *portal, void **portalKey, void **otherKey, Matrix3x4 *cameraToTarget, ImpCell *target)
    {
        *portalKey = portal;
        *otherKey = portal;
        ImpCamera *const camera = g_view.camera;
        multiply3x4(*cameraToTarget, camera->cameraToCell, implementationOf<ImpCell>(camera->cell)->cellToWorld);
        const X87::Rounder r;
        const float *const W = target->worldToCell.m;
        float *const o = cameraToTarget->m;
        for (int j = 0; j < 4; ++j)
        {
            const double x = o[j], y = o[4 + j], z = o[8 + j];
            o[j] = ((r.e(z) * W[2] + r.e(y) * W[1]) + r.e(x) * W[0]).toFloat();
            o[4 + j] = ((r.e(x) * W[4] + r.e(z) * W[6]) + r.e(y) * W[5]).toFloat();
            o[8 + j] = ((r.e(x) * W[8] + r.e(z) * W[10]) + r.e(y) * W[9]).toFloat();
        }
        o[3] = (r.e(W[3]) + o[3]).toFloat();
        o[7] = (r.e(W[7]) + o[7]).toFloat();
        o[11] = (r.e(W[11]) + o[11]).toFloat();
        return true;
    }
}
