// dpvs.dll: the tests against the coverage buffer (a rectangle, a polygon, a point) and the depth hierarchy
// DpvsCoverageTest.cpp
//
// The tests answer "hidden": true when the whole area lies behind what was written.  A rectangle is hidden when every block it touches is full
// (or partial with the pixels it touches covered) and no block of the hierarchy is at least as far as its depth.
// A polygon is scan converted like an occluder (the parity of its edges) and every block it covers is checked: a pixel not
// covered, or a block whose depth plane is nearer than the written depth, makes it visible and records that pixel and its depth.
// The depth planes of what is written or tested come from triangles {x, y, depth}, moved to the conservative corner of a block.
#include "DpvsOcclusion.h"

#include "DpvsLibrary.h"
#include "DpvsMath.h"

#include <cmath>

namespace dpvs
{
    namespace
    {
        inline i32 floorOf(float f) { return floorOfFloat(&f); }
        inline double divide(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::div24(a, b) : a / b; }
        inline u32 bitsOf(float f)
        {
            u32 b;
            std::memcpy(&b, &f, 4);
            return b;
        }
        inline u32 maxSigned(u32 a, u32 b)           // a - ((a - b) >> 31 & (a - b))
        {
            const u32 d = a - b;
            return a - (static_cast<u32>(static_cast<i32>(d) >> 31) & d);
        }
        inline u32 word(const u8 *p)
        {
            u32 w;
            std::memcpy(&w, p, 4);
            return w;
        }
        inline void storeWord(u8 *p, u32 w) { std::memcpy(p, &w, 4); }
    }

    u8 pairBits(u8 v);                           // the table (DpvsCoverage.cpp)

    // ---- the depth hierarchy -----------------------------------------------------------------------------------------------------------------------------------------
    namespace
    {
        // the dirty bits of level i carried to level i + 1 (the rows carried cleared); the top level instead clears its dirty bits and keeps its
        // maximum (the clearing and the maximum belong to the top level only)
        void propagateLevel(DepthHierarchy *h, i32 i)
        {
            if (i != h->levels - 1)
            {
                HierarchyLevel &src = h->level[i];
                HierarchyLevel &dst = h->level[i + 1];
                const i32 dstBytes = (dst.width + 7) >> 3;
                const u32 dstWords = static_cast<u32>(dst.width + 0x1f) >> 5;
                const u32 srcWords = static_cast<u32>(src.width + 0x1f) >> 5;
                u8 *rowBits = src.dirtyRows;
                u32 srcOffset = 0, dstOffset = 0;
                for (i32 row = 0; row < dst.height; row += 4, ++rowBits, srcOffset += srcWords * 0x20, dstOffset += dstWords * 0x10)
                {
                    if (*rowBits == 0)
                        continue;
                    u32 pairs = pairBits(*rowBits);
                    *rowBits = 0;
                    u8 *s = src.dirty + srcOffset;
                    u8 *d = dst.dirty + dstOffset;
                    u32 found = 0, rowBit = 1;
                    for (;;)
                    {
                        if (pairs & 1)
                        {
                            u8 any = 0;
                            for (i32 k = 0; k < dstBytes; ++k)
                            {
                                const u8 *p = s + 2 * k;
                                const u8 b = static_cast<u8>(pairBits(static_cast<u8>(p[srcWords * 4] | p[0])) | (pairBits(static_cast<u8>(p[srcWords * 4 + 1] | p[1])) << 4));
                                any |= b;
                                d[k] |= b;
                            }
                            if (any)
                                found |= rowBit;
                            if (srcWords)
                                std::memset(s, 0, srcWords * 8);
                        }
                        pairs >>= 1;
                        if (pairs == 0)
                            break;
                        d += dstWords * 4;
                        rowBit <<= 1;
                        s += srcWords * 8;
                    }
                    if (found)
                    {
                        h->dirty |= 1u << ((i + 1) & 0x1f);
                        dst.dirtyRows[row >> 3] |= static_cast<u8>(found << (row & 7));
                    }
                }
                return;
            }
            HierarchyLevel &l = h->level[i];
            const u32 bytes = ((static_cast<u32>(l.width + 0x1f) >> 3) & 0x1ffffffcu) * static_cast<u32>(l.height);
            if (bytes)
                std::memset(l.dirty, 0, bytes);
            const u32 rowWords = static_cast<u32>(l.height + 0x1f) >> 5;
            if (rowWords & 0x3fffffffu)
                std::memset(l.dirtyRows, 0, (rowWords & 0x3fffffffu) * 4);
            const u32 *v = l.values;
            u32 m = *v;
            for (i32 k = l.width * l.height - 1; k > 0; --k)
            {
                ++v;
                if (m < *v)
                    m = *v;
            }
            h->maximum = m;
        }

