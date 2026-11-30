// dpvs.dll: the occlusion test of an object in the visibility query (the occlusion part)
// DpvsOcclusionQuery.cpp
//
// An object visible last frame is first checked at its sample point (a point of its mesh): projected into the camera's viewport
// and tested against the coverage buffer; a visible sample point keeps the object visible without the full test.  Otherwise (and
// once in 16 frames, the library's generator decides) the object's rectangle and silhouette are tested; a visible pixel found there becomes the
// object's next sample point (unprojected through the camera's inverse matrix).  Every object tested also updates its gain
// statistics for the occluder selection.
// A node of a cell's database is hidden when every face of its box that faces the camera is hidden: each face clipped by the view's planes
// (one crossing the near plane makes the node visible), projected, converted to pixels and tested as a polygon.
// A visible pixel found becomes the node's sample point (+0x2c), checked first the next time.  The node's cost (the
// objects' costs summed down the tree) is the benefit a hidden node gives its occluders.
#include "DpvsOcclusion.h"

#include "DpvsDatabase.h"
#include "DpvsVisibility.h"

#include <cmath>

namespace dpvs
{
    namespace
    {
        using X87::Ext;
        inline double divide(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::div24(a, b) : a / b; }

        // once per query frame: the object's gain of the last frame becomes its benefit, the running average of the gain over up to 16 frames
        // the count in ImpObject::flags bits 26 .. 30, the factors 1 / n
        void objectUpdateFrame(ImpObject *o, i32 frame)
        {
            if (objectFrame(o) == frame)
                return;
            if (((o->flags >> 26) & 0x1f) < 0x10)
                o->flags = (((o->flags & 0xfc000000u) + 0x4000000u) ^ o->flags) & 0x7c000000u ^ o->flags;
            const u32 n = (o->flags >> 26) & 0x1f;
            static const u32 kInverse[17] = {0x00000000u, 0x3f800000u, 0x3f000000u, 0x3eaaaaabu, 0x3e800000u, 0x3e4ccccdu, 0x3e2aaaabu, 0x3e124925u, 0x3e000000u,
                                             0x3de38e39u, 0x3dcccccdu, 0x3dba2e8cu, 0x3daaaaabu, 0x3d9d89d9u, 0x3d924925u, 0x3d888889u, 0x3d800000u};
            const X87::Rounder q;
            const double v = q(q(q(static_cast<double>(static_cast<i32>(n) - 1) * objectAverage(o)) + objectGain(o)) * asFloat(kInverse[n & 0x1f]));
            objectAverage(o) = static_cast<float>(v);
            if (belowOrUnordered(v, asFloat(kFloat1em6Bits)))
                objectAverage(o) = 0.0f;
            objectBenefit(o) = objectGain(o);
            objectFrame(o) = frame;
            objectGain(o) = 0.0f;
        }

        // a point by the camera's cell-to-clip matrix, divided by w; false behind the camera
        bool projectPoint(float out[3], const float p[3], const float *m)
        {
            const X87::Rounder r;
            const Ext w = ((r.e(m[14]) * p[2] + r.e(m[12]) * p[0]) + r.e(m[13]) * p[1]) + m[15];
            if (belowEqualOrUnordered(w.v, 0.0))
                return false;
            const Ext iw = 1.0 / w;
            out[0] = ((((r.e(m[2]) * p[2] + r.e(m[1]) * p[1]) + r.e(p[0]) * m[0]) + m[3]) * iw).toFloat();
            out[1] = ((((r.e(m[6]) * p[2] + r.e(m[4]) * p[0]) + r.e(m[5]) * p[1]) + m[7]) * iw).toFloat();
            out[2] = ((((r.e(m[10]) * p[2] + r.e(m[8]) * p[0]) + r.e(m[9]) * p[1]) + m[11]) * iw).toFloat();
            return true;
        }

        // a new sample point of the object
        void objectSetSamplePoint(ImpObject *o, const float p[3])
        {
            o->flags &= ~kObjectNewSamplePoint;
            float *const s = objectSamplePoint(o);
            s[0] = p[0];
            s[1] = p[1];
            s[2] = p[2];
        }

        // true when the projected sample point (clip x, y, z) is visible: inside the view's viewport and not hidden in the coverage buffer
        bool samplePointVisible(CameraQuery *q, const float p[3])
        {
            if (belowEqualOrUnordered(p[2], -1.0))
                return true;
            const X87::Rounder r;
            const float *const vp = q->camera->viewportPixels;
            const float x = static_cast<float>(r(r(r(r(static_cast<double>(p[0]) + 1.0) * 0.5) * r(static_cast<double>(vp[1]) - vp[0])) + vp[0]));
            const float y = static_cast<float>(r(r(r(0.5 - r(static_cast<double>(p[1]) * 0.5)) * r(static_cast<double>(vp[3]) - vp[2])) + vp[2]));
            const float *const v = g_view.viewport;
            if (belowOrUnordered(x, v[0]) || !belowOrUnordered(x, v[1]) || belowOrUnordered(y, v[2]) || !belowOrUnordered(y, v[3]))
                return false;
            g_view.flags |= 0x4000;
            const float point[3] = {x, y, static_cast<float>(r(r(static_cast<double>(p[2]) + 1.0) * 0.5))};
            return !occluderTestPoint(static_cast<OccluderState *>(q->occluders), point);
        }

