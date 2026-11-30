// dpvs.dll: the screen rectangle and the silhouette of a model's box (Model slots 2 and 6 of the
// visibility query's occlusion part)
// DpvsSilhouette.cpp
//
// Both read the box of g_view.object's TEST model (ImpObject +0x10), whatever model they are called on (do not use `this`).  The
// box is a 3x4 mapping the unit cube to the object; with the object-to-camera matrix and the projection it becomes a 4x4 whose eight corners
// are projected together (the reciprocals of the w by products, two quadruples at a time).  The rectangle is the corners' bounds
// when every corner lies in front (else the general case); the silhouette is the polygon of the corners with the edges between a face
// toward the eye and one away, and one depth triangle per face toward the eye; a box reaching behind the near plane is clipped face by face.
// Also here: the depth triangles of a written mesh occluder (the faces of its box turned away from the eye).
#include "DpvsOcclusion.h"

#include "DpvsLibrary.h"
#include "DpvsMath.h"
#include "DpvsVisibility.h"

namespace dpvs
{
    namespace
    {
        using X87::Ext;

        // the bounds of points (3 floats each); the CMOV path (fucomi / fcmov, CPU flag 2) and the plain path differ only for NaN
        void bounds3(float lo[3], float hi[3], const float *p, i32 n)
        {
            if (cpuFlags() & 2)
            {
                float mn[3] = {p[0], p[1], p[2]}, mx[3] = {p[0], p[1], p[2]};
                for (i32 k = 1; k < n; ++k)
                    for (int c = 0; c < 3; ++c)
                    {
                        const float v = p[3 * k + c];
                        if (belowOrUnordered(v, mn[c]))
                            mn[c] = v;
                        if (!belowEqualOrUnordered(v, mx[c]))
                            mx[c] = v;
                    }
                for (int c = 0; c < 3; ++c)
                {
                    lo[c] = mn[c];
                    hi[c] = mx[c];
                }
                return;
            }
            float mn[3] = {p[0], p[1], p[2]}, mx[3] = {p[0], p[1], p[2]};
            for (i32 k = 1; k < n; ++k)
                for (int c = 0; c < 3; ++c)
                {
                    const float v = p[3 * k + c];
                    if (!belowOrUnordered(mn[c], v))
                        mn[c] = v;
                    if (belowEqualOrUnordered(mx[c], v))
                        mx[c] = v;
                }
            for (int c = 0; c < 3; ++c)
            {
                lo[c] = mn[c];
                hi[c] = mx[c];
            }
        }