        // the dirty values of level i recomputed from the level below (the base for level 0)
        void refreshLevel(DepthHierarchy *h, i32 i)
        {
            if (i == 0)
                ++statistic(kStatHierarchyBaseRefreshes);
            HierarchyLevel &l = h->level[i];
            const u32 *src;
            i32 srcStride;
            if (i == 0)
            {
                src = h->base;
                srcStride = h->stride;
            }
            else
            {
                src = h->level[i - 1].values;
                srcStride = h->level[i - 1].width;
            }
            const i32 w = l.width;
            const u32 words = static_cast<u32>(w + 0x1f) >> 5;
            const u8 *rowBits = l.dirtyRows;
            if (l.height > 0)
            {
                u32 srcGroup = 0, valueGroup = 0, dirtyGroup = 0;
                for (u32 groups = static_cast<u32>(l.height + 7) >> 3; groups != 0; --groups, ++rowBits)
                {
                    if (*rowBits != 0)
                    {
                        u32 *values = l.values + valueGroup;
                        const u32 *s = src + srcGroup;
                        u8 *dirty = l.dirty + dirtyGroup;
                        for (u32 bits = *rowBits;;)
                        {
                            if (bits & 1)
                            {
                                const i32 bytes = (w + 7) >> 3;
                                const u32 *ps = s;
                                u32 *pv = values;
                                for (i32 k = 0; k < bytes; ++k, ps += 16, pv += 8)
                                {
                                    u32 b = dirty[k];
                                    if (b == 0)
                                        continue;
                                    u32 changed = 0;
                                    u32 bit = 0;
                                    const u32 *a = ps;
                                    const u32 *c = ps + srcStride;
                                    u32 *v = pv;
                                    do
                                    {
                                        if (b & 1)
                                        {
                                            u32 m = maxSigned(a[0], a[1]);
                                            m = maxSigned(m, c[0]);
                                            m = maxSigned(m, c[1]);
                                            if (m != *v)
                                            {
                                                *v = m;
                                                changed |= 1u << (bit & 0x1f);
                                            }
                                        }
                                        ++bit;
                                        a += 2;
                                        c += 2;
                                        ++v;
                                        b >>= 1;
                                    } while (b != 0);
                                    dirty[k] = static_cast<u8>(changed);
                                }
                            }
                            bits >>= 1;
                            if (bits == 0)
                                break;
                            s += srcStride * 2;
                            values += w;
                            dirty += words * 4;
                        }
                    }
                    srcGroup += static_cast<u32>(srcStride) * 0x10;
                    valueGroup += static_cast<u32>(w) * 8;
                    dirtyGroup += words * 0x20;
                }
            }
            propagateLevel(h, i);
            h->dirty &= ~(1u << (i & 0x1f));
        }

        // the dirty levels up to `level` recomputed
        void refreshUpTo(DepthHierarchy *h, i32 level)
        {
            if ((h->dirty & ((1u << ((level + 1) & 0x1f)) - 1u)) == 0)
                return;
            for (i32 i = 0; i <= level; ++i)
                if (h->dirty & (1u << (i & 0x1f)))
                    refreshLevel(h, i);
        }

