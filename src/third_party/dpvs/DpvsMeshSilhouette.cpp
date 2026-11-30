// dpvs.dll: MeshModel slot 7, the silhouette of a mesh occluder (the polygon a written occluder puts into the
// coverage buffer), with its paths for a mesh that reaches behind the near plane
// DpvsMeshSilhouette.cpp
//
// Slot 7 gets the depth range of the model's box.  Nothing is written when the box lies behind the eye or beyond the far plane.  The
// silhouette edges come from the mesh cache (DpvsModel.cpp) for the eye in the object.  A box wholly in front of the near plane: the
// silhouette's vertices are projected to pixels and its edges go into the two edge lists of the polygon by their direction in y.  A box
// reaching behind it: when the mesh's box touches the region just in front of the near rectangle (always for an orthographic camera)
// the mesh is cut by the near plane -- its front triangles that cross it give their clipped edges on the plane
// and the silhouette edges wholly in front are kept; otherwise each silhouette edge is clipped on its own, a point behind the plane moved onto it.
// Every path ends with the depth triangles of the box's faces turned away from the eye (DpvsSilhouette.cpp).
#include "DpvsOcclusion.h"

#include "DpvsLibrary.h"
#include "DpvsMath.h"
#include "DpvsVisibility.h"

namespace dpvs
{
    namespace
    {
        using X87::Ext;

        // the eye in the object {x, y, z, 1}; an orthographic camera: its direction {x, y, z, 0} (minus the third column of the inverse)
        const float *eyeInModel(float out[4], const Matrix3x4 &objectToCamera)
        {
            if (g_view.orthographic)
            {
                Matrix3x4 inverse;
                inverse3x4(inverse, objectToCamera);
                out[3] = 0.0f;
                out[0] = -inverse.m[2];
                out[2] = -inverse.m[10];
                out[1] = -inverse.m[6];
                return out;
            }
            float e[3];
            const float *const p = eyeInObject(e, objectToCamera);
            out[0] = p[0];
            out[1] = p[1];
            out[2] = p[2];
            out[3] = 1.0f;
            return out;
        }

        // points through a 4x4 to the viewport's pixels {x, y} (the depth is not computed)
        void projectPoints(Vector2f *out, const float *in, i32 n, const Matrix4x4f &matrix, const float viewport[4])
        {
            const X87::Rounder r;
            const Ext hxE = (r.e(viewport[1]) - viewport[0]) * 0.5;
            const float hx = hxE.toFloat();
            const float cx = (hxE + viewport[0]).toFloat();
            const Ext dy = r.e(viewport[3]) - viewport[2];
            const float hy = (dy * -0.5).toFloat();
            const float cy = (dy * 0.5 + viewport[2]).toFloat();
            const float *const m = matrix.m;
            for (i32 k = 0; k < n; ++k)
            {
                const double x = in[3 * k], y = in[3 * k + 1], z = in[3 * k + 2];
                const Ext iw = 1.0 / (((r.e(z) * m[14] + r.e(y) * m[13]) + r.e(x) * m[12]) + m[15]);
                out[k].x = (((((r.e(z) * m[2] + r.e(y) * m[1]) + r.e(x) * m[0]) + m[3]) * iw) * hx + cx).toFloat();
                out[k].y = (((((r.e(z) * m[6] + r.e(y) * m[5]) + r.e(x) * m[4]) + m[7]) * iw) * hy + cy).toFloat();
            }
        }

        // points through a 4x4 into clip space {x, y, z, w}
        void toClipSpace(float *out, const float *in, i32 n, const Matrix4x4f &matrix)
        {
            const X87::Rounder r;
            const float *const m = matrix.m;
            for (i32 k = 0; k < n; ++k, in += 3, out += 4)
            {
                const double x = in[0], y = in[1], z = in[2];
                out[0] = (((r.e(z) * m[2] + r.e(y) * m[1]) + r.e(x) * m[0]) + m[3]).toFloat();
                out[1] = (((r.e(z) * m[6] + r.e(y) * m[5]) + r.e(x) * m[4]) + m[7]).toFloat();
                out[2] = (((r.e(z) * m[10] + r.e(y) * m[9]) + r.e(x) * m[8]) + m[11]).toFloat();
                out[3] = (((r.e(z) * m[14] + r.e(y) * m[13]) + r.e(x) * m[12]) + m[15]).toFloat();
            }
        }