        // a point in pixels and depth (0 .. 1) to the camera's clip space
        void pixelToClip(const ImpCamera *camera, float p[3])
        {
            const X87::Rounder r;
            const float *const vp = camera->viewportPixels;
            p[0] = static_cast<float>(r(r(r(divide(r, r(static_cast<double>(p[0]) - vp[0]), r(static_cast<double>(vp[1]) - vp[0]))) - 0.5) * 2.0));
            p[1] = static_cast<float>(r(r(r(divide(r, r(static_cast<double>(p[1]) - vp[2]), r(static_cast<double>(vp[3]) - vp[2]))) - 0.5) * -2.0));
            p[2] = static_cast<float>(r(r(static_cast<double>(p[2]) * 2.0) - 1.0));
        }

        float g_projectedSample[3];        // the function-local static, zeroed on its first use
    }

    // the occlusion part: false when g_view.object is hidden
    bool objectOccluded(CameraQuery *q, bool wasVisible)
    {
        ImpObject *const o = g_view.object;
        ImpCamera *const camera = g_view.camera;
        if (wasVisible && (g_random.next() & 0xf) == 0)
            wasVisible = false;
        objectUpdateFrame(o, static_cast<i32>(g_queryFrame.count));
        g_view.flags |= 0x4000;
        if (wasVisible)
        {
            if (o->flags & kObjectNewSamplePoint)
                objectSamplePointUpdate(o);
            if (!projectPoint(g_projectedSample, objectSamplePoint(o), g_view.combined))
                return true;
            if (samplePointVisible(q, g_projectedSample))
            {
                ++statistic(kStatSamplePointsVisible);
                if (g_debugFlags & 0x80)
                    unimplemented(0x61a27123, "the debug drawing of a sample point (the library's debug flags; never set by the client)");
                return true;
            }
            ++statistic(kStatSamplePointsHidden);
            if (g_debugFlags & 0x80)
                unimplemented(0x61a271a1, "the debug drawing of a sample point (the library's debug flags; never set by the client)");
            o->flags |= kObjectNewSamplePoint;
        }
        if (occluderTestObject(static_cast<OccluderState *>(q->occluders)))
            return false;
        if ((g_view.flags & 8) == 8)
        {
            float p[3] = {asFloat(g_view.visiblePoint[0]), asFloat(g_view.visiblePoint[1]), asFloat(g_view.visiblePoint[2])};
            pixelToClip(camera, p);
            const X87::Rounder r;
            const float *const m = camera->inverseCombined.m;
            const Ext w = ((r.e(p[2]) * m[14] + r.e(p[1]) * m[13]) + r.e(p[0]) * m[12]) + m[15];
            const Ext iw = 1.0 / w;
            const float point[3] = {((((r.e(p[2]) * m[2] + r.e(p[1]) * m[1]) + r.e(p[0]) * m[0]) + m[3]) * iw).toFloat(),
                                    ((((r.e(p[2]) * m[6] + r.e(p[1]) * m[5]) + r.e(p[0]) * m[4]) + m[7]) * iw).toFloat(),
                                    ((((r.e(p[2]) * m[10] + r.e(p[1]) * m[9]) + r.e(p[0]) * m[8]) + m[11]) * iw).toFloat()};
            objectSetSamplePoint(o, point);
        }
        return true;
    }

    namespace
    {
        // the cost of a node and everything below it (the objects' cost + 0.3 x their write cost, 30000 per node), recomputed when marked
        float nodeCost(DatabaseNode *n)
        {
            if ((n->flags & (kNodeOwnCostStale | kNodeCostStale)) == 0)
                return n->subtreeCost;
            const X87::Rounder q;
            if (n->flags & kNodeOwnCostStale)
            {
                n->flags &= allBut(kNodeOwnCostStale);
                n->ownCost = 30000.0f;
                for (DatabaseLink *l = n->links; l; l = l->nodeNext)
                {
                    const ImpObject *const o = l->object;
                    n->ownCost = static_cast<float>(q(q(q(static_cast<double>(o->writeCost) * asFloat(kWriteCostWeightBits)) + o->cost) + n->ownCost));
                }
            }
            n->flags &= allBut(kNodeCostStale);
            n->subtreeCost = n->ownCost;
            for (DatabaseNode *child : n->children)
                if (child)
                    n->subtreeCost = static_cast<float>(q(static_cast<double>(nodeCost(child)) + n->subtreeCost));
            return n->subtreeCost;
        }