        // true when a value of the area (inclusive) is at least `depth`, from level `level` down
        bool anyAtLeast(const DepthHierarchy *h, i32 level, i32 x0, i32 y0, i32 x1, i32 y1, u32 depth)
        {
            if (level == 1)
            {
                if (x1 - x0 <= 2 && y1 - y0 <= 2)
                {
                    for (i32 y = y0; y <= y1; ++y)
                    {
                        const u32 *row = h->base + h->stride * y;
                        for (i32 x = x0; x <= x1; ++x)
                            if (depth <= row[x])
                                return true;
                    }
                    return false;
                }
                const HierarchyLevel &l = h->level[0];
                const u32 *pv = l.values + (y0 >> 1) * l.width;
                const u32 *pb = h->base + (y0 & ~1) * h->stride;
                for (i32 ly = y0 >> 1; ly <= (y1 >> 1); ++ly, pv += l.width, pb += h->stride * 2)
                    for (i32 lx = x0 >> 1; lx <= (x1 >> 1); ++lx)
                    {
                        if (depth > pv[lx])
                            continue;
                        const i32 ry = ly * 2;
                        const i32 rx = lx * 2;
                        if (ry >= y0)
                        {
                            if (rx >= x0 && depth <= pb[rx])
                                return true;
                            if (rx + 1 <= x1 && depth <= pb[rx + 1])
                                return true;
                        }
                        if (ry + 1 <= y1)
                        {
                            if (rx >= x0 && depth <= pb[rx + h->stride])
                                return true;
                            if (rx + 1 <= x1 && depth <= pb[rx + h->stride + 1])
                                return true;
                        }
                    }
                return false;
            }
            const HierarchyLevel &l = h->level[level - 1];
            const u32 shift = static_cast<u32>(level) & 0x1f;
            const u32 *pv = l.values + (y0 >> shift) * l.width;
            for (i32 ly = y0 >> shift; ly <= (y1 >> shift); ++ly, pv += l.width)
                for (i32 lx = x0 >> shift; lx <= (x1 >> shift); ++lx)
                {
                    if (depth > pv[lx])
                        continue;
                    i32 sx0 = lx << shift;
                    i32 sx1 = ((lx + 1) << shift) - 1;
                    i32 sy0 = ly << shift;
                    i32 sy1 = ((ly + 1) << shift) - 1;
                    if (sx0 < x0)
                        sx0 = x0;
                    if (sx1 > x1)
                        sx1 = x1;
                    if (sy0 < y0)
                        sy0 = y0;
                    if (sy1 > y1)
                        sy1 = y1;
                    if (anyAtLeast(h, level - 1, sx0, sy0, sx1, sy1, depth))
                        return true;
                }
            return false;
        }
    }

    void hierarchyRefresh(DepthHierarchyHolder *holder, i32 level) { refreshUpTo(holder->hierarchy, level); }

    u32 hierarchyMaximum(DepthHierarchyHolder *holder)
    {
        DepthHierarchy *const h = holder->hierarchy;
        if (h->dirty)
            refreshUpTo(h, h->levels);
        return h->maximum;
    }

    // true when a block of [x0, x1) x [y0, y1) is at least `depth` (float bits compared as integers)
    bool hierarchyAnyAtLeast(DepthHierarchyHolder *holder, i32 x0, i32 y0, i32 x1, i32 y1, u32 depth)
    {
        DepthHierarchy *const h = holder->hierarchy;
        const i32 w = x1 - x0;
        const i32 hgt = y1 - y0;
        const i32 xl = x1 - 1;
        const i32 yl = y1 - 1;
        if (hgt * w <= 0x20)
        {
            for (i32 y = y0; y <= yl; ++y)
            {
                const u32 *row = h->base + h->stride * y;
                for (i32 x = x0; x <= xl; ++x)
                    if (depth <= row[x])
                        return true;
            }
            return false;
        }
        const u32 m = static_cast<u32>(w < hgt ? w : hgt);
        i32 level = -1;
        if (m != 0)
        {
            level = 31;
            while ((m >> level) == 0)
                --level;
        }
        if (level < 1)
            level = 1;
        if (level > h->levels)
            level = h->levels;
        refreshUpTo(h, level);
        return anyAtLeast(h, level, x0, y0, xl, yl, depth);
    }