        // projection * objectToCamera * box as a 4x4 (a perspective projection, P[15] = +-0, takes the camera's z row as w)
        void boxClipMatrix(float out[16], const Matrix3x4 &boxM, const Matrix3x4 &cam, const Matrix4x4f &proj)
        {
            const X87::Rounder r;
            const float *const P = proj.m;
            if ((asBits(P[15]) & 0x7fffffffu) == 0)
            {
                const float *const b = boxM.m;
                const float *const m = cam.m;
                float T[8];
                T[0] = ((r.e(b[0]) * m[0] + r.e(b[8]) * m[2]) + r.e(b[4]) * m[1]).toFloat();
                T[1] = ((r.e(b[1]) * m[0] + r.e(b[9]) * m[2]) + r.e(b[5]) * m[1]).toFloat();
                T[2] = ((r.e(b[2]) * m[0] + r.e(b[10]) * m[2]) + r.e(b[6]) * m[1]).toFloat();
                T[3] = (((r.e(b[3]) * m[0] + r.e(b[11]) * m[2]) + r.e(b[7]) * m[1]) + m[3]).toFloat();
                T[4] = ((r.e(b[0]) * m[4] + r.e(b[8]) * m[6]) + r.e(b[4]) * m[5]).toFloat();
                T[5] = ((r.e(b[1]) * m[4] + r.e(b[9]) * m[6]) + r.e(b[5]) * m[5]).toFloat();
                T[6] = ((r.e(b[2]) * m[4] + r.e(b[10]) * m[6]) + r.e(b[6]) * m[5]).toFloat();
                T[7] = (((r.e(b[3]) * m[4] + r.e(b[11]) * m[6]) + r.e(b[7]) * m[5]) + m[7]).toFloat();
                const Ext W0 = (r.e(m[10]) * b[8] + r.e(m[9]) * b[4]) + r.e(m[8]) * b[0];
                const float W1 = ((r.e(m[10]) * b[9] + r.e(m[9]) * b[5]) + r.e(m[8]) * b[1]).toFloat();
                const float W2 = ((r.e(m[10]) * b[10] + r.e(m[9]) * b[6]) + r.e(m[8]) * b[2]).toFloat();
                const float W3 = (((r.e(m[10]) * b[11] + r.e(m[9]) * b[7]) + r.e(m[8]) * b[3]) + m[11]).toFloat();
                out[12] = W0.toFloat();
                out[13] = W1;
                out[14] = W2;
                out[15] = W3;
                out[0] = (r.e(P[2]) * W0.v + r.e(P[0]) * T[0]).toFloat();
                out[1] = (r.e(P[2]) * W1 + r.e(P[0]) * T[1]).toFloat();
                out[2] = (r.e(P[2]) * W2 + r.e(P[0]) * T[2]).toFloat();
                out[3] = (r.e(P[2]) * W3 + r.e(P[0]) * T[3]).toFloat();
                out[4] = (r.e(P[6]) * W0.v + r.e(P[5]) * T[4]).toFloat();
                out[5] = (r.e(P[6]) * W1 + r.e(P[5]) * T[5]).toFloat();
                out[6] = (r.e(P[6]) * W2 + r.e(P[5]) * T[6]).toFloat();
                out[7] = (r.e(P[6]) * W3 + r.e(P[5]) * T[7]).toFloat();
                out[8] = (r.e(P[10]) * W0.v).toFloat();
                out[9] = (r.e(P[10]) * W1).toFloat();
                out[10] = (r.e(P[10]) * W2).toFloat();
                out[11] = (r.e(P[10]) * W3 + P[11]).toFloat();
                return;
            }
            Matrix4x4f c;
            multiply4x4(c, boxM, cam);
            for (int j = 0; j < 4; ++j)
            {
                const double a = c.m[j], b = c.m[4 + j], cc = c.m[8 + j], d = c.m[12 + j];
                out[j] = (((r.e(b) * P[1] + r.e(a) * P[0]) + r.e(cc) * P[2]) + r.e(d) * P[3]).toFloat();
                out[4 + j] = (((r.e(b) * P[5] + r.e(cc) * P[6]) + r.e(d) * P[7]) + r.e(a) * P[4]).toFloat();
                out[8 + j] = (((r.e(d) * P[11] + r.e(a) * P[8]) + r.e(cc) * P[10]) + r.e(b) * P[9]).toFloat();
                out[12 + j] = (((r.e(b) * P[13] + r.e(cc) * P[14]) + r.e(d) * P[15]) + r.e(a) * P[12]).toFloat();
            }
        }