        // points by a 4x4 matrix, divided by w
        void projectPoints(float *out, const float *in, i32 n, const float *m)
        {
            const X87::Rounder r;
            for (i32 k = 0; k < n; ++k, in += 3, out += 3)
            {
                const double x = in[0], y = in[1], z = in[2];
                const Ext iw = 1.0 / (((r.e(z) * m[14] + r.e(y) * m[13]) + r.e(x) * m[12]) + m[15]);
                out[0] = ((((r.e(z) * m[2] + r.e(y) * m[1]) + r.e(x) * m[0]) + m[3]) * iw).toFloat();
                out[1] = ((((r.e(z) * m[6] + r.e(y) * m[5]) + r.e(x) * m[4]) + m[7]) * iw).toFloat();
                out[2] = ((((r.e(z) * m[10] + r.e(y) * m[9]) + r.e(x) * m[8]) + m[11]) * iw).toFloat();
            }
        }

        // clip-space points to pixels of the viewport, depth to 0 .. 1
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

        // the corners of the faces of a box: bit 1 the maximum x, 2 y, 4 z
        const u8 kFaceCorners[6][4] = {{2, 0, 4, 6}, {3, 7, 5, 1}, {1, 5, 4, 0}, {6, 7, 3, 2}, {2, 3, 1, 0}, {7, 6, 4, 5}};

        // face `face` of the box clipped by the view's planes of `mask` (the highest first; the near plane, bit 1, only checked) and projected
        // the number of points, 0 with *nearPlane when a corner lies behind the near plane
        i32 boxFace(float *out, const float *box, i32 face, u32 mask, u8 *nearPlane)
        {
            *nearPlane = 0;
            float buffers[2][0x60];
            float *source = buffers[1];
            float *target = buffers[0];
            for (int k = 0; k < 4; ++k)
            {
                const u32 c = kFaceCorners[face][k];
                source[3 * k] = (c & 1) ? box[3] : box[0];
                source[3 * k + 1] = (c & 2) ? box[4] : box[1];
                source[3 * k + 2] = (c & 4) ? box[5] : box[2];
            }
            i32 n = 4;
            if (mask != 0)
            {
                i32 bit = 31;
                while ((mask >> bit) == 0)
                    --bit;
                const X87::Rounder r;
                for (; bit >= 0; --bit)
                {
                    if (!(mask & (1u << bit)))
                        continue;
                    const float *const plane = g_view.planes[bit];
                    if (bit == 1)
                    {
                        for (i32 k = 0; k < n; ++k)
                        {
                            const float *const p = source + 3 * k;
                            const Ext d = ((r.e(p[0]) * plane[0] + r.e(p[2]) * plane[2]) + r.e(plane[1]) * p[1]) + plane[3];
                            if (belowOrUnordered(d.v, 0.0))
                            {
                                *nearPlane = 1;
                                return 0;
                            }
                        }
                    }
                    else
                    {
                        n = clipPolygonByPlane(target, source, plane, n);
                        if (n == 0)
                            return 0;
                        float *const t = source;
                        source = target;
                        target = t;
                    }
                }
            }
            projectPoints(out, source, n, g_view.combined);
            return n;
        }

        // true when the node's sample point is visible
        bool nodeSampleVisible(const float p[3])
        {
            const X87::Rounder r;
            const float *const m = g_view.combined;
            const Ext w = ((r.e(m[13]) * p[1] + r.e(m[12]) * p[0]) + r.e(m[14]) * p[2]) + m[15];
            if (belowEqualOrUnordered(w.v, 0.0))
                return false;
            const Ext iw = 1.0 / w;
            const float x = ((((r.e(m[1]) * p[1] + r.e(m[2]) * p[2]) + r.e(m[0]) * p[0]) + m[3]) * iw).toFloat();
            const float y = ((((r.e(m[5]) * p[1] + r.e(m[4]) * p[0]) + r.e(m[6]) * p[2]) + m[7]) * iw).toFloat();
            const float z = ((((r.e(m[9]) * p[1] + r.e(m[8]) * p[0]) + r.e(m[10]) * p[2]) + m[11]) * iw).toFloat();
            if ((asBits(x) & 0x7fffffffu) > 0x3f800000u || (asBits(y) & 0x7fffffffu) > 0x3f800000u || (asBits(z) & 0x7fffffffu) > 0x3f800000u)
                return false;
            if (belowEqualOrUnordered(z, -1.0))
                return true;
            const float clip[3] = {x, y, z};
            return samplePointVisible(g_view.query, clip);
        }