    // the depth of the buffer when every tile is full (the hierarchy's maximum), else 1
    float coverageFill(CoverageBuffer *c)
    {
        if ((c->ty1 - c->ty0) * (c->tx1 - c->tx0) != c->fullTiles)
            return 1.0f;
        const u32 m = hierarchyMaximum(c->hierarchy);
        float f;
        std::memcpy(&f, &m, 4);
        return f;
    }

    namespace
    {
        // the blocks of [x0, x1) x [y0, y1) that are partial and not full {y << 16 | x}, in the order of the bit words; returns their count
        i32 listPartialBlocks(const BitPlaneHeader *h, u32 *out, i32 x0, i32 y0, i32 x1, i32 y1)
        {
            u32 first = 0xffffffffu << (x0 & 0x1f);
            u32 last = ~(0xffffffffu << (x1 & 0x1f));
            const i32 w0 = x0 >> 5;
            const i32 w1 = (x1 + 0x1f) >> 5;
            if ((x1 & 0x1f) == 0)
                last = 0xffffffffu;
            if (w0 == w1 - 1)
                first &= last;
            i32 n = 0;
            for (i32 w = w0; w < w1; ++w)
            {
                const u32 mask = w == w0 ? first : (w == w1 - 1 ? last : 0xffffffffu);
                i32 index = h->wordsPerRow * y0 + w;
                for (i32 y = y0; y < y1; ++y, index += h->wordsPerRow)
                {
                    u32 bits = ~word(h->full + index * 4) & word(h->partial + index * 4) & mask;
                    while (bits)
                    {
                        const u32 rest = (bits - 1) & bits;
                        const u32 lowest = rest ^ bits;
                        i32 bit = 31;
                        while ((lowest >> bit) == 0)
                            --bit;
                        out[n++] = static_cast<u32>(w * 0x20 + bit) | (static_cast<u32>(y) << 16);
                        bits = rest;
                    }
                }
            }
            return n;
        }
    }

    // true when the rectangle (pixels x0, x1, y0, y1) at `depth` is hidden by what was written
    bool coverageTestRect(CoverageBuffer *c, const i32 *rect, float depthF)
    {
        ++statistic(kStatCoverageRectTests);
        if (c->clean)
            return false;
        const u32 depth = bitsOf(depthF);
        const i32 tiles = (c->ty1 - c->ty0) * (c->tx1 - c->tx0);
        if (tiles == c->fullTiles)
        {
            if (belowOrUnordered(coverageFill(c), depthF))
                return true;
        }
        const i32 bx0 = rect[0] >> 3;
        const i32 by0 = rect[2] >> 3;
        const i32 bx1 = (rect[1] + 7) >> 3;
        const i32 by1 = (rect[3] + 7) >> 3;
        i32 state = 2;
        if (tiles != c->fullTiles)
        {
            if (c->testWritten)
                c->header->full = c->written;
            u32 first = 0xffffffffu << (bx0 & 0x1f);
            u32 last = ~(0xffffffffu << (bx1 & 0x1f));
            const i32 w0 = bx0 >> 5;
            const i32 w1 = (bx1 + 0x1f) >> 5;
            if ((bx1 & 0x1f) == 0)
                last = 0xffffffffu;
            if (w0 == w1 - 1)
                first &= last;
            state = 0;
            const i32 stride = c->header->wordsPerRow;
            for (i32 w = w0; w < w1 && state != 2; ++w)
            {
                const u32 mask = w == w0 ? first : (w == w1 - 1 ? last : 0xffffffffu);
                for (i32 y = by0; y < by1; ++y)
                {
                    const i32 index = stride * y + w;
                    const u32 full = word(c->header->full + index * 4);
                    if ((full & mask) != mask)
                        state = 1;
                    if (((word(c->header->partial + index * 4) | full) & mask) != mask)
                    {
                        state = 2;
                        break;
                    }
                }
            }
            c->header->full = c->full;
            if (state == 2)
                return false;
        }
        if (hierarchyAnyAtLeast(c->hierarchy, bx0, by0, bx1, by1, depth))
            return false;
        if (tiles == c->fullTiles || state != 1)
            return true;
        if (c->testWritten)
            c->header->full = c->written;
        const i32 n = listPartialBlocks(c->header, c->blockList, bx0, by0, bx1, by1);
        c->header->full = c->full;
        for (i32 k = 0; k < n; ++k)
        {
            const u32 key = c->blockList[k];
            const u32 y = key >> 16;
            const u32 x = key & 0x7fff;
            i32 px0 = static_cast<i32>(x * 8);
            if (!(px0 > rect[0]))
                px0 = rect[0];
            i32 px1 = static_cast<i32>(x * 8 + 8);
            if (!(px1 < rect[1]))
                px1 = rect[1];
            i32 py0 = static_cast<i32>(y * 8);
            i32 py1 = static_cast<i32>(y * 8 + 8);
            if (px1 > px0)
            {
                if (!(py0 > rect[2]))
                    py0 = rect[2];
                if (!(py1 < rect[3]))
                    py1 = rect[3];
            }
            ++statistic(kStatRectMaskTests);
            const u8 *below = c->maskBelow[(px0 & 7) + (py0 & 7) * 8];
            const u8 *above = c->maskAbove[((px1 - 1) & 7) + ((py1 - 1) & 7) * 8];
            const u32 mlo = word(below) & word(above);
            const u32 mhi = word(below + 4) & word(above + 4);
            const u32 *block = c->masks + (static_cast<u32>(c->rcx1) * y + x) * 2;
            const u32 lo = block[0] & mlo;
            const u32 hi = block[1] & mhi;
            const bool covered = lo == mlo && hi == mhi;
            statistic(kStatRectMaskCovered) += covered ? 1u : 0u;
            if (!covered)
                return false;
        }
        return true;
    }

