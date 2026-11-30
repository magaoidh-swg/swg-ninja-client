// dpvs.dll: an occluder's silhouette written into the coverage buffer (edges, tiles, the winding scratch
// the 8 x 8 blocks, their depth)
// DpvsCoverageRaster.cpp
//
// coverageWritePolygon writes a polygon buffer: its vertices to 28.4 fixed point (the x87 `fistp` with the rounding toward minus infinity), its edges
// clipped to the view (an edge left of the view leaves a vertical edge on the view's left border) and kept with the tiles they cross
// (an edge crossing a tile that is already full is moved to the left border of the next open tile of the row), then tile by tile: the edges of the
// tile into the winding scratch, the winding counts resolved into the coverage of each column, carried from tile to tile along the row
// (with depth testing the coverage is limited to the tile bits of the camera's view), the coverage of each 8 x 8 block into the block masks and bits
// (a full tile, a tile cleared first, or merged), then the depth of the blocks written and of the tiles that
// became full.
//   The three functions with an MMX path are integer code; both of their paths are implemented and chosen by the CPU
//   flag the library detects (bit 0), because the two paths of one of them do not give the same result (the MMX path ORs the columns before the parity is
//   applied).
#include "DpvsOcclusion.h"

#include "DpvsLibrary.h"
#include "DpvsMath.h"
#include "DpvsReconstruction.h"

#include <cmath>

namespace dpvs
{
    void coverageClearTile(CoverageBuffer *c, const CoverageTile *tile, u32 *masks);
    void coverageClearClipLinks(CoverageBuffer *c);

    // test support (no counterpart in the original): the replay's probe of every polygon written (DpvsReconstruction::setPolygonWriteProbe)
    namespace
    {
        void (*g_polygonWriteProbe)(const DpvsReconstruction::PolygonWrite &write) = nullptr;
    }
    void probePolygon(int kind, const CoverageBuffer *c, const PolygonBuffer *p)
    {
        if (!g_polygonWriteProbe)
            return;
        DpvsReconstruction::PolygonWrite w;
        w.kind = kind;
        w.vertices = reinterpret_cast<const float *>(p->vertices);
        w.vertexCount = p->vertexCount;
        w.edges[0] = reinterpret_cast<const int *>(p->edges[0].data);
        w.edges[1] = reinterpret_cast<const int *>(p->edges[1].data);
        w.edgeCount[0] = p->edgeCount[0];
        w.edgeCount[1] = p->edgeCount[1];
        w.triangles = reinterpret_cast<const float *>(p->depthTriangles);
        w.triangleCount = static_cast<int>(p->depthTriangleCount);
        w.planes = reinterpret_cast<const unsigned *>(&c->planes);
        w.clip = c->clip;
        w.view = reinterpret_cast<const unsigned *>(g_view.combined);
        g_polygonWriteProbe(w);
    }
}

void DpvsReconstruction::setPolygonWriteProbe(void (*probe)(const PolygonWrite &write)) { dpvs::g_polygonWriteProbe = probe; }

namespace dpvs
{

    namespace
    {
        // the x87 division under the precision control (a / b rounded once)
        inline double divide(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::div24(a, b) : a / b; }
        inline i32 floorOf(float f) { return floorOfFloat(&f); }
        inline i32 ceilingOf(float f) { return ceilingOfFloat(&f); }
        inline bool mmx() { return (cpuFlags() & 1) != 0; }
        template <typename T> void releaseWithHeader(T *p)
        {
            if (p)
                release(reinterpret_cast<u8 *>(p) - 0x10);
        }
        template <typename T> T *allocateCounted(u32 count, u32 size)
        {
            u32 *const block = static_cast<u32 *>(allocate(count * size + 0x10));
            block[0] = count;
            return reinterpret_cast<T *>(block + 4);
        }
        inline u32 popcount64(u32 lo, u32 hi)
        {
            u32 a = ((lo >> 1) & 0x55555555u) + (lo & 0x55555555u);
            u32 b = ((hi >> 1) & 0x55555555u) + (hi & 0x55555555u);
            u32 s = ((a >> 2) & 0x33333333u) + ((b >> 2) & 0x33333333u) + (a & 0x33333333u) + (b & 0x33333333u);
            s = ((s >> 4) & 0x0f0f0f0fu) + (s & 0x0f0f0f0fu);
            s = ((s >> 8) + s) & 0x00ff00ffu;
            return ((s >> 16) + s) & 0xffu;
        }
        inline u8 &byteOf(u8 *bits, u32 bit) { return bits[bit >> 3]; }
        inline u8 bitOf(u32 bit) { return static_cast<u8>(1u << (bit & 7)); }
        // a block's coverage from the winding scratch: the bytes `row` of plane 0 of 8 columns (block column k: columns 8k .. 8k + 7)
        inline void blockFromWinding(u32 block, u32 row, u32 &lo, u32 &hi)
        {
            const u8 *const p = reinterpret_cast<const u8 *>(g_winding) + row + block * 0xc0;
            lo = static_cast<u32>(p[0x18]) << 8 | static_cast<u32>(p[0x30]) << 16 | static_cast<u32>(p[0x48]) << 24 | p[0];
            hi = static_cast<u32>(p[0x78]) << 8 | static_cast<u32>(p[0x90]) << 16 | static_cast<u32>(p[0xa8]) << 24 | p[0x60];
        }
        inline u8 rowMaskByte(const CoverageBuffer *c, u32 row) { return reinterpret_cast<const u8 *>(c->rowMask)[row]; }
    }

    // ---- the vertices to fixed point -----------------------------------------------------------------------------------------------------------------------------
    // x * scale.x and y * scale.y rounded toward minus infinity (fistp with the rounding control 01)
    namespace
    {
        inline i32 fistpDown(double v)
        {
            const double f = std::floor(v);
            if (!(f >= -2147483648.0 && f <= 2147483647.0))
                return static_cast<i32>(0x80000000u);   // the integer indefinite
            return static_cast<i32>(f);
        }
        void toFixed(Vector2i *out, const Vector2f *in, const float scale[2], i32 count)
        {
            const X87::Rounder q;
            for (i32 i = 0; i < count; ++i)
            {
                out[i].x = fistpDown(q(static_cast<double>(in[i].x) * scale[0]));
                out[i].y = fistpDown(q(static_cast<double>(in[i].y) * scale[1]));
            }
        }