        // the eight corners of the unit cube through the 4x4, divided by w (corner k: x from bit 0, y bit 1, z bit 2); false when a w is not > 0
        bool boxClipCorners(float out[24], const float M[16])
        {
            const X87::Rounder r;
            const Ext twoX = r.e(M[12]) + M[12];
            const float twoZ = (r.e(M[14]) + M[14]).toFloat();
            const Ext w000E = ((r.e(M[15]) - M[12]) - M[13]) - M[14];
            const float w000 = w000E.toFloat();
            const float w100 = (w000E + twoX.v).toFloat();
            const Ext t010 = (r.e(M[13]) + M[13]) + w000;
            const float w010 = t010.toFloat();
            const float w110 = (t010 + twoX.v).toFloat();
            const float w001 = (r.e(w000) + twoZ).toFloat();
            const float w101 = (r.e(w100) + twoZ).toFloat();
            const float w011 = (r.e(w010) + twoZ).toFloat();
            const float w111 = (r.e(w110) + twoZ).toFloat();
            float m = belowOrUnordered(w000, w100) ? w000 : w100;
            for (const float w : {w010, w110, w001, w101, w011, w111})
                if (!belowOrUnordered(m, w))
                    m = w;
            if (belowEqualOrUnordered(m, 0.0))
                return false;
            // the reciprocals of the first quadruple
            const Ext p1 = r.e(w010) * w100;
            const Ext p2 = r.e(w110) * p1.v;
            Ext rr = 1.0 / (r.e(w000) * p2.v);
            const float inv000 = (rr * p2.v).toFloat();
            Ext s = r.e(w000) * rr.v;
            const float inv110 = (s * p1.v).toFloat();
            const Ext t = s * w110;
            const float inv100 = (r.e(w010) * t.v).toFloat();
            const Ext inv010 = t * w100;
            // the second quadruple
            const Ext q1 = r.e(w011) * w101;
            const Ext q2 = r.e(w111) * q1.v;
            rr = 1.0 / (r.e(w001) * q2.v);
            const float inv001 = (rr * q2.v).toFloat();
            s = r.e(w001) * rr.v;
            const float inv111 = (s * q1.v).toFloat();
            const Ext t2 = s * w111;
            const float inv101 = (r.e(w011) * t2.v).toFloat();
            const float inv011 = (r.e(w101) * t2.v).toFloat();
            const Ext X000 = ((r.e(M[3]) - M[0]) - M[1]) - M[2];
            const float Y000 = (((r.e(M[7]) - M[4]) - M[5]) - M[6]).toFloat();
            const float Z000 = (((r.e(M[11]) - M[8]) - M[9]) - M[10]).toFloat();
            const float twoM2 = (r.e(M[2]) + M[2]).toFloat();
            const float twoM6 = (r.e(M[6]) + M[6]).toFloat();
            const float twoM10 = (r.e(M[10]) + M[10]).toFloat();
            out[0] = (X000 * inv000).toFloat();
            out[1] = (r.e(Y000) * inv000).toFloat();
            out[2] = (r.e(Z000) * inv000).toFloat();
            out[12] = ((r.e(twoM2) + X000.v) * inv001).toFloat();
            out[13] = ((r.e(twoM6) + Y000) * inv001).toFloat();
            out[14] = ((r.e(twoM10) + Z000) * inv001).toFloat();
            const float twoM0 = (r.e(M[0]) + M[0]).toFloat();
            const float twoM4 = (r.e(M[4]) + M[4]).toFloat();
            const float twoM8 = (r.e(M[8]) + M[8]).toFloat();
            const Ext X100 = r.e(twoM0) + X000.v;
            const float Y100 = (r.e(twoM4) + Y000).toFloat();
            const float Z100 = (r.e(twoM8) + Z000).toFloat();
            out[3] = (X100 * inv100).toFloat();
            out[4] = (r.e(Y100) * inv100).toFloat();
            out[5] = (r.e(Z100) * inv100).toFloat();
            out[15] = ((X100 + twoM2) * inv101).toFloat();
            out[16] = ((r.e(Y100) + twoM6) * inv101).toFloat();
            out[17] = ((r.e(Z100) + twoM10) * inv101).toFloat();
            const float X010 = ((r.e(M[1]) + M[1]) + X000.v).toFloat();
            const float Y010 = ((r.e(M[5]) + M[5]) + Y000).toFloat();
            const float Z010 = ((r.e(M[9]) + M[9]) + Z000).toFloat();
            out[6] = (r.e(X010) * inv010.v).toFloat();
            out[7] = (r.e(Y010) * inv010.v).toFloat();
            out[8] = (r.e(Z010) * inv010.v).toFloat();
            out[18] = ((r.e(X010) + twoM2) * inv011).toFloat();
            out[19] = ((r.e(Y010) + twoM6) * inv011).toFloat();
            out[20] = ((r.e(Z010) + twoM10) * inv011).toFloat();
            const Ext X110 = r.e(X010) + twoM0;
            const float Y110 = (r.e(Y010) + twoM4).toFloat();
            const float Z110 = (r.e(Z010) + twoM8).toFloat();
            out[9] = (X110 * inv110).toFloat();
            out[10] = (r.e(Y110) * inv110).toFloat();
            out[11] = (r.e(Z110) * inv110).toFloat();
            out[21] = ((X110 + twoM2) * inv111).toFloat();
            out[22] = ((r.e(Y110) + twoM6) * inv111).toFloat();
            out[23] = ((r.e(Z110) + twoM10) * inv111).toFloat();
            return true;
        }