    namespace
    {
        // the depth of the planes at block (x, y)
        float planesAt(const DepthPlanes *p, i32 x, i32 y)
        {
            const X87::Rounder q;
            const float fy = static_cast<float>(y);
            const float fx = static_cast<float>(x);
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
            return static_cast<float>(v);
        }

        // the visible pixel found (its position in the camera's units at the centre of the pixel, its depth)
        void recordVisible(CoverageBuffer *c, const u32 mask[2], float depth, i32 tileColumn, i32 tileRow, i32 blockColumn, i32 blockRow)
        {
            i32 bit = -1;
            if (mask[1] != 0)
            {
                bit = 31;
                while ((mask[1] >> bit) == 0)
                    --bit;
                bit += 0x20;
            }
            else if (mask[0] != 0)
            {
                bit = 31;
                while ((mask[0] >> bit) == 0)
                    --bit;
            }
            const X87::Rounder q;
            const i32 x = (bit >> 3) + (blockColumn + tileColumn * 4) * 8;
            const i32 y = (bit & 7) + (blockRow + tileRow * 8) * 8;
            std::memcpy(&c->visiblePoint[2], &depth, 4);
            const float fx = static_cast<float>(q(q(static_cast<double>(x) + 0.5) * c->inverseX));
            std::memcpy(&c->visiblePoint[0], &fx, 4);
            c->visiblePointFound = 1;
            const float fy = static_cast<float>(q(q(static_cast<double>(y) + 0.5) * c->inverseY));
            std::memcpy(&c->visiblePoint[1], &fy, 4);
        }

        inline void blockCoverage(const CoverageBuffer *c, u32 blockColumn, u32 row, u32 &lo, u32 &hi)
        {
            if (c->span->full)
            {
                lo = hi = 0xffffffffu;
                return;
            }
            const u8 *const p = reinterpret_cast<const u8 *>(g_winding) + row + blockColumn * 0xc0;
            lo = static_cast<u32>(p[0x18]) << 8 | static_cast<u32>(p[0x30]) << 16 | static_cast<u32>(p[0x48]) << 24 | p[0];
            hi = static_cast<u32>(p[0x78]) << 8 | static_cast<u32>(p[0x90]) << 16 | static_cast<u32>(p[0xa8]) << 24 | p[0x60];
        }
        inline void clearColumns(i32 start, i32 end)
        {
            const i32 to = end < 4 ? end * 8 + 1 : end * 8;
            for (i32 k = start * 8; k < to; ++k)
            {
                g_winding[k].plane[0][0] = 0;
                g_winding[k].plane[0][1] = 0;
            }
        }
        void fillColumnsTo(i32 to, u32 lo, u32 hi)
        {
            for (i32 k = 0; k < to; ++k)
            {
                g_winding[k].plane[0][0] = lo;
                g_winding[k].plane[0][1] = hi;
            }
        }
    }