        // (a << 16) / b in 64 bits
        inline i32 divide16(i32 a, i32 b) { return static_cast<i32>((static_cast<long long>(a) * 65536) / b); }

        void initialiseEdge(CoverageEdge *e)
        {
            e->x0 = e->x1 = e->y0 = e->y1 = e->x = e->step = 0;
            e->flags &= 0xfffffff8u;
        }

        // the step of an edge and its x at the centre of its first pixel row
        void setupEdge(CoverageEdge *e)
        {
            if (e->flags & 1)
                return;
            e->flags |= 1;
            const i32 dy = e->y1 - e->y0;
            const i32 fraction = static_cast<i32>(~static_cast<u32>(e->y0) & 0xf);
            const i32 dx = e->x1 - e->x0;
            const i32 adx = dx < 0 ? -dx : dx;
            const i32 step = adx < 0x8000 ? static_cast<i32>(static_cast<u32>(dx) << 16) / dy : divide16(dx, dy);
            e->step = step;
            e->x = ((step * fraction) >> 4) + static_cast<i32>(static_cast<u32>(e->x0) << 12);
        }

        // an edge kept, with the tiles it crosses
        void addEdge(CoverageBuffer *c, i32 x0, i32 x1, i32 y0, i32 y1, u8 winding)
        {
            const i32 index = c->edgeCount;
            if (static_cast<u32>(index) >= c->edgeCapacity)
            {
                const u32 grown = c->edgeCapacity + static_cast<u32>(index) + 8;
                if (grown != c->edgeCapacity)
                {
                    CoverageEdge *fresh = nullptr;
                    if (grown)
                    {
                        fresh = allocateCounted<CoverageEdge>(grown, static_cast<u32>(sizeof(CoverageEdge)));
                        for (u32 k = 0; k < grown; ++k)
                            initialiseEdge(fresh + k);
                    }
                    if (c->edges)
                    {
                        const u32 keep = c->edgeCapacity < grown ? c->edgeCapacity : grown;
                        for (u32 k = 0; k < keep; ++k)
                            fresh[k] = c->edges[k];
                    }
                    releaseWithHeader(c->edges);
                    c->edges = fresh;
                    c->edgeCapacity = grown;
                }
            }
            CoverageEdge *const e = c->edges + index;
            if (static_cast<u32>(c->edgeCount) >= c->edgeTileCapacity)
            {
                const u32 grown = c->edgeTileCapacity + static_cast<u32>(c->edgeCount) + 8;
                if (grown != c->edgeTileCapacity)
                {
                    u32 *fresh = nullptr;
                    if (grown)
                    {
                        fresh = allocateCounted<u32>(grown, 4);   // the new entries are not initialised
                        if (c->edgeTiles)
                        {
                            const u32 keep = c->edgeTileCapacity < grown ? c->edgeTileCapacity : grown;
                            for (u32 k = 0; k < keep; ++k)
                                fresh[k] = c->edgeTiles[k];
                        }
                    }
                    releaseWithHeader(c->edgeTiles);
                    c->edgeTiles = fresh;
                    c->edgeTileCapacity = grown;
                }
            }
            u8 *const box = reinterpret_cast<u8 *>(c->edgeTiles + c->edgeCount);
            ++c->edgeCount;
            e->y0 = y0;
            e->x0 = x0;
            e->x1 = x1;
            e->y1 = y1;
            e->flags = ((static_cast<u32>(winding) & 1) << 1) | (e->flags & 0xfffffffcu);
            i32 lo, hi;
            if (x0 < x1)
            {
                lo = x0 >> 9;
                hi = x1 >> 9;
            }
            else
            {
                lo = x1 >> 9;
                hi = x0 >> 9;
            }
            const i32 row0 = y0 >> 10;
            const i32 row1 = ((y1 >> 4) - 1) >> 6;
            c->linkEstimate += (row1 - row0 + 1) * (hi - lo + 1);
            box[0] = static_cast<u8>(lo);
            box[1] = static_cast<u8>(hi);
            box[2] = static_cast<u8>(row0);
            box[3] = static_cast<u8>(row1);
        }