        // DpvsOcclusionQuery.cpp has its own copy for the node faces: clip space to the viewport's pixels
        void clipToPixels(float *p, i32 n, const float *vp)
        {
            const X87::Rounder r;
            const float hx = static_cast<float>(r(r(static_cast<double>(vp[1]) - vp[0]) * 0.5));
            const float hy = static_cast<float>(r(r(static_cast<double>(vp[3]) - vp[2]) * -0.5));
            const float ox = static_cast<float>(r(static_cast<double>(hx) + vp[0]));
            const float oy = static_cast<float>(r(static_cast<double>(vp[2]) - hy));
            for (i32 k = 0; k < n; ++k, p += 3)
            {
                p[0] = static_cast<float>(r(r(static_cast<double>(hx) * p[0]) + ox));
                p[1] = static_cast<float>(r(r(static_cast<double>(hy) * p[1]) + oy));
                p[2] = static_cast<float>(r(r(static_cast<double>(p[2]) + 1.0) * 0.5));
            }
        }

        // the pixel rectangle and depth range of the box (the corners' bounds when all lie in front, else)
        bool boxRect(float rect[4], float depth[2], const Matrix3x4 &cam, ImpCamera *camera, const Matrix3x4 &boxM)
        {
            float M[16];
            boxClipMatrix(M, boxM, cam, camera->projection);
            float corners[24];
            bool general = !boxClipCorners(corners, M);
            for (int k = 0; !general && k < 8; ++k)
                if (belowEqualOrUnordered(corners[3 * k + 2], -1.0))
                    general = true;
            if (general)
                return boxScreenRect(rect, depth, cam, camera, boxM);
            float lo[3] = {0.0f, 0.0f, 0.0f}, hi[3] = {0.0f, 0.0f, 0.0f};
            bounds3(lo, hi, corners, 8);
            if (!belowOrUnordered(lo[2], 1.0))
                return false;
            if (belowEqualOrUnordered(lo[2], 0.0))
                lo[2] = 0.0f;
            if (!belowOrUnordered(hi[2], 1.0))
                hi[2] = 1.0f;
            const X87::Rounder r;
            depth[0] = ((r.e(lo[2]) + 1.0) * 0.5).toFloat();
            depth[1] = ((r.e(hi[2]) + 1.0) * 0.5).toFloat();
            const float *const vp = camera->viewportPixels;
            const Ext hxE = (r.e(vp[1]) - vp[0]) * 0.5;
            const float hx = hxE.toFloat();
            const Ext cx = hxE + vp[0];
            const Ext dy = r.e(vp[3]) - vp[2];
            const float hy = (dy * -0.5).toFloat();
            const float cy = ((dy * 0.5) + vp[2]).toFloat();
            rect[0] = ((r.e(lo[0]) * hx) + cx.v).toFloat();
            rect[1] = (((r.e(hi[0]) * hx) + cx.v) + 1.0).toFloat();
            rect[2] = ((r.e(hi[1]) * hy) + cy).toFloat();
            rect[3] = (((r.e(lo[1]) * hy) + cy) + 1.0).toFloat();
            return true;
        }