    bool coverageScanTile(CoverageBuffer *c, CoverageTile *tile, i32 *from, i32 *to);
    void coverageResolveParity(TileSpan *s, u32 outOr[2], u32 state[2], i32 *start, i32 *end, i32 width);

    // true when the polygon at its depth planes is hidden by what was written; false when a pixel of it is visible (that pixel is recorded)
    bool coverageTestPolygon(CoverageBuffer *c, PolygonBuffer *p)
    {
        probePolygon('T', c, p);
        ++statistic(kStatCoveragePolygonTests);
        statistic(kStatTestedEdges) += static_cast<u32>(p->edgeCount[1] + p->edgeCount[0]);
        c->mode = 0;
        c->visiblePointFound = 0;
        c->occluderFullBlocks = 0;
        c->occluderFullTiles = 0;
        c->occluderBlocks = 0;
        c->rowMask[0] = 0;
        c->rowMask[1] = 0;
        if (!coverageSetupEdges(c, p, true))
            return true;
        i32 start = 0, end = 4;
        bool hidden = true;
        bool touched = false;
        for (i32 row = c->clipTiles[2]; row < c->clipTiles[3]; ++row)
        {
            const i32 rowPixel = row << 6;
            u32 carry[2] = {0, 0};
            for (i32 column = c->clipTiles[0]; column < c->clipTiles[1]; ++column)
            {
                const i32 index = column + c->tx1 * row;
                DPVS::Library::checkConsistency();
                TileSpan *const span = c->span;
                span->mode = 0;
                span->full = 0;
                CoverageTile *const tile = c->tiles + index;
                const i32 columnPixel = column << 5;
                i32 width = c->clip[1] - columnPixel;
                if (width > 0x20)
                    width = 0x20;
                i32 from = 0, to = 0;
                if (coverageScanTile(c, tile, &from, &to))
                {
                    span->from = from;
                    span->to = to;
                    coverageResolveParity(span, c->rowMask, carry, &start, &end, width);
                }
                else
                {
                    if (carry[1] == 0 && carry[0] == 0)
                        continue;
                    if (tile->fullBlocks == 0x20 && !c->depthTest)
                    {
                        const float low = c->planes.low;
                        if (tile->depth < bitsOf(low))
                            continue;
                    }
                    start = 0;
                    end = width < 0x20 ? (width + 7) >> 3 : 4;
                    c->rowMask[0] = carry[0];
                    c->rowMask[1] = carry[1];
                    if (width < 0x20)
                        fillColumnsTo(width, carry[0], carry[1]);
                    else if (!c->depthTest && (carry[1] & carry[0]) == 0xffffffffu)
                    {
                        span->full = 1;
                        span->mode = 2;
                    }
                    else
                        fillColumnsTo(0x20, carry[0], carry[1]);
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
                }
                if (c->rowMask[1] == 0 && c->rowMask[0] == 0)
                {
                    clearColumns(start, end);
                    continue;
                }
                touched = true;
                const i32 first = start;
                const i32 last = end;
                bool found = false;
                if ((tile->flags & 1) == 1)
                {
                    // the tile holds nothing: any pixel covered is visible
                    for (i32 r = 7; r >= 0 && !found; --r)
                    {
                        if (reinterpret_cast<const u8 *>(c->rowMask)[r] == 0)
                            continue;
                        for (i32 k = last - 1; k >= first; --k)
                        {
                            u32 cov[2];
                            blockCoverage(c, static_cast<u32>(k), static_cast<u32>(r), cov[0], cov[1]);
                            if (cov[1] != 0 || cov[0] != 0)
                            {
                                const float d = planesAt(&c->planes, k + column * 4, r + row * 8);
                                recordVisible(c, cov, d, column, row, k, r);
                                found = true;
                                break;
                            }
                        }
                    }
                }
                else
                {
                    const u8 *const fullBits = c->testWritten ? c->written : c->full;
                    ++statistic(kStatCoverageTiles);
                    const u32 low = bitsOf(c->planes.low);
                    i32 base = (rowPixel >> 3) * c->bx1 + (columnPixel >> 3) + c->bx1 * 7;
                    u8 *maskRow = reinterpret_cast<u8 *>(c->masks + (c->tileBlockStep * column + c->tileRowStep * row) * 2) +
                                  ((((static_cast<u32>(c->rx1) << 3) >> 3) * 7) >> 3) * 8;
                    for (i32 r = 7; r >= 0 && !found; --r)
                    {
                        if (reinterpret_cast<const u8 *>(c->rowMask)[r] != 0)
                        {
                            const i32 blockY = r + row * 8;
                            const u32 *depthPtr = c->depth + (c->bx1 * blockY + column * 4 + last) - 1;
                            for (i32 k = last - 1; k >= first; --k, --depthPtr)
                            {
                                const u32 bit = static_cast<u32>(k + base);
                                const u32 *const m = reinterpret_cast<const u32 *>(maskRow + k * 8);
                                bool checkDepth = true;
                                if ((fullBits[bit >> 3] & static_cast<u8>(1u << (bit & 7))) == 0)
                                {
                                    u32 cov[2];
                                    blockCoverage(c, static_cast<u32>(k), static_cast<u32>(r), cov[0], cov[1]);
                                    if (cov[1] == 0 && cov[0] == 0)
                                        checkDepth = false;
                                    else if ((~m[0] & cov[0]) != 0 || (~m[1] & cov[1]) != 0)
                                    {
                                        const u32 open[2] = {~m[0] & cov[0], ~m[1] & cov[1]};
                                        const float d = planesAt(&c->planes, k + column * 4, blockY);
                                        recordVisible(c, open, d, column, row, k, r);
                                        found = true;
                                        break;
                                    }
                                }
                                if (!checkDepth)
                                    continue;
                                const u32 v = *depthPtr;
                                if (low > v)
                                    continue;
                                ++statistic(kStatPolygonTestDepths);
                                const float d = planesAt(&c->planes, k + column * 4, blockY);
                                if (bitsOf(d) > v)
                                    continue;
                                u32 cov[2];
                                blockCoverage(c, static_cast<u32>(k), static_cast<u32>(r), cov[0], cov[1]);
                                if (cov[1] != 0 || cov[0] != 0)
                                {
                                    recordVisible(c, cov, d, column, row, k, r);
                                    found = true;
                                    break;
                                }
                            }
                        }
                        base -= c->bx1;
                        maskRow -= ((static_cast<u32>(c->rx1) << 3) >> 6) * 8;
                    }
                }
                hidden = !found;
                clearColumns(first, last);
                if (!hidden)
                {
                    c->clipValid = 0;
                    return false;
                }
            }
        }
        c->clipValid = 0;
        if (!touched)
            hidden = false;
        return hidden;
    }