        // an edge (28.4) clipped to the view: what lies left of the view becomes a vertical edge on its left border, what lies right of it is dropped
        void addClippedEdge(CoverageBuffer *c, i32 x1, i32 y1, i32 x2, i32 y2, u8 winding)
        {
            const X87::Rounder q;
            const i32 *const v = c->view16;
            const auto codeX = [&](i32 x) -> u32 { return x < v[0] ? 1u : (x < v[1] ? 0u : 2u); };
            const auto codeY = [&](i32 y) -> u32 { return y < v[2] ? 4u : (y < v[3] ? 0u : 8u); };
            i32 spanA = 0, spanB = 0;      // the left border's y range
            const u32 code1 = codeX(x1) | codeY(y1);
            const u32 code2 = codeX(x2) | codeY(y2);
            const u32 both = code2 & code1;
            u32 either = code2 ^ code1;
            if (both & 0xe)
                return;
            if (both & 1)
            {
                spanA = y1;
                spanB = y2;
                y1 = y2;
            }
            else if (either != 0)
            {
                ++statistic(kStatEdgesClipped);
                if (either & 0xc)
                {
                    const float slope = static_cast<float>(divide(q, static_cast<double>(x2 - x1), static_cast<double>(y2 - y1)));
                    if (either & 4)
                    {
                        if (code1 & 4)
                        {
                            x1 += floorOf(static_cast<float>(q(static_cast<double>(v[2] - y1) * slope)));
                            y1 = v[2];
                        }
                        if (code2 & 4)
                        {
                            x2 += floorOf(static_cast<float>(q(static_cast<double>(v[2] - y2) * slope)));
                            y2 = v[2];
                        }
                    }
                    if (either & 8)
                    {
                        if (code1 & 8)
                        {
                            x1 += floorOf(static_cast<float>(q(static_cast<double>(v[3] - y1) * slope)));
                            y1 = v[3];
                        }
                        if (code2 & 8)
                        {
                            x2 += floorOf(static_cast<float>(q(static_cast<double>(v[3] - y2) * slope)));
                            y2 = v[3];
                        }
                    }
                }
                const u32 c1 = codeX(x1);
                const u32 c2 = codeX(x2);
                u32 xr = c2 ^ c1;
                if ((c2 & c1) & 2)
                    return;
                if ((c2 & c1) & 1)
                {
                    spanA = y1;
                    y1 = y2;
                    xr = 0;
                    spanB = y2;
                }
                if (xr & 3)
                {
                    const float slope = static_cast<float>(divide(q, static_cast<double>(y2 - y1), static_cast<double>(x2 - x1)));
                    const auto clampY = [&](i32 y) { return y < v[2] ? v[2] : (y > v[3] ? v[3] : y); };
                    if (xr & 1)
                    {
                        i32 a = 0, b = 0;
                        if (c1 & 1)
                        {
                            a = y1;
                            y1 = clampY(y1 + floorOf(static_cast<float>(q(q(static_cast<double>(v[0] - x1) * slope) + 0.5))));
                            x1 = v[0];
                            b = y1;
                        }
                        if (c2 & 1)
                        {
                            a = y2;
                            y2 = clampY(y2 + floorOf(static_cast<float>(q(q(static_cast<double>(v[0] - x2) * slope) + 0.5))));
                            x2 = v[0];
                            b = y2;
                        }
                        spanA = a;
                        spanB = b;
                    }
                    if (xr & 2)
                    {
                        if (c1 & 2)
                        {
                            y1 = clampY(y1 + floorOf(static_cast<float>(q(q(static_cast<double>(v[1] - x1) * slope) + 0.5))));
                            x1 = v[1];
                        }
                        if (c2 & 2)
                        {
                            y2 = clampY(y2 + floorOf(static_cast<float>(q(q(static_cast<double>(v[1] - x2) * slope) + 0.5))));
                            x2 = v[1];
                        }
                    }
                }
            }
            if (spanA > spanB)
            {
                const i32 t = spanA;
                spanA = spanB;
                spanB = t;
            }
            if (y1 > y2)
            {
                i32 t = x1;
                x1 = x2;
                x2 = t;
                t = y1;
                y1 = y2;
                y2 = t;
            }
            i32 top = spanA >> 4;
            i32 bottom = spanB >> 4;
            if (top < bottom)
            {
                if (top < c->clip[2])
                    top = c->clip[2];
                if (bottom > c->clip[3])
                    bottom = c->clip[3];
                if (top < bottom)
                    addEdge(c, v[0], v[0], top << 4, bottom << 4, winding);
            }
            if ((y1 & ~0xf) < (y2 & ~0xf))
                addEdge(c, x1, x2, y1, y2, winding);
        }

        // the links array exactly `capacity` long (the old links kept)
        void reserveLinks(CoverageBuffer *c, i32 capacity)
        {
            if (c->linkCapacity == capacity)
                return;
            u32 *fresh = nullptr;
            if (capacity > 0)
            {
                fresh = allocateCounted<u32>(static_cast<u32>(capacity), 4);
                for (i32 k = 0; k < capacity; ++k)
                    fresh[k] = 0;
                if (c->links && c->linkCapacity > 0)
                {
                    const i32 keep = capacity < c->linkCapacity ? capacity : c->linkCapacity;
                    for (i32 k = 0; k < keep; ++k)
                        fresh[k] = c->links[k];
                }
            }
            releaseWithHeader(c->links);
            c->links = fresh;
            c->linkCapacity = capacity;
        }

        inline void linkEdge(CoverageBuffer *c, CoverageTile *tile, u32 edge)
        {
            u32 &slot = c->links[c->linkCount];
            slot = (slot & 0xffffu) | (edge << 16);
            const i32 index = c->linkCount++;
            u32 &link = c->links[index];
            link = (link & 0xffff0000u) ^ tile->links;
            tile->links = static_cast<u16>(index);
        }

        // every edge linked to the tiles it crosses; in a full tile (mode 1) the part of the edge inside it moves to the left border of the next
        // open tile of the row
        void linkEdges(CoverageBuffer *c)
        {
            const X87::Rounder q;
            CoverageTile *const tiles = c->tiles;
            const i32 count = c->edgeCount;
            const i32 stride = c->tx1;
            const bool notMode1 = c->mode != 1;
            const i32 clipEnd = c->clipTiles[1];
            c->linkCount = 0;
            if (c->linkCapacity < c->linkEstimate + count)
                reserveLinks(c, c->linkEstimate + count + 0x20);
            for (i32 e = 0; e < count; ++e)
            {
                const u8 *const box = reinterpret_cast<const u8 *>(c->edgeTiles + e);
                const i32 c0 = box[0], c1 = box[1], r0 = box[2], r1 = box[3];
                for (i32 r = r0; r <= r1; ++r)
                {
                    CoverageTile *tile = tiles + (r * stride + c0);
                    for (i32 col = c0; col <= c1; ++col, ++tile)
                    {
                        if (!notMode1 && tile->fullBlocks == 0x20)
                        {
                            if (tile->nextOpen == -1)
                                continue;
                            CoverageTile *const next = tiles + tile->nextOpen;
                            if (static_cast<i32>(next->column) >= clipEnd)
                                continue;
                            CoverageEdge *const E = c->edges + e;
                            i32 ys = E->y0 >> 4;
                            i32 ye = (E->y1 >> 4) - 1;
                            if (!(E->flags & 1))
                                setupEdge(E);
                            const i32 step = E->step;
                            i32 x = E->x;
                            const u32 wind = (E->flags >> 1) & 1;
                            const i32 rowPixel = r << 6;
                            if (ys < rowPixel)
                            {
                                x += (rowPixel - ys) * step;
                                ys = rowPixel;
                            }
                            if (ye > rowPixel + 0x3f)
                                ye = rowPixel + 0x3f;
                            ye -= rowPixel;
                            ys -= rowPixel;
                            x -= static_cast<i32>(static_cast<u32>(col << 5) << 16);
                            const i32 xa = x >> 16;
                            const i32 xb = ((ye - ys) * step + x) >> 16;
                            const i32 lo = xa <= xb ? xa : xb;
                            const i32 hi = xa <= xb ? xb : xa;
                            if (!(lo < 0x20) || !(hi >= 0))
                                continue;
                            i32 yStart = ys, yEnd = ye;
                            if (xa < 0)
                                yStart = ys + ceilingOf(static_cast<float>(divide(q, static_cast<double>(-x), static_cast<double>(step))));
                            else if (xb < 0)
                                yEnd = floorOf(static_cast<float>(divide(q, static_cast<double>(-x), static_cast<double>(step)))) + ys;
                            if (xa >= 0x20)
                                yStart = ceilingOf(static_cast<float>(divide(q, static_cast<double>(0x1fffff - x), static_cast<double>(step)))) + ys;
                            else if (xb >= 0x20)
                                yEnd = floorOf(static_cast<float>(divide(q, static_cast<double>(0x1fffff - x), static_cast<double>(step)))) + ys;
                            if (yStart > yEnd)
                                continue;
                            const i32 index = c->edgeCount;
                            if (static_cast<u32>(index) >= c->edgeCapacity)
                            {
                                const u32 grown = c->edgeCapacity + static_cast<u32>(index) + 8;
                                if (grown != c->edgeCapacity)
                                {
                                    CoverageEdge *fresh = nullptr;
                                    if (grown)
                                    {
                                        fresh = allocateCounted<CoverageEdge>(grown, static_cast<u32>(sizeof(CoverageEdge)));
                                        for (u32 k = 0; k < grown; ++k)
                                            initialiseEdge(fresh + k);
                                        if (c->edges)
                                        {
                                            const u32 keep = c->edgeCapacity < grown ? c->edgeCapacity : grown;
                                            for (u32 k = 0; k < keep; ++k)
                                                fresh[k] = c->edges[k];
                                        }
                                    }
                                    releaseWithHeader(c->edges);
                                    c->edges = fresh;
                                    c->edgeCapacity = grown;
                                }
                            }
                            CoverageEdge *const N = c->edges + index;
                            const i32 border = static_cast<i32>(next->column) << 9;
                            N->x0 = border;
                            N->x1 = border;
                            N->y0 = (rowPixel + yStart) << 4;
                            N->y1 = (rowPixel + yEnd + 1) << 4;
                            N->flags = (N->flags & 0xfffffffcu) | (wind << 1);
                            ++c->edgeCount;
                            linkEdge(c, next, static_cast<u32>(index));
                        }
                        else
                            linkEdge(c, tile, static_cast<u32>(e));
                    }
                }
            }
        }
    }