        // the corner indices of the box's six faces and the edges between corners
        const i32 kFaces[6][4] = {{0, 2, 6, 4}, {1, 0, 4, 5}, {1, 3, 2, 0}, {1, 5, 7, 3}, {2, 3, 7, 6}, {6, 7, 5, 4}};
        const i32 kEdges[12][2] = {{0, 1}, {1, 3}, {2, 3}, {0, 2}, {4, 5}, {5, 7}, {6, 7}, {4, 6}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};

        // the silhouette of a box reaching behind the near plane: each face toward the eye clipped by the side planes 3 .. 6 and projected; false
        // when a clipped point is still behind the near plane, or nothing is left
        bool boxSilhouetteNear(PolygonBuffer *p, float depth[2], const Matrix3x4 &cam, ImpCamera *camera, const Matrix3x4 &boxM)
        {
            ++statistic(kStatBoxNearSilhouettes);
            float eye[4];
            eyeInBox(eye, boxM, cam);
            const double nw = -static_cast<double>(eye[3]);
            u32 faces = belowEqualOrUnordered(eye[0], nw) ? 1u : 0u;
            if (!belowOrUnordered(eye[0], eye[3]))
                faces |= 8;
            if (belowEqualOrUnordered(eye[1], nw))
                faces |= 2;
            if (!belowOrUnordered(eye[1], eye[3]))
                faces |= 0x10;
            if (belowEqualOrUnordered(eye[2], nw))
                faces |= 4;
            if (!belowOrUnordered(eye[2], eye[3]))
                faces |= 0x20;
            if (faces == 0)
                return false;
            float corners[24];
            boxCorners(corners, boxM, cam);
            float projected[0x90];                 // the original's buffer holds 0x124 bytes
            i32 count = 0, triangles = 0;
            const X87::Rounder r;
            for (int f = 0; f < 6; ++f)
            {
                if (!(faces & (1u << f)))
                    continue;
                float buffers[2][0x60];
                float *source = buffers[0];
                float *target = buffers[1];
                for (int k = 0; k < 4; ++k)
                    for (int c = 0; c < 3; ++c)
                        source[3 * k + c] = corners[3 * kFaces[f][k] + c];
                i32 n = 4;
                for (int plane = 3; plane < 7 && n != 0; ++plane)
                {
                    n = clipPolygonByPlane(target, source, camera->planes[plane], n);
                    float *const t = source;
                    source = target;
                    target = t;
                }
                if (n == 0)
                    continue;
                const float *const P1 = camera->planes[1];
                for (i32 k = 0; k < n; ++k)
                {
                    const float *const q = source + 3 * k;
                    const Ext d = ((r.e(q[2]) * P1[2] + r.e(q[0]) * P1[0]) + r.e(q[1]) * P1[1]) + P1[3];
                    if (belowOrUnordered(d.v, 0.0))
                        return false;
                }
                float *const out = projected + 3 * count;
                projectToPixels(out, source, n, camera->projection, camera->viewportPixels);
                std::memcpy(reinterpret_cast<float *>(p->depthTriangles) + 9 * triangles, out, 36);
                ++triangles;
                for (i32 k = 0; k < n; ++k)
                {
                    const i32 cur = count + k;
                    const i32 next = k + 1 == n ? count : cur + 1;
                    polygonAddEdge(p, belowOrUnordered(projected[3 * next + 1], projected[3 * cur + 1]) ? 1 : 0, cur, next);
                }
                count += n;
            }
            if (triangles == 0)
                return false;
            float lo = projected[2];
            float hi = projected[2];
            for (i32 k = 1; k < count; ++k)
            {
                const float z = projected[3 * k + 2];
                if (belowOrUnordered(z, lo))
                    lo = z;
                if (!belowEqualOrUnordered(z, hi))
                    hi = z;
            }
            if (!belowOrUnordered(lo, 1.0))
                return false;
            if (!belowOrUnordered(hi, 1.0))
                hi = 1.0f;
            depth[0] = lo;
            depth[1] = hi;
            polygonSetVerticesStride12(p, projected, count);
            p->depthTriangleCount = static_cast<u32>(triangles);
            return true;
        }