    // plane i of the depth planes from a triangle of {x, y, depth} (units of the camera), in block coordinates, moved to the conservative corner
    void coveragePortalPlane(DepthPlanes *p, i32 i, const float *p0, const float *p1, const float *p2)
    {
        const X87::Rounder q;
        const double sx = p->blocksPerUnitX, sy = p->blocksPerUnitY;
        const float A = static_cast<float>(q(q(static_cast<double>(p0[0]) - p1[0]) * sx));
        const float B = static_cast<float>(q(q(static_cast<double>(p0[0]) - p2[0]) * sx));
        const float C = static_cast<float>(q(q(static_cast<double>(p0[1]) - p1[1]) * sy));
        const float D = static_cast<float>(q(q(static_cast<double>(p0[1]) - p2[1]) * sy));
        const float det = static_cast<float>(q(q(static_cast<double>(D) * A) - q(static_cast<double>(C) * B)));
        const float magnitude = std::fabs(det);
        if (belowEqualOrUnordered(magnitude, 1.0))
        {
            p->a[i] = p->mode == 1 ? p->high : p->low;
            p->b[i] = 0.0f;
            p->c[i] = 0.0f;
            p->x0[i] = 0.0f;
            p->y0[i] = 0.0f;
            return;
        }
        const float inverse = static_cast<float>(divide(q, 1.0, det));
        const double third = static_cast<double>(asFloat(kFloatThirdBits));
        float cx = static_cast<float>(q(q(q(q(static_cast<double>(p0[0]) + p1[0]) + p2[0]) * sx) * third));
        float cy = static_cast<float>(q(q(q(q(static_cast<double>(p0[1]) + p2[1]) + p1[1]) * sy) * third));
        const i32 ix = floorOfFloat(&cx);
        const i32 iy = floorOfFloat(&cy);
        const float fix = static_cast<float>(ix);
        p->x0[i] = fix;
        const float fracX = static_cast<float>(q(static_cast<double>(cx) - fix));
        const float fiy = static_cast<float>(iy);
        p->y0[i] = fiy;
        const float fracY = static_cast<float>(q(static_cast<double>(cy) - fiy));
        const float dz1 = static_cast<float>(q(static_cast<double>(p0[2]) - p1[2]));
        const float dz2 = static_cast<float>(q(static_cast<double>(p0[2]) - p2[2]));
        const float b = static_cast<float>(q(q(q(static_cast<double>(dz1) * D) - q(static_cast<double>(dz2) * C)) * inverse));
        const float c = static_cast<float>(q(q(q(static_cast<double>(dz2) * A) - q(static_cast<double>(dz1) * B)) * inverse));
        const float cz = static_cast<float>(q(q(q(static_cast<double>(p1[2]) + p0[2]) + p2[2]) * third));
        float a = static_cast<float>(q(q(static_cast<double>(cz) - q(static_cast<double>(b) * fracX)) - q(static_cast<double>(c) * fracY)));
        if (p->mode == 0)
        {
            if (belowOrUnordered(b, 0.0))
                a = static_cast<float>(q(static_cast<double>(a) + b));
            if (belowOrUnordered(c, 0.0))
                a = static_cast<float>(q(static_cast<double>(a) + c));
        }
        else
        {
            if (!belowEqualOrUnordered(b, 0.0))
                a = static_cast<float>(q(static_cast<double>(a) + b));
            if (!belowEqualOrUnordered(c, 0.0))
                a = static_cast<float>(q(static_cast<double>(a) + c));
        }
        p->a[i] = a;
        p->b[i] = b;
        p->c[i] = c;
    }