    // the polygon's vertices to fixed point, its edges clipped and linked to the tiles; false when nothing is to be written
    bool coverageSetupEdges(CoverageBuffer *c, PolygonBuffer *p, bool clip)
    {
        if (p->edgeCount[0] == 0 || p->edgeCount[1] == 0 || static_cast<i32>(static_cast<u32>(p->edgeCount[1] + p->edgeCount[0]) << 1) > 0xffff)
        {
            c->clipValid = 0;
            return false;
        }
        const X87::Rounder q;
        const float scale[2] = {static_cast<float>(q(static_cast<double>(c->scaleX) * 16.0)), static_cast<float>(q(static_cast<double>(c->scaleY) * 16.0))};
        toFixed(p->fixed, p->vertices, scale, p->vertexCount);
        const Vector2i *const f = p->fixed;
        if (clip)
        {
            i32 minX = 0x7fffffff, maxX = static_cast<i32>(0x80000000u), minY = 0x7fffffff, maxY = static_cast<i32>(0x80000000u);
            for (int list = 0; list < 2; ++list)
            {
                const EdgeIndex *e = p->edges[list].data;
                for (i32 k = p->edgeCount[list]; k > 0; --k, ++e)
                {
                    const Vector2i &a = f[e->a];
                    const Vector2i &b = f[e->b];
                    if (a.x < minX)
                        minX = a.x;
                    if (a.x > maxX)
                        maxX = a.x;
                    if (a.y < minY)
                        minY = a.y;
                    if (a.y > maxY)
                        maxY = a.y;
                    if (b.x < minX)
                        minX = b.x;
                    if (b.x > maxX)
                        maxX = b.x;
                    if (b.y < minY)
                        minY = b.y;
                    if (b.y > maxY)
                        maxY = b.y;
                }
            }
            const i32 rect[4] = {minX >> 4, (maxX >> 4) + 1, minY >> 4, (maxY >> 4) + 1};
            if (!coverageSetClip(c, rect))
                return false;
        }
        c->linkEstimate = 0;
        c->edgeCount = 0;
        c->clean = 0;
        for (int list = 0; list < 2; ++list)
        {
            const i32 n = p->edgeCount[list];
            statistic(kStatWrittenEdges) += static_cast<u32>(n);
            if (n == 0)
                return false;
            const EdgeIndex *e = p->edges[list].data;
            for (i32 k = n; k > 0; --k, ++e)
            {
                const Vector2i &a = f[e->a];
                const Vector2i &b = f[e->b];
                addClippedEdge(c, a.x, a.y, b.x, b.y, list != 0 ? 1 : 0);
            }
        }
        if (c->linkEstimate + c->edgeCount > 0xffff)
            return false;
        coverageClearClipLinks(c);
        linkEdges(c);
        return true;
    }