        // the silhouette of a box: its corners in pixels, the edges between a face toward the eye and a face away, a depth triangle per face toward
        // the eye
        bool boxSilhouette(PolygonBuffer *p, float depth[2], const Matrix3x4 &cam, ImpCamera *camera, const Matrix3x4 &boxM)
        {
            ++statistic(kStatBoxSilhouettes);
            depthRangeOfBox(depth, cam, camera, boxM);
            if (belowEqualOrUnordered(depth[0], 0.0))
            {
                if (boxSilhouetteNear(p, depth, cam, camera, boxM))
                    return true;
                ++statistic(kStatBoxNearSilhouettesFailed);
                return false;
            }
            if (!belowEqualOrUnordered(depth[0], 1.0))
                depth[0] = 1.0f;
            if (!belowEqualOrUnordered(depth[1], 1.0))
                depth[1] = 1.0f;
            float M[16];
            boxClipMatrix(M, boxM, cam, camera->projection);
            float c[24];
            boxClipCorners(c, M);
            clipToPixels(c, 8, camera->viewportPixels);
            polygonSetVerticesStride12(p, c, 8);
            float eye[4];
            eyeInBox(eye, boxM, cam);
            const double nw = -static_cast<double>(eye[3]);
            u32 parity = 0, orientation = 0;
            u32 triangles = 0;
            float *const tri = reinterpret_cast<float *>(p->depthTriangles);
            const auto addTriangle = [&](int a, int b, int d) {
                float *const t = tri + 9 * triangles;
                std::memcpy(t, c + 3 * a, 12);
                std::memcpy(t + 3, c + 3 * b, 12);
                std::memcpy(t + 6, c + 3 * d, 12);
                ++triangles;
            };
            if (belowEqualOrUnordered(eye[2], nw))
            {
                addTriangle(0, 1, 3);
                parity ^= 0xf;
                orientation |= 0xc;
            }
            if (!belowOrUnordered(eye[2], eye[3]))
            {
                addTriangle(5, 4, 6);
                parity ^= 0xf0;
                orientation |= 0x30;
            }
            if (!belowOrUnordered(eye[1], eye[3]))
            {
                addTriangle(2, 3, 7);
                parity ^= 0xc44;
                orientation |= 0x440;
            }
            if (belowEqualOrUnordered(eye[1], nw))
            {
                addTriangle(1, 0, 4);
                parity ^= 0x311;
                orientation |= 0x201;
            }
            if (!belowOrUnordered(eye[0], eye[3]))
            {
                addTriangle(3, 1, 5);
                parity ^= 0xa22;
                orientation |= 0x802;
            }
            if (belowEqualOrUnordered(eye[0], nw))
            {
                addTriangle(0, 2, 6);
                parity ^= 0x588;
                orientation |= 0x180;
            }
            p->depthTriangleCount = triangles;
            for (int e = 0; e < 12; ++e)
            {
                const u32 bit = 1u << e;
                if (!(parity & bit))
                    continue;
                i32 a = kEdges[e][0], b = kEdges[e][1];
                if (orientation & bit)
                {
                    a = kEdges[e][1];
                    b = kEdges[e][0];
                }
                polygonAddEdge(p, belowOrUnordered(c[3 * a + 1], c[3 * b + 1]) ? 1 : 0, a, b);
            }
            return true;
        }
    }