    // the depth planes from `count` triangles (36 bytes each)
    void coverageSetPlanes(DepthPlanes *p, i32 mode, const float *triangles, i32 count, float low, float high)
    {
        p->mode = mode;
        p->low = low;
        p->high = high;
        p->count = count;
        if (count == 0)
            return;
        for (i32 i = 0; i < count; ++i, triangles += 9)
            coveragePortalPlane(p, i, triangles, triangles + 3, triangles + 6);
    }

    // true when the pixel (x, y) at `depth` is hidden
    bool coverageTestPoint(CoverageBuffer *c, i32 x, i32 y, u32 depth)
    {
        ++statistic(kStatCoveragePointTests);
        if (c->clean)
            return false;
        const i32 bx = x >> 3, by = y >> 3;
        if (!(depth > c->depth[c->bx1 * by + bx]))
            return false;
        if ((c->ty1 - c->ty0) * (c->tx1 - c->tx0) == c->fullTiles)
            return true;
        const i32 index = c->header->wordsPerRow * by + (bx >> 5);
        const u32 bit = 1u << (bx & 0x1f);
        if (word(c->header->full + index * 4) & bit)
            return true;
        if (!(word(c->header->partial + index * 4) & bit))
            return false;
        const u8 *const block = reinterpret_cast<const u8 *>(c->masks + (c->rcx1 * by + bx) * 2);
        const bool covered = ((block[x & 7] >> (y & 7)) & 1) != 0;
        ++statistic(kStatPointMaskTests);
        statistic(kStatPointMaskCovered) += covered ? 1u : 0u;
        return covered;
    }
}