    namespace
    {
        // the edges linked to a tile scan converted into the winding scratch (mode 1: a 3-bit count per pixel, +1 / -1 by the edge's winding
        // otherwise the parity), the tile's links emptied; the columns touched in from / to; false when no edge touched the tile
        bool scanTile(CoverageBuffer *c, CoverageTile *tile, i32 *from, i32 *to)
        {
            i32 link = static_cast<i16>(tile->links);
            if (link == -1)
                return false;
            CoverageEdge *const edges = c->edges;
            const i32 mode = c->mode;
            const i32 rowPixel = static_cast<i32>(tile->row) << 6;
            const i32 columnX = static_cast<i32>(static_cast<u32>(static_cast<u32>(tile->column) << 5) << 16);
            i32 lo = 0x7fffffff;
            i32 hi = static_cast<i32>(0x80000000u);
            u32 *const w = reinterpret_cast<u32 *>(g_winding);
            do
            {
                CoverageEdge *const e = edges + (static_cast<i32>(c->links[link]) >> 16);
                if (!(e->flags & 1))
                    setupEdge(e);
                c->budget += 400;
                const i32 budget = c->budget;
                i32 x = e->x;
                i32 y = e->y0 >> 4;
                const i32 step = e->step;
                i32 last = (e->y1 >> 4) - 1;
                if (y < rowPixel)
                {
                    x += (rowPixel - y) * step;
                    y = rowPixel;
                }
                if (last > rowPixel + 0x3f)
                    last = rowPixel + 0x3f;
                last -= rowPixel;
                y -= rowPixel;
                x -= columnX;
                i32 xa = x >> 16;
                i32 xb = ((last - y) * step + x) >> 16;
                if (xa > xb)
                {
                    const i32 t = xa;
                    xa = xb;
                    xb = t;
                }
                if (xa < 0x20 && xb >= 0)
                {
                    if (xa < lo)
                        lo = xa;
                    if (xb > hi)
                        hi = xb;
                    if (mode == 1)
                    {
                        c->budget = budget + (last - y) * 65;
                        if (e->flags & 2)
                        {
                            for (; y <= last; ++y)
                            {
                                const u32 k = static_cast<u32>(x >> 16);
                                x += step;
                                if (k < 0x20)
                                {
                                    u32 *const p = w + (k * 6 + (static_cast<u32>(y) >> 5));
                                    const u32 bit = 1u << (y & 0x1f);
                                    const u32 carry = p[0] & bit;
                                    p[0] ^= bit;
                                    if (carry)
                                    {
                                        const u32 p1 = p[2];
                                        p[2] = p1 ^ carry;
                                        p[4] ^= p1 & carry;
                                    }
                                }
                            }
                        }
                        else
                        {
                            for (; y <= last; ++y)
                            {
                                const u32 k = static_cast<u32>(x >> 16);
                                x += step;
                                if (k < 0x20)
                                {
                                    u32 *const p = w + (k * 6 + (static_cast<u32>(y) >> 5));
                                    const u32 bit = 1u << (y & 0x1f);
                                    const u32 p0 = p[0], p1 = p[2];
                                    const u32 borrow0 = ~p0 & bit;
                                    const u32 borrow1 = ~p1 & borrow0;
                                    p[2] = p1 ^ borrow0;
                                    p[4] ^= borrow1;
                                    p[0] = p0 ^ bit;
                                }
                            }
                        }
                    }
                    else
                    {
                        do
                        {
                            const u32 k = static_cast<u32>(x >> 16);
                            if (k < 0x20)
                                w[k * 6 + (static_cast<u32>(y) >> 5)] ^= 1u << (y & 0x1f);
                            x += step;
                            ++y;
                        } while (y <= last);
                    }
                }
                link = static_cast<i16>(static_cast<u16>(c->links[link] & 0xffffu));
            } while (link != -1);
            tile->links = 0xffff;
            if (lo > hi)
                return false;
            *from = lo < 0 ? 0 : lo;
            *to = hi >= 0x20 ? 0x1f : hi;
            return true;
        }

        // plane 0 of the columns [from, to) set to {lo, hi} (the MMX path stores the same qwords)
        void fillColumns(i32 from, i32 to, u32 lo, u32 hi)
        {
            for (i32 k = from; k < to; ++k)
            {
                g_winding[k].plane[0][0] = lo;
                g_winding[k].plane[0][1] = hi;
            }
        }

        // mode 1: the winding counts of the columns from .. to accumulated left to right into `planes` (the count of the row so far), each column's
        // plane 0 replaced by "count not 0"; the columns left of `from` get the coverage carried from the previous tile, those right of `to` the new carry
        void resolveWinding(TileSpan *s, u32 outOr[2], u32 planes[6], u32 carry[2], i32 *start, i32 *end, i32 width)
        {
            s->mode = 1;
            if (carry[0] == 0 && carry[1] == 0)
                *start = s->from >> 3;
            else
            {
                *start = 0;
                fillColumns(0, s->from, carry[0], carry[1]);
            }
            const i32 after = s->to + 1;
            if (mmx())
            {
                u32 s0[2] = {planes[0], planes[1]}, s1[2] = {planes[2], planes[3]}, s2[2] = {planes[4], planes[5]};
                u32 run[2] = {carry[0], carry[1]};
                u32 last[2] = {carry[0], carry[1]};
                for (i32 k = s->from; k < after; ++k)
                {
                    WindingColumn &col = g_winding[k];
                    for (int h = 0; h < 2; ++h)
                    {
                        const u32 d0 = col.plane[0][h], d1 = col.plane[1][h], d2 = col.plane[2][h];
                        const u32 c0 = s0[h] & d0;
                        const u32 c1 = ((d1 | c0) & s1[h]) | (d1 & c0);
                        s0[h] ^= d0;
                        s1[h] ^= d1 ^ c0;
                        s2[h] ^= d2 ^ c1;
                        last[h] = s0[h] | s1[h] | s2[h];
                        run[h] |= last[h];
                        col.plane[0][h] = last[h];
                        col.plane[1][h] = 0;
                        col.plane[2][h] = 0;
                    }
                }
                planes[0] = s0[0];
                planes[1] = s0[1];
                planes[2] = s1[0];
                planes[3] = s1[1];
                planes[4] = s2[0];
                planes[5] = s2[1];
                carry[0] = last[0];
                carry[1] = last[1];
                outOr[0] = run[0];
                outOr[1] = run[1];
            }
            else
            {
                u32 run[2] = {carry[0], carry[1]};
                for (i32 k = s->from; k < after; ++k)
                {
                    WindingColumn &col = g_winding[k];
                    for (int h = 0; h < 2; ++h)
                    {
                        const u32 d0 = col.plane[0][h], d1 = col.plane[1][h], d2 = col.plane[2][h];
                        const u32 c0 = d0 & planes[h];
                        const u32 c1 = ((d1 | c0) & planes[2 + h]) | (d1 & c0);
                        planes[h] ^= d0;
                        planes[2 + h] ^= c0 ^ d1;
                        planes[4 + h] ^= c1 ^ d2;
                        const u32 cov = planes[h] | planes[2 + h] | planes[4 + h];
                        col.plane[0][h] = cov;
                        run[h] |= cov;
                        col.plane[1][h] = 0;
                        col.plane[2][h] = 0;
                    }
                }
                const u32 lo = planes[0] | planes[2] | planes[4];
                const u32 hi = planes[1] | planes[3] | planes[5];
                carry[0] = lo;
                carry[1] = hi;
                outOr[0] = lo | run[0];
                outOr[1] = hi | run[1];
            }
            if (carry[0] == 0 && carry[1] == 0)
            {
                if (width < 0x20)
                    *end = (width + 7) >> 3;
                else
                    *end = (s->to >> 3) + 1;
                return;
            }
            const i32 w = width < 0x20 ? width : 0x20;
            *end = (w + 7) >> 3;
            fillColumns(after, w, carry[0], carry[1]);
        }

