// dpvs.dll: the coverage buffer and the occluder state of occlusion culling: construction
// destruction, the reset of every query, the viewport of a camera, the polygon buffers
// DpvsCoverage.cpp
//
#include "DpvsOcclusion.h"

#include "DpvsDatabase.h"
#include "DpvsLibrary.h"
#include "DpvsVisibility.h"

#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    // the winding scratch of the tile being written (DpvsCoverageRaster.cpp)
    WindingColumn g_winding[32];

    namespace
    {
        // ---- static data the objects point into ------------------------------------------------------------------------------------------------------------------------
        // The two static areas the buffers use when they are small.  The library aligns pointers into them to 32 bytes (the coverage buffer's three bit areas
        // follow each other), so each area sits at the original's address modulo 32 (4) and its addresses map to the original's (registered).
        struct alignas(32) StaticArea
        {
            u8 bytes[0xc60 + 0x20];
        };
        StaticArea g_coverageArea;
        StaticArea g_occluderArea;
        u8 *coverageStatic() { return g_coverageArea.bytes + 4; }
        u8 *occluderStatic() { return g_occluderArea.bytes + 4; }
        u8 g_pairBits[256];                    // bit i = (v >> 2i) & 3 != 0 (filled)
        struct AreaRegistration
        {
            AreaRegistration()
            {
                registerOriginalRange(coverageStatic(), 0xc60, 0x61a42de4, "coverage static area");
                registerOriginalRange(occluderStatic(), 0xa00, 0x61a43a44, "occluder static area");
            }
        } s_areaRegistration;

        // the query's adaptive statistics
        struct QueryStatistics
        {
            float smooth[4];
            float upperBound;                  // the bound above smooth[3] (1.0; read as smooth[4])
            i32 counts[4];
            float sums[4];
        } g_queryStatistics;

        struct StatisticsInitialiser
        {
            StatisticsInitialiser()
            {
                const X87::Rounder q;
                g_queryStatistics.smooth[0] = 0.0f;
                g_queryStatistics.upperBound = 1.0f;
                for (int i = 1; i < 4; ++i)
                    g_queryStatistics.smooth[i] = static_cast<float>(q(q(q(static_cast<double>(i) - 1.0) * static_cast<double>(0.00666667f)) + static_cast<double>(0.98f)));
                for (int k = 0; k < 4; ++k)
                {
                    g_queryStatistics.counts[k] = 0;
                    g_queryStatistics.sums[k] = 0.0f;
                }
            }
        } s_statisticsInitialiser;

        inline u32 maskOfLength(u32 n) { return n >= 32 ? 0xffffffffu : ((1u << n) - 1u); }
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
        template <typename T> void releaseWithHeader(T *p)
        {
            if (p)
                release(reinterpret_cast<u8 *>(p) - 0x10);
        }
        // the block of `count` elements of `size` bytes with the 0x10-byte header holding the count
        template <typename T> T *allocateCounted(i32 count, u32 size)
        {
            u32 *const block = static_cast<u32 *>(allocate(static_cast<u32>(count) * size + 0x10));
            block[0] = static_cast<u32>(count);
            return reinterpret_cast<T *>(block + 4);
        }
    }

    OccluderElement *occluderStaticElements() { return reinterpret_cast<OccluderElement *>(occluderStatic()); }
    u8 pairBits(u8 v) { return g_pairBits[v]; }
    float *queryStatisticsArea() { return g_queryStatistics.smooth; }

    // shared with the camera's pixel clipping (DpvsMath.h)
    // the integer part toward minus infinity of a float, from its bits
    i32 floorOfFloat(const float *p)
    {
        const u32 u = bitsOf(*p);
        const i32 e = static_cast<i32>((u & 0x7fffffffu) >> 23) - 0x7f;
        const u32 shift = static_cast<u32>(0x1f - e) & 0x1f;
        const u32 keep = ~static_cast<u32>(e >> 31);
        const u32 fractionZero = (((1u << shift) - 1u) & ((u & 0x7fffffu) << 8)) == 0 ? 1u : 0u;
        const u32 sign = static_cast<u32>(static_cast<i32>(u) >> 31);
        const u32 a = fractionZero & (static_cast<u32>(static_cast<i32>((u & 0x7fffffffu) - 1u) >> 31) ^ keep) & sign;
        const u32 b = ((((u & 0x7fffffu) | 0xff800000u) << 8) >> shift & keep) ^ sign;
        return static_cast<i32>(a + b);
    }
    // the same toward plus infinity (minus the floor of minus the value)
    i32 ceilingOfFloat(const float *p)
    {
        const float negative = floatOf(bitsOf(*p) ^ 0x80000000u);
        return -floorOfFloat(&negative);
    }

    // ---- the polygon buffers (0x108 bytes) ---------------------------------------------------------------------------------------------------------------------------
    void polygonConstruct(PolygonBuffer *p) { std::memset(p, 0, sizeof(PolygonBuffer)); }
    void polygonDestroy(PolygonBuffer *p)
    {
        releaseWithHeader(p->edges[1].data);
        releaseWithHeader(p->edges[0].data);
        releaseWithHeader(p->fixed);
        releaseWithHeader(p->vertices);
    }
    // both vertex arrays exactly `capacity` long (their contents not kept)
    void polygonReserveVertices(PolygonBuffer *p, i32 capacity)
    {
        if (p->vertexCapacity != capacity)
        {
            releaseWithHeader(p->vertices);
            p->vertices = nullptr;
            p->vertexCapacity = 0;
            if (capacity > 0)
            {
                Vector2f *const v = allocateCounted<Vector2f>(capacity, static_cast<u32>(sizeof(Vector2f)));
                for (i32 i = 0; i < capacity; ++i)
                    v[i] = Vector2f{0.0f, 0.0f};
                p->vertices = v;
                p->vertexCapacity = capacity;
            }
        }
        if (p->fixedCapacity != capacity)
        {
            releaseWithHeader(p->fixed);
            p->fixed = nullptr;
            p->fixedCapacity = 0;
            if (capacity > 0)
            {
                Vector2i *const v = allocateCounted<Vector2i>(capacity, static_cast<u32>(sizeof(Vector2i)));
                for (i32 i = 0; i < capacity; ++i)
                    v[i] = Vector2i{0, 0};
                p->fixed = v;
                p->fixedCapacity = capacity;
            }
        }
    }
    void polygonSetVertices(PolygonBuffer *p, const Vector2f *v, i32 count)
    {
        if (p->vertexCapacity < count)
            polygonReserveVertices(p, count);
        for (i32 i = 0; i < count; ++i)
            p->vertices[i] = v[i];
        p->vertexCount = count;
    }
    void polygonSetVerticesStride12(PolygonBuffer *p, const float *v, i32 count)
    {
        if (p->vertexCapacity < count)
            polygonReserveVertices(p, count);
        for (i32 i = 0; i < count; ++i, v += 3)
            p->vertices[i] = Vector2f{v[0], v[1]};
        p->vertexCount = count;
    }
    void polygonSetVerticesStride16(PolygonBuffer *p, const float *v, i32 count)
    {
        if (p->vertexCapacity < count)
            polygonReserveVertices(p, count);
        for (i32 i = 0; i < count; ++i, v += 4)
            p->vertices[i] = Vector2f{v[0], v[1]};
        p->vertexCount = count;
    }
    // edge list `list` resized to `capacity` (the old edges kept)
    void polygonReserveEdges(PolygonBuffer *p, i32 list, i32 capacity)
    {
        PolygonBuffer::EdgeList &l = p->edges[list];
        if (l.capacity == capacity)
            return;
        EdgeIndex *fresh = nullptr;
        if (capacity > 0)
        {
            fresh = allocateCounted<EdgeIndex>(capacity, static_cast<u32>(sizeof(EdgeIndex)));
            for (i32 i = 0; i < capacity; ++i)
                fresh[i] = EdgeIndex{0, 0};
            if (l.data && l.capacity > 0)
            {
                const i32 keep = capacity < l.capacity ? capacity : l.capacity;
                for (i32 i = 0; i < keep; ++i)
                    fresh[i] = l.data[i];
            }
        }
        releaseWithHeader(l.data);
        l.data = fresh;
        l.capacity = capacity;
    }
    // the inlined append (the silhouettes): at the capacity the list grows to 2 * count + 8
    void polygonAddEdge(PolygonBuffer *p, i32 list, i32 a, i32 b)
    {
        const i32 n = p->edgeCount[list];
        if (n >= p->edges[list].capacity)
            polygonReserveEdges(p, list, n * 2 + 8);
        p->edges[list].data[n].a = a;
        p->edges[list].data[n].b = b;
        p->edgeCount[list] = n + 1;
    }
    // the box of the vertices: x0, x1 + 1, y0, y1 + 1
    void polygonBounds(const PolygonBuffer *p, float out[4])
    {
        const Vector2f *const v = p->vertices;
        const i32 n = p->vertexCount;
        float minX = v[0].x, minY = v[0].y, maxX = v[0].x;
        float maxY = v[0].y;                   // kept on the x87 stack
        for (i32 i = 1; i < n; ++i)
        {
            const float x = v[i].x, y = v[i].y;
            if (!belowOrUnordered(minX, x))
                minX = x;
            if (belowEqualOrUnordered(maxX, x))
                maxX = x;
            if (!belowOrUnordered(minY, y))
                minY = y;
            if (belowEqualOrUnordered(maxY, y))
                maxY = y;
        }
        const X87::Rounder q;
        out[0] = minX;
        out[2] = minY;
        out[1] = static_cast<float>(q(static_cast<double>(maxX) + 1.0));
        out[3] = static_cast<float>(q(static_cast<double>(maxY) + 1.0));
    }

    namespace
    {
        // the depth hierarchy
        void markHierarchy(DepthHierarchy *h, i32 x0, i32 y0, i32 x1, i32 y1)
        {
            const i32 ry0 = static_cast<i32>(static_cast<u32>(y0) >> 1);
            const i32 rx0 = static_cast<i32>(static_cast<u32>(x0) >> 1);
            const i32 rx1 = static_cast<i32>(static_cast<u32>(x1 + 1) >> 1);
            const i32 ry1 = static_cast<i32>(static_cast<u32>(y1 + 1) >> 1);
            if (rx0 == rx1 || ry0 == ry1)
                return;
            u8 *const bits = h->level[0].dirty;
            const i32 rowBytes = ((h->level[0].width + 0x1f) >> 5) * 4;
            const i32 rows = ry1 - ry0;
            for (i32 x = rx0; x < rx1;)
            {
                i32 end = (x + 0x20) & ~0x1f;
                if (rx1 < end)
                    end = rx1;
                const u32 mask = maskOfLength(static_cast<u32>(end - x)) << (x & 0x1f);
                u8 *p = bits + rowBytes * ry0 + (x >> 5) * 4;
                for (i32 r = 0; r < rows; ++r)
                {
                    u32 w;
                    std::memcpy(&w, p, 4);
                    w |= mask;
                    std::memcpy(p, &w, 4);
                    p += rowBytes;
                }
                x = end;
            }
            u8 *const rowBits = h->level[0].dirtyRows;
            for (i32 y = ry0; y < ry1;)
            {
                i32 end = (y + 0x20) & ~0x1f;
                if (ry1 < end)
                    end = ry1;
                u32 w;
                std::memcpy(&w, rowBits + (y >> 5) * 4, 4);
                w |= maskOfLength(static_cast<u32>(end - y)) << (y & 0x1f);
                std::memcpy(rowBits + (y >> 5) * 4, &w, 4);
                y = end;
            }
            h->dirty |= 1;
        }

        DepthHierarchy *createHierarchy(u32 *base, i32 shiftX, i32 shiftY, u32 stride)
        {
            DepthHierarchy *const h = static_cast<DepthHierarchy *>(allocate(originalSize<DepthHierarchy>()));   // x86 0x114
            if (!h)
                return nullptr;
            for (u32 v = 0; v < 256; ++v)
            {
                u8 b = 0;
                for (int k = 0, bit = 0; k < 8; k += 2, ++bit)
                    if (v & (3u << k))
                        b = static_cast<u8>(b | (1u << bit));
                g_pairBits[v] = b;
            }
            i32 w = 1 << (shiftX & 0x1f);
            i32 hgt = 1 << (shiftY & 0x1f);
            i32 bitWords = 0;
            h->base = base;
            h->stride = static_cast<i32>(stride >> 2);
            h->width = w;
            h->height = hgt;
            h->memorySize = 0;
            h->memory = nullptr;
            h->maximum = 0xffffffffu;
            for (HierarchyLevel &l : h->level)
                l = HierarchyLevel{nullptr, nullptr, nullptr, 0, 0};
            i32 pixels = 0;
            i32 rowWords = 0;
            h->levels = 0;
            for (;;)
            {
                w >>= 1;
                if (!(w > 1))
                    break;
                hgt >>= 1;
                if (!(hgt > 1) || !(h->levels < 0xc))
                    break;
                rowWords += (hgt + 0x1f) >> 5;
                bitWords += ((w + 0x1f) >> 5) * hgt;
                h->level[h->levels].width = w;
                pixels += hgt * w;
                h->level[h->levels].height = hgt;
                ++h->levels;
            }
            const u32 size = static_cast<u32>((h->height + rowWords + bitWords + pixels) * 4 + 0x20);
            h->memorySize = size;
            u8 *const memory = static_cast<u8 *>(allocate(size));
            h->memory = memory;
            if (size)
                std::memset(memory, 0, size);
            uptr pixelBase = (reinterpret_cast<uptr>(memory) + 0x1f) & ~static_cast<uptr>(0x1f);
            uptr bitBase = pixelBase + static_cast<uptr>(pixels) * 4;
            uptr rowBase = bitBase + static_cast<uptr>(bitWords) * 4;
            for (i32 level = 0; level < h->levels; ++level)
            {
                HierarchyLevel &e = h->level[level];
                const i32 lw = e.width, lh = e.height;
                e.dirtyRows = reinterpret_cast<u8 *>(rowBase);
                e.dirty = reinterpret_cast<u8 *>(bitBase);
                bitBase += static_cast<uptr>(((lw + 0x1f) >> 5) * lh * 4);
                rowBase += static_cast<uptr>(((lh + 0x1f) >> 5) * 4);
                e.values = reinterpret_cast<u32 *>(pixelBase);
                pixelBase += static_cast<uptr>(lh * lw * 4);
            }
            h->dirty = 1;
            markHierarchy(h, 0, 0, h->width, h->height);
            return h;
        }
    }

    void hierarchyUpdate(DepthHierarchyHolder *h, i32 x0, i32 y0, i32 x1, i32 y1) { markHierarchy(h->hierarchy, x0, y0, x1, y1); }

    namespace
    {
        // ---- the coverage buffer (0x67c bytes) ------------------------------------------------------------------------------------------------------------------------
        void initialiseTile(CoverageTile *t)
        {
            t->column = 0;
            t->row = 0;
            t->flags &= 0xf8;
            t->offset = 0;
            t->links = 0xffff;
            t->nextOpen = -1;
            t->fullBlocks = 0;
            t->depth = 0;
        }

        // the two 8x8 mask tables at +0x10c and +0x30c
        void buildMaskTables(CoverageBuffer *c)
        {
            std::memset(c->maskBelow, 0, sizeof(c->maskBelow));
            std::memset(c->maskAbove, 0, sizeof(c->maskAbove));
            for (i32 i = 0; i < 8; ++i)
                for (i32 u = 0; u < 8; ++u)
                {
                    u8 *const above = c->maskAbove[i * 8 + u];
                    u8 *const below = c->maskBelow[i * 8 + u];
                    for (i32 k = i; k < 8; ++k)
                        for (i32 j = u; j < 8; ++j)
                            below[j & 7] |= static_cast<u8>(1u << (k & 7));
                    for (i32 k2 = 0; k2 <= i; ++k2)
                        for (i32 j = 0; j <= u; ++j)
                            above[j & 7] |= static_cast<u8>(1u << (k2 & 7));
                }
        }

        void initialiseDepthPlanes(DepthPlanes *p)
        {
            p->blocksPerUnitX = 1.0f;
            p->blocksPerUnitY = 1.0f;
            p->low = 0.0f;
            p->high = 0.0f;
            p->mode = 0;
            p->count = 0;
            for (int i = 0; i < 8; ++i)
            {
                p->a[i] = 0.0f;
                p->b[i] = 0.0f;
                p->c[i] = 0.0f;
                p->x0[i] = 0.0f;
                p->y0[i] = 0.0f;
            }
            for (u32 &v : p->fa0)
                v = 0;
        }

        void clearCoverage(CoverageBuffer *c)
        {
            {
                u32 n = (static_cast<u32>(c->ry1 - c->ry0) * static_cast<u32>(c->rx1 - c->rx0)) >> 5;
                u32 *p = c->masks;
                for (; n != 0; --n)
                    *p++ = 0;
            }
            const u32 m = static_cast<u32>(c->by1 - c->by0) * static_cast<u32>(c->bx1 - c->bx0);
            for (u8 *bits : {c->full, c->written, c->partial})
                if (m >> 3)
                    std::memset(bits, 0, m >> 3);
            {
                i32 k = static_cast<i32>(m);
                u32 *p = c->depth;
                for (; k > 0; --k)
                    *p++ = 0;
            }
            c->blockStride = c->rcx1;
            c->tileRowStep = c->rcx1 << 3;
            c->f0f4 = 1;
            c->tileBlockStep = 4;
            const bool partialX = (c->rx1 - c->rx0) != (c->x1 - c->x0);
            const bool partialY = (c->ry1 - c->ry0) != (c->y1 - c->y0);
            const i32 rows = c->ty1 - c->ty0;
            const i32 columns = c->tx1 - c->tx0;
            for (i32 r = 0; r < rows; ++r)
                for (i32 col = 0; col < columns; ++col)
                {
                    const bool notLastColumn = col != columns - 1;
                    const bool lastRow = r == rows - 1;
                    CoverageTile *const t = c->tiles + (columns * r + col);
                    const u8 old = t->flags;
                    t->flags = static_cast<u8>(old & 0xfe);
                    const u8 corner = (!notLastColumn && partialX && lastRow && partialY) ? 1 : 0;
                    const u8 edge = ((!notLastColumn && partialX) || (lastRow && partialY)) ? 1 : 0;
                    t->flags = static_cast<u8>((((corner << 1) | edge) << 1) | (old & 0xf8));
                    t->column = static_cast<u8>(col);
                    t->row = static_cast<u8>(r);
                    t->offset = static_cast<u32>(c->tileBlockStep) * static_cast<u32>(col) + static_cast<u32>(c->tileRowStep) * static_cast<u32>(r);
                    t->links = 0xffff;
                    t->nextOpen = -1;
                    t->fullBlocks = 0;
                    t->depth = 0;
                }
            c->writtenBlocks = 0;
            c->fullTiles = 0;
        }
    }

    // the 4 x 8 blocks of a tile cleared
    void coverageClearTile(CoverageBuffer *c, const CoverageTile *tile, u32 *masks)
    {
        ++g_stats.coverageTileClears;
        const u32 stride = static_cast<u32>(c->blockStride);
        u32 *p = masks + tile->offset * 2;
        for (int i = 0; i < 8; ++i)
        {
            for (int k = 0; k < 8; ++k)
                p[k] = 0;
            p += stride * 2;
        }
    }

    namespace
    {
        void resetTiles(CoverageBuffer *c, u32 *masks)
        {
            i32 n = (c->ty1 - c->ty0) * (c->tx1 - c->tx0);
            CoverageTile *t = c->tiles;
            for (; n > 0; --n, ++t)
            {
                t->nextOpen = -1;
                t->fullBlocks = 0;
                t->depth = 0;
                if ((t->flags & 2) == 2)
                    coverageClearTile(c, t, masks);
                else
                    t->flags |= 1;
            }
        }

        // the parts of the buffer beyond the screen marked full
        void markOutside(CoverageBuffer *c, u32 *masks)
        {
            const u32 x = static_cast<u32>(c->x1);
            CoverageTile *const tiles = c->tiles;
            if (static_cast<u32>(c->rx1) != x)
            {
                u32 column = static_cast<u32>(static_cast<i32>(x) >> 3);
                u32 low, high;
                if ((x & 7) < 4)
                {
                    low = 0xffffffffu << ((static_cast<u32>(x & 7) * 8 - 0x20) & 0x1f);
                    high = 0xffffffffu;
                }
                else
                {
                    low = 0;
                    high = 0xffffffffu << (((x & 3) << 3) & 0x1f);
                }
                if ((high & low) != 0xffffffffu)
                {
                    for (i32 r = 0; r < c->rcy1; ++r)
                    {
                        u32 *const p = masks + (static_cast<u32>(c->rcx1) * static_cast<u32>(r) + column) * 2;
                        p[0] = low;
                        p[1] = high;
                    }
                    ++column;
                }
                for (; static_cast<i32>(column) < c->rcx1; ++column)
                    for (u32 r = 0; static_cast<i32>(r) < c->rcy1; ++r)
                        ++tiles[(r >> 3) * static_cast<u32>(c->tx1) + (column >> 2)].fullBlocks;
            }
            const u32 y = static_cast<u32>(c->y1);
            if (static_cast<u32>(c->ry1) != y)
            {
                u32 row = static_cast<u32>(static_cast<i32>(y) >> 3);
                u32 rowMask = (0xffu << (y & 7)) & 0xffu;
                rowMask = (((rowMask << 8) | rowMask) << 8 | rowMask) << 8 | rowMask;
                bool found = false;
                u8 count = 0xff;
                i32 foundTile = -1;
                if (rowMask != 0xffffffffu)
                {
                    for (i32 col = 0; col < c->rcx1; ++col)
                    {
                        u32 *const p = masks + ((static_cast<u32>(c->rx1) >> 3) * row + static_cast<u32>(col)) * 2;
                        p[0] |= rowMask;
                        p[1] |= rowMask;
                    }
                    ++row;
                }
                if (static_cast<i32>(row) < c->rcy1)
                {
                    for (; static_cast<i32>(row) < c->rcy1; ++row)
                        for (u32 col = 0; static_cast<i32>(col) < c->rcx1; ++col)
                        {
                            const i32 index = static_cast<i32>((row >> 3) * static_cast<u32>(c->tx1) + (col >> 2));
                            CoverageTile *const t = tiles + index;
                            if (!found && (t->flags & 4) == 4)
                            {
                                count = t->fullBlocks;
                                found = true;
                                t->fullBlocks = 0;
                                count = static_cast<u8>(count >> 3);
                                foundTile = index;
                            }
                            ++t->fullBlocks;
                        }
                    if (found)
                    {
                        CoverageTile *const t = tiles + foundTile;
                        const u8 v = t->fullBlocks;
                        t->fullBlocks = static_cast<u8>((8 - (v >> 2)) * count + v);
                    }
                }
            }
        }
    }

    // the depth of every block cleared (the whole hierarchy dirty)
    void coverageClearDepth(CoverageBuffer *c)
    {
        ++g_stats.coverageClears;
        i32 k = (c->cy1 - c->cy0) * (c->bx1 - c->bx0);
        u32 *p = c->depth;
        for (; k > 0; --k)
            *p++ = 0;
        hierarchyUpdate(c->hierarchy, c->cx0, c->cy0, c->cx1, c->cy1);
    }

    void coverageSetCamera(CoverageBuffer *c, ImpCamera *camera)
    {
        if (!camera)
        {
            c->camera = nullptr;
            return;
        }
        if (camera == c->camera)
            return;
        c->camera = camera;
        coverageSetView(c, camera->viewportPixels);
    }

    // the viewport (in the camera's units) in pixels, clipped to the buffer
    void coverageSetView(CoverageBuffer *c, const float *v)
    {
        const X87::Rounder q;
        float t = static_cast<float>(q(static_cast<double>(c->scaleX) * v[0]));
        c->view[0] = floorOfFloat(&t);
        t = static_cast<float>(q(static_cast<double>(v[2]) * c->scaleY));
        c->view[2] = floorOfFloat(&t);
        t = static_cast<float>(q(static_cast<double>(v[1]) * c->scaleX));
        c->view[1] = ceilingOfFloat(&t);
        t = static_cast<float>(q(static_cast<double>(v[3]) * c->scaleY));
        c->view[3] = ceilingOfFloat(&t);
        const i32 x0 = c->view[0] > c->x0 ? c->view[0] : c->x0;
        c->view[0] = x0;
        const i32 x1 = c->view[1] < c->x1 ? c->view[1] : c->x1;
        c->view[1] = x1;
        if (x1 > x0)
        {
            c->view[2] = c->view[2] > c->y0 ? c->view[2] : c->y0;
            c->view[3] = c->view[3] < c->y1 ? c->view[3] : c->y1;
        }
        c->viewBlocks[0] = static_cast<i32>(static_cast<u32>(c->view[0]) >> 3);
        c->viewBlocks[1] = static_cast<i32>(static_cast<u32>(c->view[1] + 7) >> 3);
        c->viewBlocks[2] = static_cast<i32>(static_cast<u32>(c->view[2]) >> 3);
        c->viewBlocks[3] = static_cast<i32>(static_cast<u32>(c->view[3] + 7) >> 3);
        c->viewF[0] = static_cast<float>(c->view[0]);
        c->viewF[1] = static_cast<float>(c->view[1]);
        c->viewF[2] = static_cast<float>(c->view[2]);
        c->viewF[3] = static_cast<float>(c->view[3]);
        c->view16[0] = c->view[0] << 4;
        c->view16[1] = (c->view[1] << 4) - 1;
        c->view16[2] = c->view[2] << 4;
        c->view16[3] = c->view[3] << 4;
    }

    // the area being written, clipped to the view; false when it is empty
    bool coverageSetClip(CoverageBuffer *c, const i32 rect[4])
    {
        c->clip[0] = rect[0];
        c->clip[1] = rect[1];
        c->clip[2] = rect[2];
        c->clip[3] = rect[3];
        c->clip[0] = c->clip[0] > c->view[0] ? c->clip[0] : c->view[0];
        c->clip[1] = c->clip[1] < c->view[1] ? c->clip[1] : c->view[1];
        bool result = false;
        if (c->clip[1] > c->clip[0])
        {
            c->clip[2] = c->clip[2] > c->view[2] ? c->clip[2] : c->view[2];
            c->clip[3] = c->clip[3] < c->view[3] ? c->clip[3] : c->view[3];
            result = c->clip[3] > c->clip[2];
        }
        c->clipTiles[0] = static_cast<i32>(static_cast<u32>(c->clip[0]) >> 5);
        c->clipTiles[1] = static_cast<i32>(static_cast<u32>(c->clip[1] + 0x1f) >> 5);
        c->clipTiles[2] = static_cast<i32>(static_cast<u32>(c->clip[2]) >> 6);
        c->clipTiles[3] = static_cast<i32>(static_cast<u32>(c->clip[3] + 0x3f) >> 6);
        c->clipValid = 1;
        return result;
    }

    // the edge links of the tiles of the area emptied
    void coverageClearClipLinks(CoverageBuffer *c)
    {
        for (i32 r = c->clipTiles[2]; r < c->clipTiles[3]; ++r)
            for (i32 col = c->clipTiles[0]; col < c->clipTiles[1]; ++col)
                c->tiles[c->tx1 * r + col].links = 0xffff;
    }

    // the winding scratch of the tile writer cleared (the coverage buffer itself is not touched)
    void coverageBeginFrame(void *)
    {
        std::memset(g_winding, 0, sizeof(g_winding));
    }

    // the depth test of what is written next (a camera: on, and the tiles of its view marked full in the tile bits)
    void coverageEndQuery(void *buffer, ImpCamera *camera)
    {
        CoverageBuffer *const c = static_cast<CoverageBuffer *>(buffer);
        c->depthTest = camera != nullptr ? 1 : 0;
        if (!camera)
            return;
        coverageSetCamera(c, camera);
        const i32 c0 = static_cast<i32>(static_cast<u32>(c->view[0]) >> 5);
        const i32 c1 = static_cast<i32>(static_cast<u32>(c->view[1] + 0x1f) >> 5);
        const i32 r0 = static_cast<i32>(static_cast<u32>(c->view[2]) >> 6);
        const i32 r1 = static_cast<i32>(static_cast<u32>(c->view[3] + 0x3f) >> 6);
        for (i32 r = r0; r < r1; ++r)
            for (i32 col = c0; col < c1; ++col)
            {
                u32 *p = c->tileBits + ((c->tx1 * r + col) << 6);
                for (int k = 0; k < 0x20; ++k, p += 2)
                {
                    p[0] = 0xffffffffu;
                    p[1] = 0xffffffffu;
                }
            }
    }

    // the buffer emptied for a new query; with a camera whose viewport is narrower than the screen (ImpCamera::flags 8: a portal's camera) the
    // outside of the viewport is written as an occluder
    void coverageReset(CoverageBuffer *c)
    {
        if (!c->savedTiles)
        {
            c->clean = 1;
            resetTiles(c, c->masks);
            markOutside(c, c->masks);
            const u32 n = static_cast<u32>(c->cy1 - c->cy0) * static_cast<u32>(c->bx1 - c->bx0);
            for (u8 *bits : {c->full, c->written, c->partial})
                if (n >> 3)
                    std::memset(bits, 0, n >> 3);
        }
        else
            unimplemented(0x61a14420, "the coverage buffer restored from a saved state (written by only)");
        if (!c->savedDepth)
            coverageClearDepth(c);
        else
            unimplemented(0x61a14420, "the depth restored from a saved state (written by only)");
        ImpCamera *const camera = c->camera;
        if (camera && (camera->flags & 8))
        {
            const X87::Rounder q;
            const double ix = c->inverseX, iy = c->inverseY;
            const float x0 = static_cast<float>(q(static_cast<double>(c->x0) * ix));
            const Vector2f points[6] = {
                {x0, static_cast<float>(q(static_cast<double>(c->y0) * iy))},
                {x0, static_cast<float>(q(static_cast<double>(c->y1) * iy))},
                {static_cast<float>(q(static_cast<double>(c->view[0]) * ix)), static_cast<float>(q(static_cast<double>(c->view[2]) * iy))},
                {static_cast<float>(q(static_cast<double>(c->view[1]) * ix)), static_cast<float>(q(static_cast<double>(c->view[2]) * iy))},
                {static_cast<float>(q(static_cast<double>(c->view[0]) * ix)), static_cast<float>(q(iy * static_cast<double>(c->view[3])))},
                {static_cast<float>(q(static_cast<double>(c->view[1]) * ix)), static_cast<float>(q(iy * static_cast<double>(c->view[3])))}};
            PolygonBuffer *const p = c->polygon;
            p->vertexCount = 0;
            p->edgeCount[0] = 0;
            p->edgeCount[1] = 0;
            p->depthTriangleCount = 0;
            polygonSetVertices(p, points, 6);
            polygonAddEdge(p, 1, 0, 1);
            polygonAddEdge(p, 0, 2, 4);
            polygonAddEdge(p, 1, 3, 5);
            const float whole[4] = {static_cast<float>(q(static_cast<double>(c->x0) * c->inverseX)), static_cast<float>(q(static_cast<double>(c->x1) * c->inverseX)),
                                    static_cast<float>(q(static_cast<double>(c->y0) * c->inverseY)), static_cast<float>(q(static_cast<double>(c->y1) * c->inverseY))};
            coverageSetView(c, whole);
            coverageSetClip(c, &c->x0);
            c->planes.count = 0;
            c->planes.mode = 1;
            c->planes.low = 0.0f;
            c->planes.high = 0.0f;
            coverageWritePolygon(c, p, &c->tileMarks, &c->tileMarks);
            coverageSetCamera(c, nullptr);
        }
        c->writtenBlocks = 0;
        c->fullTiles = 0;
    }

    namespace
    {
        void constructCoverage(CoverageBuffer *c, i32 width, i32 height, float aspectX, float aspectY)
        {
            c->links = nullptr;
            c->linkCapacity = 0;
            c->linkCount = 0;
            c->edges = nullptr;
            c->edgeCapacity = 0;
            c->edgeTiles = nullptr;
            c->edgeTileCapacity = 0;
            c->x0 = c->x1 = c->y0 = c->y1 = 0;
            c->rx0 = c->rx1 = c->ry0 = c->ry1 = 0;
            c->tx0 = c->tx1 = c->ty0 = c->ty1 = 0;
            c->bx0 = c->bx1 = c->by0 = c->by1 = 0;
            c->cx0 = c->cx1 = c->cy0 = c->cy1 = 0;
            c->rcx0 = c->rcx1 = c->rcy0 = c->rcy1 = 0;
            for (u32 &v : c->f07c)
                v = 0;
            c->memory = nullptr;
            c->depth = nullptr;
            c->masks = nullptr;
            c->tileBits = nullptr;
            c->full = c->written = c->partial = nullptr;
            c->header = nullptr;
            c->hierarchy = nullptr;
            c->span = nullptr;
            c->tiles = nullptr;
            c->tileCount = 0;
            c->tileList = nullptr;
            c->tileListCapacity = 0;
            c->blockList = nullptr;
            c->blockListCapacity = 0;
            c->savedDepth = nullptr;
            c->savedTiles = nullptr;
            c->savedFull = nullptr;
            c->savedPartial = nullptr;
            // +0x0dc is left as the allocator gave it (the original's constructor skips that word)
            c->scaleX = c->scaleY = c->inverseX = c->inverseY = 0.0f;
            c->linkEstimate = 0;
            c->f0f4 = 0;
            c->blockStride = 0;
            c->tileBlockStep = 0;
            c->tileRowStep = 0;
            c->camera = nullptr;
            c->polygon = nullptr;
            std::memset(c->maskBelow, 0, sizeof(c->maskBelow));
            std::memset(c->maskAbove, 0, sizeof(c->maskAbove));
            for (int k = 0; k < 4; ++k)
            {
                c->viewF[k] = 0.0f;
                c->view[k] = 0;
                c->view16[k] = 0;
                c->viewBlocks[k] = 0;
            }
            initialiseDepthPlanes(&c->planes);
            for (int k = 0; k < 4; ++k)
                c->clip[k] = 0;
            c->tileMarks = nullptr;
            c->tileMarkWords = 0;
            c->tileMarks = static_cast<u32 *>(allocate(0));
            const X87::Rounder q;
            const float fw = static_cast<float>(width);
            for (int k = 0; k < 4; ++k)
                c->clipTiles[k] = 0;
            c->rowMask[0] = c->rowMask[1] = 0;
            c->mode = 1;
            c->edgeCount = 0;
            c->writtenBlocks = 0;
            c->fullTiles = 0;
            c->occluderFullBlocks = 0;
            c->occluderFullTiles = 0;
            c->occluderBlocks = 0;
            c->threshold = 0x40;
            c->visiblePoint[0] = 0;
            c->visiblePoint[1] = 0;
            c->visiblePoint[2] = 0;
            c->clean = 1;
            c->visiblePointFound = 0;
            c->depthTest = 0;
            c->clipValid = 0;
            c->testWritten = 0;
            c->budget = 0;
            {
                const double s = q(static_cast<double>(fw) * aspectX);
                if (s < 32.0 || s != s)
                    aspectX = static_cast<float>(q(5.0 / fw));
            }
            const float fh = static_cast<float>(height);
            {
                const double s = q(static_cast<double>(fh) * aspectY);
                if (s < 64.0 || s != s)
                    aspectY = static_cast<float>(q(64.0 / fh));
            }
            c->scaleX = aspectX;
            c->scaleY = aspectY;
            c->inverseX = static_cast<float>(q(1.0 / aspectX));
            c->inverseY = static_cast<float>(q(1.0 / aspectY));
            c->planes.blocksPerUnitX = static_cast<float>(q(static_cast<double>(aspectX) * 0.125));
            c->planes.blocksPerUnitY = static_cast<float>(q(static_cast<double>(aspectY) * 0.125));
            float zero = 0.0f;
            c->x0 = floorOfFloat(&zero);
            zero = 0.0f;
            c->y0 = floorOfFloat(&zero);
            float t = static_cast<float>(q(static_cast<double>(fw) * aspectX));
            c->x1 = ceilingOfFloat(&t);
            t = static_cast<float>(q(static_cast<double>(fh) * aspectY));
            c->y1 = ceilingOfFloat(&t);
            c->camera = nullptr;
            c->tx0 = static_cast<i32>(static_cast<u32>(c->x0) >> 5);
            c->tx1 = static_cast<i32>(static_cast<u32>(c->x1 + 0x1f) >> 5);
            c->ty0 = static_cast<i32>(static_cast<u32>(c->y0) >> 6);
            c->ty1 = static_cast<i32>(static_cast<u32>(c->y1 + 0x3f) >> 6);
            c->rx0 = c->tx0 << 5;
            c->rx1 = c->tx1 << 5;
            c->ry0 = c->ty0 << 6;
            c->ry1 = c->ty1 << 6;
            c->cx0 = static_cast<i32>(static_cast<u32>(c->x0) >> 3);
            c->cx1 = static_cast<i32>(static_cast<u32>(c->x1 + 7) >> 3);
            c->cy0 = static_cast<i32>(static_cast<u32>(c->y0) >> 3);
            c->cy1 = static_cast<i32>(static_cast<u32>(c->y1 + 7) >> 3);
            c->rcx0 = static_cast<i32>(static_cast<u32>(c->rx0) >> 3);
            c->rcx1 = static_cast<i32>(static_cast<u32>(c->rx1 + 7) >> 3);
            c->rcy0 = static_cast<i32>(static_cast<u32>(c->ry0) >> 3);
            c->rcy1 = static_cast<i32>(static_cast<u32>(c->ry1 + 7) >> 3);
            auto nextPower = [](u32 v) {
                unsigned long index = 0xffffffffu;
                if (v - 1 != 0)
                {
                    index = 31;
                    while (((v - 1) >> index) == 0)
                        --index;
                }
                return 1u << ((index + 1) & 31);
            };
            const u32 heightPower = nextPower(static_cast<u32>(c->rcy1));
            c->bx1 = static_cast<i32>(nextPower(static_cast<u32>(c->rcx1)));
            c->bx0 = 0;
            c->by0 = 0;
            c->by1 = static_cast<i32>(heightPower);
            {
                i32 r = static_cast<i32>(static_cast<u32>(c->bx1) & 0x8000001fu);
                if (r < 0)
                    r = ((r - 1) | static_cast<i32>(0xffffffe0u)) + 1;
                if (r != 0)
                    c->bx1 = c->bx1 - r + 0x20;
            }
            const u32 a = ((0u - static_cast<u32>(c->ry0)) << 31) - static_cast<u32>(c->ry0) + static_cast<u32>(c->ry1);
            const u32 b = ((0u - static_cast<u32>(c->rx0)) << 31) - static_cast<u32>(c->rx0) + static_cast<u32>(c->rx1);
            const u32 blocks = static_cast<u32>(c->by1 - c->by0) * static_cast<u32>(c->bx1 - c->bx0);
            const u32 size = (((static_cast<u32>(c->bx1) * 3 - static_cast<u32>(c->bx0) * 3) * static_cast<u32>(c->by1 - c->by0)) >> 3) +
                             (blocks + 0x38 + (((a * b) << 1) >> 6) * 2) * 4;
            u8 *const memory = static_cast<u8 *>(allocate(size));
            c->memory = memory;
            if (size)
                std::memset(memory, 0, size);
            const uptr tileBytes = (((static_cast<u32>(c->ry1 - c->ry0) * static_cast<u32>(c->rx1 - c->rx0)) >> 6) * 8);
            const uptr align = ~static_cast<uptr>(0x1f);
            c->tileBits = reinterpret_cast<u32 *>((reinterpret_cast<uptr>(c->memory) + 0x1f) & align);
            c->masks = reinterpret_cast<u32 *>((reinterpret_cast<uptr>(c->tileBits) + tileBytes + 0x1f) & align);
            c->depth = reinterpret_cast<u32 *>((reinterpret_cast<uptr>(c->masks) + tileBytes + 0x1f) & align);
            if ((blocks >> 3) < 0x401)
                c->full = coverageStatic();
            else
                c->full = reinterpret_cast<u8 *>((reinterpret_cast<uptr>(c->depth) + blocks * 4 + 0x1f) & align);
            c->written = reinterpret_cast<u8 *>(((blocks >> 3) + reinterpret_cast<uptr>(c->full) + 0x1f) & align);
            c->partial = reinterpret_cast<u8 *>(((blocks >> 3) + reinterpret_cast<uptr>(c->written) + 0x1f) & align);
            TileSpan *const span = static_cast<TileSpan *>(allocate(static_cast<u32>(sizeof(TileSpan))));
            if (span)
                span->full = 0;
            c->span = span;
            const i32 tiles = (c->ty1 - c->ty0) * (c->tx1 - c->tx0);
            if (c->tileCount != tiles)
            {
                releaseWithHeader(c->tiles);
                c->tiles = nullptr;
                c->tileCount = 0;
                if (tiles > 0)
                {
                    CoverageTile *const data = allocateCounted<CoverageTile>(tiles, static_cast<u32>(sizeof(CoverageTile)));
                    for (i32 k = 0; k < tiles; ++k)
                        initialiseTile(data + k);
                    c->tiles = data;
                    c->tileCount = tiles;
                }
            }
            if (c->tileListCapacity != tiles)
            {
                releaseWithHeader(c->tileList);
                c->tileList = nullptr;
                c->tileListCapacity = 0;
                if (tiles > 0)
                {
                    u32 *const data = allocateCounted<u32>(tiles, 4);
                    for (i32 k = 0; k < tiles; ++k)
                        data[k] = 0;
                    c->tileList = data;
                    c->tileListCapacity = tiles;
                }
            }
            BitPlaneHeader *const header = static_cast<BitPlaneHeader *>(allocate(originalSize<BitPlaneHeader>()));
            if (header)
            {
                header->full = c->full;
                header->partial = c->partial;
                header->wordsPerRow = (c->bx1 - c->bx0) >> 5;
                header->rows = c->by1 - c->by0;
            }
            c->header = header;
            DepthHierarchyHolder *const holder = static_cast<DepthHierarchyHolder *>(allocate(originalSize<DepthHierarchyHolder>()));
            if (holder)
            {
                auto highestBit = [](u32 v) {
                    unsigned long index = 0xffffffffu;
                    if (v != 0)
                    {
                        index = 31;
                        while ((v >> index) == 0)
                            --index;
                    }
                    return static_cast<i32>(index);
                };
                const i32 shiftY = highestBit(static_cast<u32>(c->by1 - c->by0));
                const i32 shiftX = highestBit(static_cast<u32>(c->bx1 - c->bx0));
                holder->hierarchy = createHierarchy(c->depth, shiftX, shiftY, static_cast<u32>(c->bx1 - c->bx0) * 4);
            }
            c->hierarchy = holder;
            const i32 cells = (c->cy1 - c->cy0) * (c->cx1 - c->cx0);
            if (c->blockListCapacity != cells)
            {
                releaseWithHeader(c->blockList);
                c->blockList = nullptr;
                c->blockListCapacity = 0;
                if (cells > 0)
                {
                    u32 *const data = allocateCounted<u32>(cells, 4);
                    for (i32 k = 0; k < cells; ++k)
                        data[k] = 0;
                    c->blockList = data;
                    c->blockListCapacity = cells;
                }
            }
            c->savedTiles = nullptr;
            c->savedDepth = nullptr;
            const u32 words = (static_cast<u32>(tiles) + 0x1f) >> 5;
            if (c->tileMarkWords < words)
            {
                release(c->tileMarks);
                c->tileMarks = static_cast<u32 *>(allocate(words * 4));
            }
            c->tileMarkWords = words;
            PolygonBuffer *const polygon = static_cast<PolygonBuffer *>(allocate(originalSize<PolygonBuffer>()));
            if (polygon)
                polygonConstruct(polygon);
            c->polygon = polygon;
            buildMaskTables(c);
            clearCoverage(c);
        }

        void destroyCoverage(CoverageBuffer *c)
        {
            if (TileSpan *const span = c->span)
            {
                DPVS::Library::checkConsistency();
                release(span);
            }
            if (c->header)
                release(c->header);
            if (DepthHierarchyHolder *const holder = c->hierarchy)
            {
                if (DepthHierarchy *const h = holder->hierarchy)
                {
                    release(h->memory);
                    release(h);
                }
                release(holder);
            }
            releaseWithHeader(c->savedTiles);
            release(c->savedDepth);
            release(c->savedFull);
            release(c->savedPartial);
            release(c->memory);
            if (PolygonBuffer *const polygon = c->polygon)
            {
                polygonDestroy(polygon);
                release(polygon);
            }
            release(c->tileMarks);
            releaseWithHeader(c->blockList);
            releaseWithHeader(c->tileList);
            releaseWithHeader(c->tiles);
            releaseWithHeader(c->edgeTiles);
            releaseWithHeader(c->edges);
            releaseWithHeader(c->links);
        }
    }

    // ---- the occluder state (0x10bc bytes) -----------------------------------------------------------------------------------------------------------------------
    // the statistics of the last query folded in, the coverage buffer reset for the camera, the occluder elements emptied, the quarter of the viewport
    // sampled this frame chosen (a random permutation of the 64 cells of 4 x 4 x 4)
    void occluderStateUpdate(OccluderState *o, ImpCamera *camera)
    {
        const X87::Rounder q;
        QueryStatistics &s = g_queryStatistics;
        for (int k = 0; k < 4; ++k)
            s.sums[k] = s.counts[k] != 0 ? static_cast<float>(q(static_cast<double>(s.sums[k]) / static_cast<double>(s.counts[k]))) : 0.0f;
        for (int i = 1; i < 4; ++i)
        {
            const i32 a = s.counts[i - 1];
            const i32 b2 = s.counts[i];
            if (b2 == a)
                continue;
            float *const smooth = s.smooth;
            const float above = i < 3 ? smooth[i + 1] : s.upperBound;
            if (i == 1)
            {
                if (a > b2)
                    smooth[1] = static_cast<float>(q(q(static_cast<double>(smooth[1]) * static_cast<double>(floatOf(0x3f666666u))) + q(static_cast<double>(s.sums[0]) * static_cast<double>(floatOf(0x3dccccd0u)))));
                else
                    smooth[1] = static_cast<float>(q(q(static_cast<double>(smooth[2]) * static_cast<double>(floatOf(0x3dcccccdu))) + q(static_cast<double>(smooth[1]) * static_cast<double>(floatOf(0x3f666666u)))));
            }
            else if (a > b2)
                smooth[i] = static_cast<float>(q(q(static_cast<double>(smooth[i - 1]) * static_cast<double>(floatOf(0x3dccccd0u))) + q(static_cast<double>(smooth[i]) * static_cast<double>(floatOf(0x3f666666u)))));
            else
                smooth[i] = static_cast<float>(q(q(static_cast<double>(above) * static_cast<double>(floatOf(0x3dcccccdu))) + q(static_cast<double>(smooth[i]) * static_cast<double>(floatOf(0x3f666666u)))));
        }
        for (int k = 0; k < 4; ++k)
        {
            s.counts[k] = 0;
            s.sums[k] = 0.0f;
        }
        CoverageBuffer *const coverage = o->coverage;
        o->budget = 2500000.0f;
        coverageSetCamera(coverage, nullptr);
        coverageSetCamera(coverage, camera);
        coverageReset(coverage);
        coverageSetCamera(coverage, nullptr);
        const i32 n = (o->ty1 - o->ty0) * (o->tx1 - o->tx0);
        for (i32 i = n - 1; i >= 0; --i)
        {
            OccluderElement &e = o->elements[i];
            e.mask[0] = 0;
            e.mask[1] = 0;
            e.count = 0;
            e.head = -1;
        }
        o->used[0] = 0;
        o->used[1] = 0;
        o->linkCount = 0;
        if (!camera)
            return;
        if (++o->permutationIndex == 64)
        {
            o->permutationIndex = 0;
            for (i32 i = 0; i < 64; ++i)
                o->permutation[i] = static_cast<u8>(i);
            for (i32 i = 0; i < 64; ++i)
            {
                const u32 j = g_random.next() & 0x3f;
                const u8 t = o->permutation[i];
                o->permutation[i] = o->permutation[j];
                o->permutation[j] = t;
            }
        }
        const i32 v = o->permutation[o->permutationIndex];
        const double fa = static_cast<double>((v >> 2) & 3) * 0.25;
        const float fc = static_cast<float>(static_cast<double>((v >> 4) & 3) * 0.25);
        o->phase = v & 3;
        const float *const vp = camera->viewportPixels;
        o->inverseHeight = static_cast<float>(q(1.0 / q(static_cast<double>(vp[3]) - vp[2])));
        o->jitter[0] = static_cast<float>(q(q(q(static_cast<double>(vp[1]) - vp[0]) * fa) + vp[0]));
        o->jitter[1] = static_cast<float>(q(q(q(fa + 0.25) * q(static_cast<double>(vp[1]) - vp[0])) + vp[0]));
        o->jitter[2] = static_cast<float>(q(q(q(static_cast<double>(vp[3]) - vp[2]) * fc) + vp[2]));
        o->jitter[3] = static_cast<float>(q(q(q(static_cast<double>(fc) + 0.25) * q(static_cast<double>(vp[3]) - vp[2])) + vp[2]));
    }

    namespace
    {
        void constructOccluders(OccluderState *o, CoverageBuffer *coverage)
        {
            o->coverage = coverage;
            o->elements = nullptr;
            o->owned = nullptr;
            for (float &v : o->jitter)
                v = 0.0f;
            o->budget = 0.0f;
            o->phase = 0;
            o->inverseHeight = 0.0f;
            o->permutationIndex = 0;
            o->tx0 = o->tx1 = o->ty0 = o->ty1 = 0;
            o->scaleX = 0.0f;
            o->scaleY = 0.0f;
            o->writing = 0;
            o->links = nullptr;
            o->linkCapacity = 0;
            o->linkCount = 0;
            o->marksA = nullptr;
            o->marksAWords = 0;
            o->marksA = static_cast<u32 *>(allocate(0));
            o->marksB = nullptr;
            o->marksBWords = 0;
            o->marksB = static_cast<u32 *>(allocate(0));
            polygonConstruct(&o->polygonA);
            polygonConstruct(&o->polygonB);
            o->used[0] = 0;
            o->used[1] = 0;
            for (OccluderRecord &r : o->records)
                std::memset(&r, 0, sizeof(r));
            for (u32 i = 0; i < 64; ++i)
                o->permutation[i] = static_cast<u8>(i);
            o->tx0 = coverage->tx0;
            o->tx1 = coverage->tx1;
            o->ty0 = coverage->ty0;
            o->ty1 = coverage->ty1;
            o->scaleX = coverage->scaleX;
            o->scaleY = coverage->scaleY;
            const i32 n = (o->ty1 - o->ty0) * (o->tx1 - o->tx0);
            if (static_cast<u32>(n * 0x10) < 0xa01)
            {
                o->elements = occluderStaticElements();
                o->owned = nullptr;
            }
            else
            {
                OccluderElement *const block = allocateCounted<OccluderElement>(n, static_cast<u32>(sizeof(OccluderElement)));
                for (i32 k = 0; k < n; ++k)
                {
                    block[k].mask[0] = 0;
                    block[k].mask[1] = 0;
                    block[k].head = -1;
                    block[k].count = 0;
                }
                o->owned = block;
                o->elements = block;
            }
            const u32 words = static_cast<u32>(n + 0x1f) >> 5;
            if (o->marksAWords < words)
            {
                release(o->marksA);
                o->marksA = static_cast<u32 *>(allocate(words * 4));
            }
            o->marksAWords = words;
            if (o->marksBWords < words)
            {
                release(o->marksB);
                o->marksB = static_cast<u32 *>(allocate(words * 4));
            }
            o->marksBWords = words;
            occluderStateUpdate(o, nullptr);
        }

        void destroyOccluders(OccluderState *o)
        {
            releaseWithHeader(o->owned);
            polygonDestroy(&o->polygonB);
            polygonDestroy(&o->polygonA);
            release(o->marksB);
            release(o->marksA);
            releaseWithHeader(o->links);
        }
    }

    void *createCoverageBuffer(i32 width, i32 height, float aspectX, float aspectY)
    {
        CoverageBuffer *const c = static_cast<CoverageBuffer *>(allocate(originalSize<CoverageBuffer>()));   // x86 0x67c
        if (c)
            constructCoverage(c, width, height, aspectX, aspectY);
        return c;
    }

    void destroyCoverageBuffer(void *buffer)
    {
        destroyCoverage(static_cast<CoverageBuffer *>(buffer));
        release(buffer);
    }

    void *createOccluderState(void *coverage)
    {
        OccluderState *const o = static_cast<OccluderState *>(allocate(originalSize<OccluderState>()));   // x86 0x10bc
        if (o)
            constructOccluders(o, static_cast<CoverageBuffer *>(coverage));
        return o;
    }

    void destroyOccluderState(void *state)
    {
        destroyOccluders(static_cast<OccluderState *>(state));
        release(state);
    }

    void setCoverageThreshold(void *coverage, u32 value) { static_cast<CoverageBuffer *>(coverage)->threshold = static_cast<i32>(value); }

    // the query's begin of a camera
    void occluderStateBegin(void *occluders, ImpCamera *camera) { occluderStateUpdate(static_cast<OccluderState *>(occluders), camera); }
}