        // clip-space points {x, y, z, w} to the viewport's pixels {x, y}
        void clipToViewport(Vector2f *out, const float *in, i32 n, const float viewport[4])
        {
            const X87::Rounder r;
            const float hx = ((r.e(viewport[1]) - viewport[0]) * 0.5).toFloat();
            const float hy = ((r.e(viewport[3]) - viewport[2]) * -0.5).toFloat();
            const float cx = (r.e(hx) + viewport[0]).toFloat();
            const float cy = (r.e(viewport[2]) - hy).toFloat();
            for (i32 k = 0; k < n; ++k, in += 4)
            {
                const Ext iw = r.e(1.0) / in[3];
                out[k].x = (((iw * in[0]) * hx) + cx).toFloat();
                out[k].y = (((iw * hy) * in[1]) + cy).toFloat();
            }
        }

        // a clip-space triangle (3 x {x, y, z, w}) clipped by the near plane (kept: -(w + z) <= 0); the new points lie on it (z = -w)
        i32 clipTriangleByNearPlane(float *out, const float *triangle)
        {
            const X87::Rounder r;
            float d[3];
            for (int k = 0; k < 3; ++k)
                d[k] = (-(r.e(triangle[4 * k + 3]) + triangle[4 * k + 2])).toFloat();
            i32 count = 0;
            bool outside = !belowEqualOrUnordered(d[0], 0.0);
            for (i32 i = 0; i < 3; ++i)
            {
                const i32 j = i + 1 == 3 ? 0 : i + 1;
                const bool outsideI = outside;
                outside = !belowEqualOrUnordered(d[j], 0.0);
                i32 a, b;                          // a outside, b inside: the point on the edge from a toward b
                if (!outsideI)
                {
                    std::memcpy(out + 4 * count++, triangle + 4 * i, 16);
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
                const float *const va = triangle + 4 * a;
                const float *const vb = triangle + 4 * b;
                float *const o = out + 4 * count++;
                o[0] = ((r.e(vb[0]) - va[0]) * t + va[0]).toFloat();
                o[1] = ((r.e(vb[1]) - va[1]) * t + va[1]).toFloat();
                const Ext w = (r.e(vb[3]) - va[3]) * t + va[3];
                o[3] = w.toFloat();
                o[2] = (-w).toFloat();
            }
            return count;
        }

        // the near rectangle of the camera's frustum as a flat box {x0, y0, near, x1, y1, near} (each axis ordered)
        void nearRectangle(const ImpCamera *camera, float out[6])
        {
            float x0 = camera->adjusted[0];
            float x1 = camera->adjusted[1];
            float y1 = camera->adjusted[2];
            float y0 = camera->adjusted[3];
            if (!belowEqualOrUnordered(x0, x1))
            {
                const float t = x0;
                x0 = x1;
                x1 = t;
            }
            if (!belowEqualOrUnordered(y0, y1))
            {
                const float t = y0;
                y0 = y1;
                y1 = t;
            }
            out[0] = x0;
            out[1] = y0;
            out[2] = camera->adjusted[4];
            out[3] = x1;
            out[4] = y1;
            out[5] = camera->adjusted[4];
        }

        // does the model's box touch the region in front of the near rectangle, as deep as -2 * the model's radius scaled by the matrix's largest
        // axis?  An off-centre frustum is sheared onto the axis first.
        bool nearRegionTouched(ImpModel *model, const Matrix3x4 &objectToCamera, ImpCamera *camera)
        {
            ++statistic(kStatNearRegionTests);
            float box[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
            nearRectangle(camera, box);
            const X87::Rounder r;
            const float *const m = objectToCamera.m;
            const Ext s0 = (r.e(m[0]) * m[0] + r.e(m[4]) * m[4]) + r.e(m[8]) * m[8];
            const float s1 = ((r.e(m[1]) * m[1] + r.e(m[5]) * m[5]) + r.e(m[9]) * m[9]).toFloat();
            const float s2 = ((r.e(m[6]) * m[6] + r.e(m[10]) * m[10]) + r.e(m[2]) * m[2]).toFloat();
            Ext largest = s0;
            if (belowEqualOrUnordered(largest.v, s1))
                largest = r.e(s1);
            if (belowEqualOrUnordered(largest.v, s2))
                largest = r.e(s2);
            box[2] = ((r.sqrt(largest) * model->sphere[3]) * -2.0).toFloat();
            const Ext cx = (r.e(box[3]) + box[0]) * 0.5;
            const float cy = ((r.e(box[1]) + box[4]) * 0.5).toFloat();
            if (equalOrUnordered(cx.v, 0.0) && equalOrUnordered(cy, 0.0))
                return modelBoxTouchesBox(*modelBox(model), objectToCamera, box);
            Matrix3x4 shear;
            shear.m[0] = 1.0f;
            shear.m[1] = 0.0f;
            shear.m[2] = (cx / box[5]).toFloat();
            shear.m[3] = (-cx).toFloat();
            shear.m[4] = 0.0f;
            shear.m[5] = 1.0f;
            shear.m[6] = (r.e(cy) / box[5]).toFloat();
            shear.m[7] = -cy;
            shear.m[8] = 0.0f;
            shear.m[9] = 0.0f;
            shear.m[10] = 1.0f;
            shear.m[11] = 0.0f;
            inverse3x4(shear, shear);
            Matrix3x4 sheared;
            multiply3x4(sheared, objectToCamera, shear);
            return modelBoxTouchesBox(*modelBox(model), sheared, box);
        }

        inline bool markedBit(const u32 *bits, u32 k) { return ((bits[k >> 5] >> (k & 0x1f)) & 1u) != 0; }
        // a clip-space point at or behind the near plane (z <= -w)
        inline bool behindNear(const float *p) { return !belowOrUnordered(-static_cast<double>(p[3]), p[2]); }
        // a clip-space point on the near plane (z == -w, or unordered)
        inline bool onNear(const float *p) { return equalOrUnordered(-static_cast<double>(p[3]), p[2]); }

        // the silhouette of a mesh cut by the near plane: its triangles facing the eye that cross the plane, clipped, give the edges
        // of the clipped polygon that touch the plane; the silhouette edges wholly in front are kept (their points behind the plane projected with w = 1 --
        // left in the vertex list, used by no edge).  The mesh's triangles are left unpacked.
        bool nearCutSilhouette(ImpModel *self, PolygonBuffer *p, const Matrix3x4 &objectToCamera, const MeshSilhouette *silhouette, ImpCamera *camera)
        {
            MeshCacheEntry *const entry = &reinterpret_cast<ImpMeshModel *>(self)->cache;
            meshEnsureDerived(entry);
            const MeshDerived *const d = static_cast<const MeshDerived *>(entry->derived);
            if (!d)
                return false;
            ++statistic(kStatMeshNearSilhouettes);
            MeshGeometry &g = entry->geometry;
            const i32 vertexCount = g.vertexCount;
            const u32 words = (static_cast<u32>(vertexCount) + 0x1f) >> 5;
            u32 *const behind = static_cast<u32 *>(allocate(words * 4));
            const u32 bytes = words * 4;
            std::memset(behind, 0, bytes);
            float eye[4];
            eyeInModel(eye, objectToCamera);
            Matrix4x4f clip;
            projectionTimes(clip, objectToCamera, camera->projection);
            float *const points = static_cast<float *>(g_temporary.push(vertexCount * 16));
            toClipSpace(points, g.vertices, vertexCount, clip);
            for (i32 k = 0; k < vertexCount; ++k)
                if (behindNear(points + 4 * k))
                    behind[static_cast<u32>(k) >> 5] |= 1u << (k & 0x1f);
            const u16 *const trianglePlanes = d->trianglePlanes;
            const float *const planes = d->planes;
            const i32 triangleCount = g.triangleCount;
            if (g.packed)
                g.unpack();
            const i32 *const triangles = static_cast<const i32 *>(g.triangles);
            i32 *const crossing = static_cast<i32 *>(g_temporary.push(triangleCount * 4));
            i32 crossingCount = 0;
            const X87::Rounder r;
            for (i32 t = 0; t < triangleCount; ++t)
            {
                const float *const plane = planes + 4 * trianglePlanes[t];
                const Ext distance = ((r.e(eye[3]) * plane[3] + r.e(eye[2]) * plane[2]) + r.e(eye[1]) * plane[1]) + r.e(eye[0]) * plane[0];
                if (belowOrUnordered(distance.v, 0.0))
                    continue;
                const bool b0 = markedBit(behind, static_cast<u32>(triangles[3 * t]));
                const bool b1 = markedBit(behind, static_cast<u32>(triangles[3 * t + 1]));
                const bool b2 = markedBit(behind, static_cast<u32>(triangles[3 * t + 2]));
                if (!b0 && !b1 && !b2)
                    continue;
                if (b0 && b1 && b2)
                    continue;
                crossing[crossingCount++] = t;
            }
            if (silhouette->vertexCount == 0 && crossingCount == 0)
            {
                g_temporary.pop();
                g_temporary.pop();
                release(behind);
                return false;
            }
            Vector2f *const pixels = static_cast<Vector2f *>(g_temporary.push((silhouette->vertexCount + crossingCount * 4) * 8));
            i32 pixelCount = 0;
            for (i32 k = 0; k < crossingCount; ++k)
            {
                const i32 *const tri = triangles + 3 * crossing[k];
                float triangle[12];
                std::memcpy(triangle, points + 4 * tri[0], 16);
                std::memcpy(triangle + 4, points + 4 * tri[1], 16);
                std::memcpy(triangle + 8, points + 4 * tri[2], 16);
                float clipped[16];                 // a triangle clipped by one plane keeps at most four points
                const i32 n = clipTriangleByNearPlane(clipped, triangle);
                if (n == 0)
                    continue;
                clipToViewport(pixels + pixelCount, clipped, n, camera->viewportPixels);
                for (i32 j = 0; j < n; ++j)
                {
                    const i32 next = j + 1 == n ? 0 : j + 1;
                    if (!onNear(clipped + 4 * j) && !onNear(clipped + 4 * next))
                        continue;
                    const i32 list = belowOrUnordered(pixels[pixelCount + j].y, pixels[pixelCount + next].y) ? 0 : 1;
                    polygonAddEdge(p, list, pixelCount + j, pixelCount + next);
                }
                pixelCount += n;
            }
            if (silhouette->vertexCount != 0)
            {
                toClipSpace(points, silhouette->vertices, silhouette->vertexCount, clip);
                std::memset(behind, 0, bytes);
                for (i32 k = 0; k < silhouette->vertexCount; ++k)
                {
                    float *const q = points + 4 * k;
                    if (behindNear(q))
                    {
                        behind[static_cast<u32>(k) >> 5] |= 1u << (k & 0x1f);
                        q[3] = 1.0f;
                    }
                }
                clipToViewport(pixels + pixelCount, points, silhouette->vertexCount, camera->viewportPixels);
                for (i32 k = 0; k < silhouette->edgeCount; ++k)
                {
                    const i32 a = silhouette->edges[k].a, b = silhouette->edges[k].b;
                    if (markedBit(behind, static_cast<u32>(a)) || markedBit(behind, static_cast<u32>(b)))
                        continue;
                    const i32 list = belowOrUnordered(pixels[a + pixelCount].y, pixels[b + pixelCount].y) ? 0 : 1;
                    polygonAddEdge(p, list, a + pixelCount, b + pixelCount);
                }
            }
            polygonSetVertices(p, pixels, silhouette->vertexCount + pixelCount);
            boxBackFaceTriangles(p, objectToCamera, camera, *modelBox(self));
            g_temporary.pop();
            g_temporary.pop();
            g_temporary.pop();
            release(behind);
            return true;
        }

        // the silhouette of a mesh behind the near plane whose box does not touch the near region: every silhouette edge clipped on its own in clip
        // space (a point behind the plane replaced by {x, y, -near, near}, the crossing point added), projected (a point on the plane at depth 0), and its
        // pieces chained into the edge lists
        void nearEdgesSilhouette(ImpModel *self, PolygonBuffer *p, const Matrix3x4 &objectToCamera, const MeshSilhouette *silhouette, ImpCamera *camera)
        {
            ++statistic(kStatMeshNearSilhouettes);
            Matrix4x4f clip;
            projectionTimes(clip, objectToCamera, camera->projection);
            i32 room = silhouette->vertexCount;
            if (room <= silhouette->edgeCount * 3)
                room = silhouette->edgeCount * 3;
            float *const points = static_cast<float *>(g_temporary.push(room * 2 * 16));
            float *const out = points + room * 4;
            toClipSpace(points, silhouette->vertices, silhouette->vertexCount, clip);
            const X87::Rounder r;
            const float nearZ = camera->adjusted[4];
            const float *const vp = camera->viewportPixels;
            const Ext hxE = (r.e(vp[1]) - vp[0]) * 0.5;
            const float hx = hxE.toFloat();
            const float cx = (hxE + vp[0]).toFloat();
            const Ext dy = r.e(vp[3]) - vp[2];
            const float hy = (dy * -0.5).toFloat();
            const float cy = (dy * 0.5 + vp[2]).toFloat();
            i32 count = 0;
            float *o = out;
            const auto put = [&](const float *v, bool behindPlane) {
                if (behindPlane)
                {
                    o[0] = v[0];
                    o[1] = v[1];
                    o[2] = -nearZ;
                    o[3] = nearZ;
                }
                else
                    std::memcpy(o, v, 16);
                o += 4;
                ++count;
            };
            for (i32 k = 0; k < silhouette->edgeCount; ++k)
            {
                const float *const a = points + 4 * silhouette->edges[k].a;
                const float *const b = points + 4 * silhouette->edges[k].b;
                const float da = (-r.e(a[2]) - a[3]).toFloat();
                const Ext db = -r.e(b[2]) - b[3];
                const i32 start = count;
                put(a, !belowEqualOrUnordered(da, 0.0));
                if (belowOrUnordered((db * da).v, 0.0))
                {
                    const Ext t = r.e(da) / (r.e(da) - db);
                    o[0] = ((r.e(b[0]) - a[0]) * t + a[0]).toFloat();
                    o[1] = ((r.e(b[1]) - a[1]) * t + a[1]).toFloat();
                    const Ext w = (r.e(b[3]) - a[3]) * t + a[3];
                    o[3] = w.toFloat();
                    // z = -w with its lowest mantissa bit flipped (the original's xor 1 on the stored float)
                    const u32 z = asBits((-w).toFloat()) ^ 1u;
                    std::memcpy(&o[2], &z, 4);
                    o += 4;
                    ++count;
                }
                put(b, !belowEqualOrUnordered(db.v, 0.0));
                const Ext negativeNear = -r.e(nearZ);
                for (i32 j = start; j < count; ++j)
                {
                    float *const v = out + 4 * j;
                    const Ext iw = r.e(1.0) / v[3];
                    v[0] = ((iw * v[0]) * hx + cx).toFloat();
                    v[1] = ((iw * v[1]) * hy + cy).toFloat();
                    if (equalOrUnordered(v[2], negativeNear.v))
                        v[2] = 0.0f;
                    else
                        v[2] = (((iw * v[2]) + 1.0) * 0.5).toFloat();
                }
                for (i32 j = start; j < count - 1; ++j)
                {
                    const float *const v = out + 4 * j;
                    polygonAddEdge(p, belowOrUnordered(v[1], v[5]) ? 1 : 0, j, j + 1);
                }
            }
            polygonSetVerticesStride16(p, out, count);
            boxBackFaceTriangles(p, objectToCamera, camera, *modelBox(self));
            g_temporary.pop();
        }
    }

    // MeshModel slot 7: the silhouette of the mesh as an occluder seen by the camera (see the file comment); false when nothing is written
    bool meshOccluderSilhouette(ImpModel *self, PolygonBuffer *p, float *range, const Matrix3x4 &objectToCamera, ImpCamera *camera)
    {
        ++statistic(kStatMeshOccluderSilhouettes);
        depthRangeOfBox(range, objectToCamera, camera, *modelBox(self));
        if (belowEqualOrUnordered(range[1], 0.0))
            return false;
        if (!belowOrUnordered(range[0], 1.0))
            return false;
        const bool nearCut = belowEqualOrUnordered(range[0], 0.0);
        if (belowEqualOrUnordered(range[0], 0.0))
            range[0] = 0.0f;
        if (!belowOrUnordered(range[1], 1.0))
            range[1] = 1.0f;
        MeshCacheEntry *const entry = self ? &reinterpret_cast<ImpMeshModel *>(self)->cache : nullptr;
        MeshCache *const cache = g_meshCache;
        float eye[4];
        MeshSilhouette silhouette;
        meshCacheSilhouette(cache, entry, &silhouette, eyeInModel(eye, objectToCamera));
        if (nearCut)
        {
            if (g_view.orthographic || nearRegionTouched(self, objectToCamera, camera))
                return nearCutSilhouette(self, p, objectToCamera, &silhouette, camera);
            if (silhouette.vertexCount == 0)
                return false;
            nearEdgesSilhouette(self, p, objectToCamera, &silhouette, camera);
            return true;
        }
        if (silhouette.vertexCount == 0)
            return false;
        Matrix4x4f clip;
        projectionTimes(clip, objectToCamera, camera->projection);
        Vector2f *const pixels = static_cast<Vector2f *>(g_temporary.push(silhouette.vertexCount * 8));
        projectPoints(pixels, silhouette.vertices, silhouette.vertexCount, clip, camera->viewportPixels);
        polygonSetVertices(p, pixels, silhouette.vertexCount);
        for (i32 k = 0; k < silhouette.edgeCount; ++k)
        {
            const i32 a = silhouette.edges[k].a, b = silhouette.edges[k].b;
            polygonAddEdge(p, belowOrUnordered(pixels[a].y, pixels[b].y) ? 1 : 0, a, b);
        }
        boxBackFaceTriangles(p, objectToCamera, camera, *modelBox(self));
        g_temporary.pop();
        return true;
    }
}