        // parity: the columns from .. to xor-ed left to right into `state`
        void resolveParity(TileSpan *s, u32 outOr[2], u32 state[2], i32 *start, i32 *end, i32 width)
        {
            if (state[0] == 0 && state[1] == 0)
                *start = s->from >> 3;
            else
            {
                *start = 0;
                fillColumns(0, s->from, state[0], state[1]);
            }
            const i32 after = s->to + 1;
            if (mmx())
            {
                u32 v[2] = {state[0], state[1]};
                u32 run[2] = {state[0], state[1]};
                for (i32 k = s->from; k < after; ++k)
                    for (int h = 0; h < 2; ++h)
                    {
                        const u32 raw = g_winding[k].plane[0][h];
                        v[h] ^= raw;
                        g_winding[k].plane[0][h] = v[h];
                        run[h] |= raw;
                    }
                state[0] = v[0];
                state[1] = v[1];
                outOr[0] = run[0];
                outOr[1] = run[1];
            }
            else
            {
                u32 v[2] = {state[0], state[1]};
                u32 run[2] = {state[0], state[1]};
                for (i32 k = s->from; k < after; ++k)
                    for (int h = 0; h < 2; ++h)
                    {
                        v[h] ^= g_winding[k].plane[0][h];
                        run[h] |= v[h];
                        g_winding[k].plane[0][h] = v[h];
                    }
                outOr[0] = run[0];
                outOr[1] = run[1];
                state[0] = v[0];
                state[1] = v[1];
            }
            if (state[0] == 0 && state[1] == 0)
            {
                if (width < 0x20)
                    *end = (width + 7) >> 3;
                else
                    *end = (s->to >> 3) + 1;
                return;
            }
            const i32 w = width < 0x20 ? width : 0x20;
            *end = (w + 7) >> 3;
            fillColumns(after, w, state[0], state[1]);
        }

        // the block bit index of block column `column` in tile (tileColumn, tileRow): (tileRow * 8) * bx1 + tileColumn * 4
        inline u32 blockBit(const CoverageBuffer *c, i32 tileColumn, i32 tileRow)
        {
            return static_cast<u32>(tileRow) * 8u * static_cast<u32>(c->bx1) + static_cast<u32>(tileColumn) * 4u;
        }

        // a tile covered as a whole: its blocks of the rows written that are not full yet become full
        void writeFullTile(CoverageBuffer *c, i32 column, i32 row, i32 blocks)
        {
            u32 bit = blockBit(c, column, row);
            ++statistic(kStatCoverageTiles);
            for (i32 r = 0; r < 8; ++r)
            {
                if (rowMaskByte(c, static_cast<u32>(r)) != 0)
                    for (i32 k = 0; k < blocks; ++k)
                    {
                        const u32 b = bit + static_cast<u32>(k);
                        if ((byteOf(c->full, b) & bitOf(b)) == 0)
                        {
                            byteOf(c->full, b) |= bitOf(b);
                            byteOf(c->written, b) |= bitOf(b);
                            c->blockList[c->occluderBlocks++] = static_cast<u32>(k + column * 4) | (static_cast<u32>(row * 8 + r) << 16) | 0x8000u;
                            ++c->occluderFullBlocks;
                        }
                    }
                bit += static_cast<u32>(c->bx1);
            }
        }

        inline u32 *blockMasks(CoverageBuffer *c, i32 column, i32 row)
        {
            return c->masks + (c->tileBlockStep * column + c->tileRowStep * row) * 2;
        }

        // the blocks of a tile written fresh (the tile was cleared first)
        void writeTileFresh(CoverageBuffer *c, i32 column, i32 row, i32 start, i32 end)
        {
            u32 *rowMasks = blockMasks(c, column, row);
            u32 bit = blockBit(c, column, row);
            ++statistic(kStatCoverageTiles);
            u32 key = static_cast<u32>(row) << 19;
            for (u32 r = 0; r < 8; ++r)
            {
                if (rowMaskByte(c, r) != 0 && start < end)
                    for (i32 k = start; k < end; ++k)
                    {
                        const u32 b = bit + static_cast<u32>(k);
                        u32 lo, hi;
                        if (!c->span->full)
                            blockFromWinding(static_cast<u32>(k), r, lo, hi);
                        else
                            lo = hi = 0xffffffffu;
                        if (lo == 0 && hi == 0)
                            continue;
                        const u32 x = static_cast<u32>(k + column * 4);
                        if ((lo & hi) == 0xffffffffu)
                        {
                            byteOf(c->full, b) |= bitOf(b);
                            byteOf(c->written, b) |= bitOf(b);
                            ++c->occluderFullBlocks;
                            c->blockList[c->occluderBlocks++] = key | x | 0x8000u;
                        }
                        else
                        {
                            if (static_cast<i32>(popcount64(lo, hi)) >= c->threshold)
                                byteOf(c->written, b) |= bitOf(b);
                            byteOf(c->partial, b) |= bitOf(b);
                            u32 *const m = rowMasks + k * 2;
                            m[0] = lo;
                            m[1] = hi;
                            c->blockList[c->occluderBlocks++] = key | x;
                        }
                    }
                bit += static_cast<u32>(c->bx1);
                rowMasks = reinterpret_cast<u32 *>(reinterpret_cast<u8 *>(rowMasks) + (static_cast<u32>(c->rx1) & 0x1ffffff8u));
                key += 0x10000;
            }
        }