    // the depth triangles of a written occluder: for every face of the box that faces away from the eye (the eye on the inner side of
    // its plane, or on it) one triangle of its corners, in pixels with the depth 0 .. 1.  When every corner lies in front of the eye the corners
    // are projected together; else each triangle is clipped by the near plane in the camera's space and its first three
    // points projected, a triangle left with fewer than three points dropped.  The faces go into
    // p->depthTriangles (9 floats each), the count into p->depthTriangleCount.
    void boxBackFaceTriangles(PolygonBuffer *p, const Matrix3x4 &objectToCamera, ImpCamera *camera, const Matrix3x4 &box)
    {
        static const i32 kBackFaces[6][3] = {{0, 2, 6}, {1, 0, 4}, {0, 1, 3}, {3, 1, 5}, {2, 3, 7}, {5, 4, 6}};
        float eye[4];
        eyeInBox(eye, box, objectToCamera);
        const double nw = -static_cast<double>(eye[3]);
        u32 faces = belowOrUnordered(eye[0], nw) ? 0u : 1u;
        if (!belowOrUnordered(eye[1], nw))
            faces |= 2;
        if (!belowOrUnordered(eye[2], nw))
            faces |= 4;
        if (belowEqualOrUnordered(eye[0], eye[3]))
            faces |= 8;
        if (belowEqualOrUnordered(eye[1], eye[3]))
            faces |= 0x10;
        if (belowEqualOrUnordered(eye[2], eye[3]))
            faces |= 0x20;
        float M[16];
        boxClipMatrix(M, box, objectToCamera, camera->projection);
        float corners[24];
        float *const out = reinterpret_cast<float *>(p->depthTriangles);
        u32 count = 0;
        if (boxClipCorners(corners, M))
        {
            clipToPixels(corners, 8, camera->viewportPixels);
            for (int f = 0; f < 6; ++f)
            {
                if (!(faces & (1u << f)))
                    continue;
                float *const t = out + 9 * count++;
                std::memcpy(t, corners + 3 * kBackFaces[f][0], 12);
                std::memcpy(t + 3, corners + 3 * kBackFaces[f][1], 12);
                std::memcpy(t + 6, corners + 3 * kBackFaces[f][2], 12);
            }
            p->depthTriangleCount = count;
            return;
        }
        boxCorners(corners, box, objectToCamera);
        for (int f = 0; f < 6; ++f)
        {
            if (!(faces & (1u << f)))
                continue;
            float triangle[9];
            std::memcpy(triangle, corners + 3 * kBackFaces[f][0], 12);
            std::memcpy(triangle + 3, corners + 3 * kBackFaces[f][1], 12);
            std::memcpy(triangle + 6, corners + 3 * kBackFaces[f][2], 12);
            float clipped[3 * 4];                  // a triangle clipped by one plane keeps at most four points
            if (clipPolygonByPlane(clipped, triangle, camera->planes[1], 3) < 3)
                continue;
            projectToPixels(clipped, clipped, 3, camera->projection, camera->viewportPixels);
            std::memcpy(out + 9 * count++, clipped, 36);
        }
        p->depthTriangleCount = count;
    }

    // box models' slot 2 and the occluders' rectangle: the rectangle of g_view.object's test model box
    bool boxModelScreenRect(ImpModel *, float *rect)
    {
        ++statistic(kStatBoxScreenRects);
        ImpObject *const o = g_view.object;
        ImpCamera *const camera = g_view.camera;
        g_view.flags |= 0x10;
        const Matrix3x4 *const box = modelBox(o->model);
        const Matrix3x4 *const m = objectToCamera(o, camera);
        const bool ok = boxRect(rect, viewDepth(), *m, camera, *box);
        if (ok && (g_debugFlags & 8))
            unimplemented(0x61a0a6ef, "the debug rectangle of a box (the library's debug flags; never set by the client)");
        return ok;
    }

    // Model slot 6: the silhouette of g_view.object's test model box
    bool modelBoxSilhouette(PolygonBuffer *p)
    {
        ImpObject *const o = g_view.object;
        ImpCamera *const camera = g_view.camera;
        g_view.flags |= 0x10;
        const Matrix3x4 *const box = modelBox(o->model);
        const Matrix3x4 *const m = objectToCamera(o, camera);
        return boxSilhouette(p, viewDepth(), *m, camera, *box);
    }
}