        // a projected polygon to pixels and tested; true when visible (the visible pixel found back in clip space)
        bool facePolygonVisible(CameraQuery *q, float *points, i32 n, float value)
        {
            g_view.flags |= 0x4000;
            clipToPixels(points, n, g_view.viewport);
            const bool visible = !occluderTestPolygon(static_cast<OccluderState *>(q->occluders), points, n, value);
            if ((g_view.flags & 8) == 8)
                pixelToClip(g_view.camera, reinterpret_cast<float *>(&g_view.visiblePoint[0]));
            return visible;
        }
    }

    // the occlusion test of a database node of the walk (1 visible, 0 hidden)
    u8 nodeVisible(DatabaseNode *node, u32 mask)
    {
        CameraQuery *const query = g_view.query;
        if ((g_view.flags & 0x400) != 0x400)
            return 1;
        const float *const box = node->objectsBox ? static_cast<const float *>(node->objectsBox) : node->box;
        bool crossesNear = (mask & 1) != 0;
        if (!crossesNear)
        {
            const X87::Rounder r;
            const Ext cx = (r.e(box[3]) + box[0]) * 0.5;
            const Ext cy = (r.e(box[4]) + box[1]) * 0.5;
            const Ext cz = (r.e(box[5]) + box[2]) * 0.5;
            const float hx = (r.e(box[3]) - cx).toFloat();
            const float hy = (r.e(box[4]) - cy).toFloat();
            const float hz = (r.e(box[5]) - cz).toFloat();
            const float *const P = g_view.planes[1];
            const Ext d = ((cz * P[2] + r.e(P[1]) * cy.v) + r.e(P[0]) * cx.v) + P[3];
            const Ext extent = (r.e(std::fabs(P[2])) * hz + r.e(std::fabs(P[1])) * hy) + r.e(std::fabs(P[0])) * hx;
            crossesNear = belowEqualOrUnordered((d - extent).v, 0.0);
        }
        if (crossesNear)
            mask |= 2;
        mask &= 0xffffff7eu;
        const float *const e = g_view.position;
        u32 faces = 0;
        if (belowOrUnordered(e[0], box[0]))
            faces = 1;
        if (!belowEqualOrUnordered(e[0], box[3]))
            faces |= 2;
        if (belowOrUnordered(e[1], box[1]))
            faces |= 4;
        if (!belowEqualOrUnordered(e[1], box[4]))
            faces |= 8;
        if (belowOrUnordered(e[2], box[2]))
            faces |= 0x10;
        if (!belowEqualOrUnordered(e[2], box[5]))
            faces |= 0x20;
        if (faces == 0)
            return 1;
        bool hadSample = (node->flags & 1) != 0;
        if ((g_random.next() & 0x1f) == 0)
            hadSample = false;
        else if (hadSample && nodeSampleVisible(node->center))
        {
            ++statistic(kStatNodeSamplesVisible);
            return 1;
        }
        ++statistic(kStatNodeFaceTests);
        const float value = nodeCost(node);
        for (i32 face = 0; faces; ++face, faces >>= 1)
        {
            if (!(faces & 1))
                continue;
            float points[0x64];
            u8 nearPlane = 0;
            const i32 n = boxFace(points, box, face, mask, &nearPlane);
            if (nearPlane)
            {
                ++statistic(kStatNodesAtNearPlane);
                if (hadSample)
                    ++statistic(kStatNodeSamplesStale);
                return 1;
            }
            if (n == 0 || !facePolygonVisible(query, points, n, value))
                continue;
            if (hadSample)
                ++statistic(kStatNodeSamplesStale);
            if ((g_view.flags & 8) == 8)
            {
                ++statistic(kStatNodeSamplesMoved);
                const X87::Rounder r;
                const float *const m = g_view.inverseCombined;
                const double f0 = asFloat(g_view.visiblePoint[0]), f1 = asFloat(g_view.visiblePoint[1]), f2 = asFloat(g_view.visiblePoint[2]);
                const Ext iw = 1.0 / (((r.e(f0) * m[12] + r.e(m[13]) * f1) + r.e(m[14]) * f2) + m[15]);
                const float x = ((((r.e(m[0]) * f0 + r.e(m[1]) * f1) + r.e(m[2]) * f2) + m[3]) * iw).toFloat();
                const float y = ((((r.e(m[4]) * f0 + r.e(m[5]) * f1) + r.e(m[6]) * f2) + m[7]) * iw).toFloat();
                const float z = ((((r.e(m[8]) * f0 + r.e(m[9]) * f1) + r.e(m[10]) * f2) + m[11]) * iw).toFloat();
                node->center[1] = y;
                node->center[0] = x;
                node->center[2] = z;
            }
            return 1;
        }
        return 0;
    }
}