        // the blocks of a tile merged with what they hold
        void writeTileMerged(CoverageBuffer *c, i32 column, i32 row, i32 start, i32 end)
        {
            u32 *rowMasks = blockMasks(c, column, row);
            u32 bit = blockBit(c, column, row);
            ++statistic(kStatCoverageTiles);
            u32 key = static_cast<u32>(row) << 19;
            for (u32 r = 0; r < 8; ++r)
            {
                if (rowMaskByte(c, r) != 0 && start < end)
                    for (i32 k = start; k < end; ++k)
                    {
                        const u32 b = bit + static_cast<u32>(k);
                        u8 &fullByte = byteOf(c->full, b);
                        if (fullByte & bitOf(b))
                            continue;
                        u32 lo, hi;
                        if (!c->span->full)
                            blockFromWinding(static_cast<u32>(k), r, lo, hi);
                        else
                            lo = hi = 0xffffffffu;
                        const u32 x = static_cast<u32>(k + column * 4);
                        u32 *const m = rowMasks + k * 2;
                        if ((hi & lo) == 0xffffffffu)
                        {
                            fullByte |= bitOf(b);
                            byteOf(c->written, b) |= bitOf(b);
                            c->blockList[c->occluderBlocks++] = key | x | 0x8000u;
                            ++c->occluderFullBlocks;
                        }
                        else if ((~m[0] & lo) != 0 || (~m[1] & hi) != 0)
                        {
                            m[0] |= lo;
                            m[1] |= hi;
                            const u32 mlo = m[0], mhi = m[1];
                            if ((mlo & mhi) == 0xffffffffu)
                            {
                                fullByte |= bitOf(b);
                                byteOf(c->written, b) |= bitOf(b);
                                c->blockList[c->occluderBlocks++] = key | x | 0x8000u;
                                ++c->occluderFullBlocks;
                            }
                            else
                            {
                                if (static_cast<i32>(popcount64(mlo, mhi)) >= c->threshold)
                                    byteOf(c->written, b) |= bitOf(b);
                                byteOf(c->partial, b) |= bitOf(b);
                                c->blockList[c->occluderBlocks++] = key | x;
                            }
                        }
                    }
                bit += static_cast<u32>(c->bx1);
                rowMasks = reinterpret_cast<u32 *>(reinterpret_cast<u8 *>(rowMasks) + (static_cast<u32>(c->rx1) & 0x1ffffff8u));
                key += 0x10000;
            }
        }

        // the depth of the planes at the blocks {row << 16 | column}: the farthest (mode 0) or the nearest (mode 1), clamped
        void evaluatePlanes(const DepthPlanes *p, float *out, const u32 *keys, i32 n)
        {
            if (p->count == 0)
            {
                for (i32 k = 0; k < n; ++k)
                    out[k] = p->low;
                return;
            }
            const X87::Rounder q;
            for (i32 k = 0; k < n; ++k)
            {
                const float fy = static_cast<float>(static_cast<i32>(keys[k] >> 16));
                const float fx = static_cast<float>(static_cast<i32>(keys[k] & 0x7fff));
                double v = p->mode == 0 ? p->low : p->high;
                for (i32 i = 0; i < p->count; ++i)
                {
                    const double t1 = q(q(static_cast<double>(fx) - p->x0[i]) * p->b[i]);
                    const double t2 = q(q(static_cast<double>(fy) - p->y0[i]) * p->c[i]);
                    const float d = static_cast<float>(q(q(t1 + t2) + p->a[i]));
                    if (p->mode == 0)
                    {
                        if (belowEqualOrUnordered(v, d))
                            v = d;
                    }
                    else if (!belowOrUnordered(v, d))
                        v = d;
                }
                if (p->mode == 0)
                {
                    if (!belowOrUnordered(v, p->high))
                        v = p->high;
                }
                else if (belowEqualOrUnordered(v, p->low))
                    v = p->low;
                out[k] = static_cast<float>(v);
            }
        }

        // the depth of the blocks written by the occluder (the farthest kept), the hierarchy marked over their box
        void finishDepth(CoverageBuffer *c)
        {
            if (c->occluderBlocks == 0)
                return;
            statistic(kStatCoverageBlocksWritten) += static_cast<u32>(c->occluderBlocks);
            const u32 *keys = c->blockList;
            u32 maxX = static_cast<u32>(c->clip[0]) >> 3;
            u32 maxY = static_cast<u32>(c->clip[2]) >> 3;
            i32 n = c->occluderBlocks;
            u32 minX = static_cast<u32>(c->clip[1] + 7) >> 3;
            u32 minY = static_cast<u32>(c->clip[3] + 7) >> 3;
            u32 *const depth = c->depth;
            float values[64];
            for (i32 chunks = static_cast<i32>(static_cast<u32>(n + 0x3f) >> 6); chunks != 0; --chunks)
            {
                const i32 m = n > 0x40 ? 0x40 : n;
                evaluatePlanes(&c->planes, values, keys, m);
                for (i32 k = 0; k < m; ++k)
                {
                    const u32 y = keys[k] >> 16;
                    const u32 x = keys[k] & 0x7fff;
                    u32 &d = depth[static_cast<u32>(c->bx1) * y + x];
                    u32 v;
                    std::memcpy(&v, &values[k], 4);
                    if (d < v)
                    {
                        d = v;
                        if (static_cast<i32>(x - minX) < 0)
                            minX = x;
                        if (!(static_cast<i32>(x - maxX) < 0))
                            maxX = x;
                        if (static_cast<i32>(y - minY) < 0)
                            minY = y;
                        if (!(static_cast<i32>(y - maxY) < 0))
                            maxY = y;
                    }
                }
                n -= 0x40;
                keys += 0x40;
            }
            if (static_cast<i32>(minX) <= static_cast<i32>(maxX))
                hierarchyUpdate(c->hierarchy, static_cast<i32>(minX), static_cast<i32>(minY), static_cast<i32>(maxX + 1), static_cast<i32>(maxY + 1));
        }
    }

    bool coverageScanTile(CoverageBuffer *c, CoverageTile *tile, i32 *from, i32 *to) { return scanTile(c, tile, from, to); }
    void coverageResolveParity(TileSpan *s, u32 outOr[2], u32 state[2], i32 *start, i32 *end, i32 width) { resolveParity(s, outOr, state, start, end, width); }

    // a polygon written into the buffer, tile by tile over the area of its edges; the tiles written get their bit in marksA, those that became
    // full in marksB; true when a block was written
    bool coverageWritePolygon(CoverageBuffer *c, PolygonBuffer *p, u32 **marksA, u32 **marksB)
    {
        probePolygon('W', c, p);
        c->budget = 2500;
        c->mode = 1;
        c->visiblePointFound = 0;
        c->occluderFullBlocks = 0;
        c->occluderFullTiles = 0;
        c->occluderBlocks = 0;
        c->rowMask[0] = 0;
        c->rowMask[1] = 0;
        if (!coverageSetupEdges(c, p, true))
            return false;
        bool wrote = false;
        i32 start = 0, end = 4;
        for (i32 row = c->clipTiles[2]; row < c->clipTiles[3]; ++row)
        {
            const i32 rowBase = c->tx1 * row;
            u32 planes[6] = {0, 0, 0, 0, 0, 0};
            u32 carry[2] = {0, 0};
            for (i32 column = c->clipTiles[0]; column < c->clipTiles[1]; ++column)
            {
                const i32 index = column + rowBase;
                TileSpan *const span = c->span;
                span->full = 0;
                span->mode = 0;
                i32 width = c->clip[1] - (column << 5);
                if (width > 0x20)
                    width = 0x20;
                CoverageTile *const tile = c->tiles + index;
                const u32 bit = 1u << (static_cast<u32>(index) & 0x1f);
                const u32 word = static_cast<u32>(index) >> 5;
                (*marksA)[word] &= ~bit;
                (*marksB)[word] &= ~bit;
                i32 from = 0, to = 0;
                if (scanTile(c, tile, &from, &to))
                {
                    span->from = from;
                    span->to = to;
                    resolveWinding(span, c->rowMask, planes, carry, &start, &end, width);
                }
                else if (tile->fullBlocks == 0x20)
                {
                    if (tile->nextOpen == -1 || static_cast<i32>(c->tiles[tile->nextOpen].column) >= c->clipTiles[1])
                        break;
                    continue;
                }
                else
                {
                    if (carry[0] == 0 && carry[1] == 0)
                        continue;
                    start = 0;
                    end = 4;
                    c->rowMask[0] = carry[0];
                    c->rowMask[1] = carry[1];
                    if (width < 0x20)
                    {
                        end = (width + 7) >> 3;
                        fillColumns(0, width, carry[0], carry[1]);
                    }
                    else if (!c->depthTest && (carry[1] & carry[0]) == 0xffffffffu)
                    {
                        span->full = 1;
                        span->mode = 2;
                    }
                    else
                        fillColumns(0, 0x20, carry[0], carry[1]);
                }
                if (c->depthTest)
                {
                    u32 lo = 0, hi = 0;
                    const u32 *t = c->tileBits + (static_cast<u32>(index) << 6) + start * 16;
                    for (i32 k = start * 8; k < end * 8; ++k, t += 2)
                    {
                        g_winding[k].plane[0][0] &= t[0];
                        g_winding[k].plane[0][1] &= t[1];
                        lo |= t[0];
                        hi |= t[1];
                    }
                    c->rowMask[0] &= lo;
                    c->rowMask[1] &= hi;
                    if (c->rowMask[1] == 0 && c->rowMask[0] == 0)
                    {
                        fillColumns(start * 8, end < 4 ? end * 8 + 1 : end * 8, 0, 0);
                        continue;
                    }
                }
                const i32 fullBefore = c->occluderFullBlocks;
                const i32 blocksBefore = c->occluderBlocks;
                if (span->full)
                    writeFullTile(c, column, row, end);
                else
                {
                    if ((tile->flags & 1) == 1)
                    {
                        coverageClearTile(c, tile, c->masks);
                        writeTileFresh(c, column, row, start, end);
                    }
                    else
                        writeTileMerged(c, column, row, start, end);
                    fillColumns(start * 8, end < 4 ? end * 8 + 1 : end * 8, 0, 0);
                }
                tile->flags &= 0xfe;
                if (c->occluderBlocks <= blocksBefore)
                    continue;
                (*marksA)[word] |= bit;
                tile->fullBlocks = static_cast<u8>(tile->fullBlocks + static_cast<u8>(c->occluderFullBlocks - fullBefore));
                if (tile->fullBlocks != 0x20)
                    continue;
                c->tileList[c->occluderFullTiles++] = static_cast<u32>(row) << 16 | static_cast<u32>(column);
                bool whole = false;
                if (span->mode == 1)
                {
                    whole = true;
                    for (i32 k = span->from; k < span->to; ++k)
                        if ((g_winding[k].plane[0][1] & g_winding[k].plane[0][0]) != 0xffffffffu)
                        {
                            whole = false;
                            break;
                        }
                }
                else if (span->mode == 2)
                    whole = true;
                if (whole)
                    (*marksB)[word] |= bit;
                tile->nextOpen = -1;
                for (i32 k = column + 1; k < c->tx1; ++k)
                    if (c->tiles[rowBase + k].fullBlocks != 0x20)
                    {
                        tile->nextOpen = static_cast<i16>(k + rowBase);
                        break;
                    }
                if ((column << 5) > 0)
                    for (i32 k = 0; k < column; ++k)
                    {
                        CoverageTile &left = c->tiles[rowBase + k];
                        if (left.nextOpen == index)
                            left.nextOpen = tile->nextOpen;
                    }
            }
        }
        c->writtenBlocks += c->occluderFullBlocks;
        c->fullTiles += c->occluderFullTiles;
        if (c->occluderBlocks > 0)
        {
            c->budget += c->occluderBlocks * 200;
            finishDepth(c);
            wrote = true;
        }
        for (i32 k = 0; k < c->occluderFullTiles; ++k)
        {
            const u32 key = c->tileList[k];
            const u32 y = key >> 16;
            const u32 x = key & 0x7fff;
            const u32 *d = c->depth + (((y << 6) >> 3) * static_cast<u32>(c->bx1) + ((x << 5) >> 3));
            u32 farthest = 0;
            for (int r = 0; r < 8; ++r, d += c->bx1)
                for (int b = 0; b < 4; ++b)
                    if (d[b] > farthest)
                        farthest = d[b];
            c->tiles[static_cast<u32>(c->tx1) * y + x].depth = farthest;
        }
        c->clipValid = 0;
        return wrote;
    }
}
