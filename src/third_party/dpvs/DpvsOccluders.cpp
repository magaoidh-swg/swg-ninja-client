// dpvs.dll: the occluders of a query: their selection, their records, their deferred writing into the
// coverage buffer, the object test against the buffer
// DpvsOccluders.cpp
//
// A visible object with Object::set(17) (an occluder) is offered to the occluder state after its visibility test: an object whose estimated
// benefit beats half its cost is always taken, the others now and then (a random sample weighted by the budget and the cost, only when their
// depth range falls into the quarter of the depth range sampled this frame).  A taken occluder gets one of 64 records {bit, object, camera, pixel rectangle,
// depth range, tiles} and its bit in the occluder element of every tile it covers -- it is NOT written yet.  The tests write the pending occluders of the tiles
// they need, nearest first (the object's write model gives its silhouette and depth planes, coverageWritePolygon writes it), and every object found hidden
// adds to the benefit estimate of the occluders of its tiles.
#include "DpvsOcclusion.h"

#include "DpvsDatabase.h"
#include "DpvsLibrary.h"
#include "DpvsMath.h"
#include "DpvsVisibility.h"

#include <cmath>

namespace dpvs
{
    namespace
    {
        inline double divide(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::div24(a, b) : a / b; }
        inline i32 floorOf(float f) { return floorOfFloat(&f); }
        inline i32 ceilingOf(float f) { return ceilingOfFloat(&f); }
        inline u32 bitsOf(float f)
        {
            u32 b;
            std::memcpy(&b, &f, 4);
            return b;
        }
        template <typename T> void releaseWithHeader(T *p)
        {
            if (p)
                release(reinterpret_cast<u8 *>(p) - 0x10);
        }

    }

    float *queryStatisticsArea();

    // ---- the object's occluder bookkeeping (ImpObject +0x78 .. +0x8f) ------------------------------------------------------------------------------------------------
    // the write cost estimate (+0x18) moved toward a new cost
    void objectUpdateWriteCost(ImpObject *o, float cost)
    {
        const X87::Rounder q;
        o->writeCost = static_cast<float>(q(q(static_cast<double>(cost) * 0.25) + q(static_cast<double>(o->writeCost) * 0.75)));
    }

    // true when the object is worth writing as an occluder this frame (its benefit estimate against half its write cost); `refresh` restarts the estimate
    // when the object was not seen for more than a frame
    bool objectWorthWriting(ImpObject *o, bool refresh)
    {
        const i32 frame = objectFrame(o);
        if (frame - objectLastFrame(o) > 1)
        {
            o->flags = (((refresh ? 1u : 0u) & 1u) | 0x2000000u) << 1 | (o->flags & 0x87fffffdu);
            objectAverage(o) = 0.0f;
        }
        objectLastFrame(o) = frame;
        if ((o->flags & 2) == 0 && !g_firstFrames)
        {
            const X87::Rounder q;
            const double t = q(q(q(1.0 - 0.5) * objectAverage(o)) + q(0.5 * objectBenefit(o)));
            const double half = q(static_cast<double>(o->writeCost) * 0.5);
            if (!belowEqualOrUnordered(half, t))
                return false;
        }
        o->flags &= 0xfffffffdu;
        objectWrittenFrame(o) = frame;
        return true;
    }

    // the silhouette of the object's write model seen by the camera (Model slot 7)
    bool objectWriteSilhouette(ImpObject *o, PolygonBuffer *p, float *range, ImpCamera *camera)
    {
        ImpModel *const model = o->writeModel;
        const Matrix3x4 *const m = objectToCamera(o, camera);
        return model->vtable->slot7(model, p, range, m, camera);
    }

    // the screen rectangle of the object's write model, clipped to the view's viewport
    bool objectWriteRect(ImpObject *o, float rect[4])
    {
        if (!boxModelScreenRect(o->writeModel, rect))
            return false;
        const float *const v = g_view.viewport;
        bool ok = false;
        if (belowEqualOrUnordered(rect[0], v[0]))
            rect[0] = v[0];
        if (!belowOrUnordered(rect[1], v[1]))
            rect[1] = v[1];
        if (!belowEqualOrUnordered(rect[1], rect[0]))
        {
            if (belowEqualOrUnordered(rect[2], v[2]))
                rect[2] = v[2];
            if (!belowOrUnordered(rect[3], v[3]))
                rect[3] = v[3];
            ok = !belowEqualOrUnordered(rect[3], rect[2]);
        }
        g_view.flags |= 0x8010;
        return ok;
    }

    // the depth range of the object's test model box into the view (+0x24 / +0x28)
    void objectDepthRange()
    {
        ImpObject *const o = g_view.object;
        ImpCamera *const camera = g_view.camera;
        g_view.flags |= 0x10;
        const Matrix3x4 *const box = modelBox(o->model);
        const Matrix3x4 *const m = objectToCamera(o, camera);
        depthRangeOfBox(viewDepth(), *m, camera, *box);
    }

    namespace
    {
        // the benefit of the occluders that hid an object: `value` spread over the area's tiles, into the first link of each
        void addBenefit(OccluderState *o, const i32 tiles[4], float value)
        {
            const X87::Rounder q;
            const i32 area = (tiles[1] - tiles[0]) * (tiles[3] - tiles[2]);
            const float share = static_cast<float>(divide(q, value, static_cast<double>(area)));
            OccluderLink *const links = o->links;
            for (i32 y = tiles[2]; y < tiles[3]; ++y)
                for (i32 x = tiles[0]; x < tiles[1]; ++x)
                {
                    const i32 head = o->elements[o->tx1 * y + x].head;
                    if (head != -1)
                        links[head].value = static_cast<float>(q(static_cast<double>(share) + links[head].value));
                }
        }

        // a record's bit removed from the elements of its tiles
        void removeRecordBits(OccluderState *o, const i32 tiles[4], u32 lo, u32 hi)
        {
            const i32 stride = o->tx1;
            OccluderElement *row = o->elements + (tiles[2] * stride + tiles[0]);
            for (i32 n = tiles[3] - tiles[2]; n > 0; --n, row += stride)
                for (i32 k = 0; k < tiles[1] - tiles[0]; ++k)
                {
                    row[k].mask[0] &= ~lo;
                    row[k].mask[1] &= ~hi;
                }
        }

        // the chain of an element's links folded into the objects' gain (and the full tiles): each link gives value / count, the
        // count decreasing, the sum running along the chain
        i32 foldLinks(OccluderState *o, OccluderElement &e)
        {
            if (e.count == 0)
                return 0;
            const X87::Rounder q;
            double sum = 0.0;
            i32 n = 0;
            i32 index = e.head;
            do
            {
                const OccluderLink &link = o->links[index];
                const i32 count = e.count;
                ++n;
                e.count = count - 1;
                sum = q(sum + divide(q, link.value, static_cast<double>(count)));
                objectGain(link.object) = static_cast<float>(q(sum + objectGain(link.object)));
                index = link.next;
            } while (index != -1);
            e.head = index;
            return n;
        }

        // the links exactly `capacity` long (the old ones kept)
        void reserveLinks(OccluderState *o, i32 capacity)
        {
            if (o->linkCapacity == capacity)
                return;
            OccluderLink *fresh = nullptr;
            if (capacity > 0)
            {
                u32 *const block = static_cast<u32 *>(allocate(static_cast<u32>(capacity) * originalSize<OccluderLink>() + 0x10));
                block[0] = static_cast<u32>(capacity);
                fresh = reinterpret_cast<OccluderLink *>(block + 4);
                for (i32 k = 0; k < capacity; ++k)
                {
                    fresh[k].object = nullptr;
                    fresh[k].value = 0.0f;
                    fresh[k].next = 0;
                }
                if (o->links && o->linkCapacity > 0)
                {
                    const i32 keep = capacity < o->linkCapacity ? capacity : o->linkCapacity;
                    for (i32 k = 0; k < keep; ++k)
                        fresh[k] = o->links[k];
                }
            }
            releaseWithHeader(o->links);
            o->links = fresh;
            o->linkCapacity = capacity;
        }

        // the pending occluders of a test, nearest first: {record, far depth}
        struct Pending
        {
            i32 record;
            float depth;
        };
        inline void swap(Pending &a, Pending &b)
        {
            const Pending t = a;
            a = b;
            b = t;
        }
        void insertionSort(Pending *list, i32 n)
        {
            for (i32 k = 1; k < n; ++k)
            {
                if (belowEqualOrUnordered(list[k - 1].depth, list[k].depth))
                    continue;
                const Pending t = list[k];
                i32 j = k;
                for (; j != 0; --j)
                {
                    if (belowEqualOrUnordered(list[j - 1].depth, t.depth))
                        break;
                    list[j] = list[j - 1];
                }
                list[j] = t;
            }
        }
        // the partition step of on [lo, hi): median of three to hi - 1, then the scan; returns the pivot's place
        i32 partition(Pending *list, i32 lo, i32 hi)
        {
            i32 small = lo, large = hi - 2;
            if (!belowEqualOrUnordered(list[lo].depth, list[hi - 2].depth))
            {
                small = hi - 2;
                large = lo;
            }
            i32 middle = static_cast<i32>(static_cast<u32>(lo + hi) >> 1);
            if (!belowEqualOrUnordered(list[small].depth, list[middle].depth))
                middle = small;
            if (!belowEqualOrUnordered(list[middle].depth, list[large].depth))
                middle = large;
            swap(list[middle], list[hi - 1]);
            const float pivot = list[hi - 1].depth;
            i32 i = lo - 1, j = hi - 1;
            if (i < j)
                for (;;)
                {
                    do
                        ++i;
                    while (belowOrUnordered(list[i].depth, pivot));
                    do
                        --j;
                    while (!belowEqualOrUnordered(list[j].depth, pivot));
                    swap(list[i], list[j]);
                    if (!(i < j))
                        break;
                }
            // the last exchange undone, the pivot put at i
            const Pending atJ = list[j];
            list[j] = list[i];
            list[i] = list[hi - 1];
            list[hi - 1] = atJ;
            return i;
        }
        void quickSort(Pending *list, i32 lo, i32 hi)
        {
            for (;;)
            {
                if (hi - lo <= 15)
                {
                    insertionSort(list + lo, hi - lo);
                    return;
                }
                const i32 i = partition(list, lo, hi);
                if (i - lo > 1)
                    quickSort(list, lo, i);
                if (hi - i - 1 <= 1)
                    return;
                lo = i + 1;
            }
        }
        void sortPending(Pending *list, i32 n)
        {
            if (n <= 15)
            {
                insertionSort(list, n);
                return;
            }
            const i32 i = partition(list, 0, n);
            if (i > 1)
                quickSort(list, 0, i);
            if (n - i - 1 > 1)
                quickSort(list, i + 1, n);
        }
    }

    // the end of a query: the links of every element folded into the objects' gain
    void occluderStateEnd(void *state)
    {
        OccluderState *const o = static_cast<OccluderState *>(state);
        const i32 n = (o->ty1 - o->ty0) * (o->tx1 - o->tx0);
        for (i32 i = 0; i < n; ++i)
        {
            OccluderElement &e = o->elements[i];
            if (e.count != 0)
                foldLinks(o, e);
        }
    }

    // the pending occluders of the tiles `tiles` (and, with `clip`, overlapping the pixel rectangle) not farther than `depth` written into the
    // coverage buffer, nearest first (8 at most inside the full-screen pass); true when one was written
    bool occluderRasterize(OccluderState *o, const i32 *tiles, const i32 *pixels, float depth, bool clip)
    {
        if ((o->used[1] == 0 && o->used[0] == 0) || (tiles[3] - tiles[2]) * (tiles[1] - tiles[0]) == 0)
            return false;
        ++statistic(kStatOccluderRasterizeCalls);
        CoverageBuffer *const c = o->coverage;
        OccluderElement *const elements = o->elements;
        if ((c->ty1 - c->ty0) * (c->tx1 - c->tx0) == c->fullTiles)
        {
            for (i32 i = 0; i < (o->tx1 - o->tx0) * (o->ty1 - o->ty0); ++i)
            {
                elements[i].mask[0] = 0;
                elements[i].mask[1] = 0;
            }
            o->used[0] = 0;
            o->used[1] = 0;
            return false;
        }
        Pending list[130];
        i32 count = 0;
        u32 taken[2] = {0, 0};
        u32 seen[2] = {0, 0};
        u32 skipped[2] = {0, 0};
        bool wrote = false;
        for (i32 y = tiles[2]; y < tiles[3]; ++y)
            for (i32 x = tiles[0]; x < tiles[1]; ++x)
            {
                OccluderElement &e = elements[o->tx1 * y + x];
                if (e.mask[0] == 0 && e.mask[1] == 0)
                    continue;
                i32 records[64];
                i32 n = 0;
                for (u32 bits = ~seen[0] & e.mask[0]; bits;)
                {
                    const u32 rest = (bits - 1) & bits;
                    const u32 lowest = bits ^ rest;
                    i32 b = 31;
                    while ((lowest >> b) == 0)
                        --b;
                    records[n++] = b;
                    bits = rest;
                }
                for (u32 bits = ~seen[1] & e.mask[1]; bits;)
                {
                    const u32 rest = (bits - 1) & bits;
                    const u32 lowest = rest ^ bits;
                    i32 b = 31;
                    while ((lowest >> b) == 0)
                        --b;
                    records[n++] = b + 0x20;
                    bits = rest;
                }
                for (i32 k = 0; k < n; ++k)
                {
                    ++statistic(kStatOccluderRecordsConsidered);
                    const OccluderRecord &r = o->records[records[k]];
                    if (!belowEqualOrUnordered(r.depth[1], depth))
                        continue;
                    if (clip)
                    {
                        const i32 x0 = pixels[0] > r.x0 ? pixels[0] : r.x0;
                        const i32 x1 = pixels[1] < r.x1 ? pixels[1] : r.x1;
                        if (x1 <= x0)
                            continue;
                        const i32 y0 = pixels[2] > r.y0 ? pixels[2] : r.y0;
                        const i32 y1 = pixels[3] < r.y1 ? pixels[3] : r.y1;
                        if (!(y1 > y0))
                            continue;
                    }
                    taken[0] |= r.mask[0];
                    taken[1] |= r.mask[1];
                    list[count].record = records[k];
                    list[count].depth = r.depth[1];
                    ++count;
                }
                seen[0] |= e.mask[0];
                seen[1] |= e.mask[1];
                if (seen[0] == o->used[0] && seen[1] == o->used[1])
                    break;
            }
        if (count == 0)
            return false;
        if (count > 1)
            sortPending(list, count);
        i32 limit = count;
        if (o->writing && count > 8)
            limit = 8;
        i32 written = 0;
        for (i32 k = 0; k < count; ++k)
        {
            OccluderRecord &r = o->records[list[k].record];
            if (written >= limit)
            {
                ++statistic(kStatOccludersOverLimit);
                skipped[0] |= r.mask[0];
                skipped[1] |= r.mask[1];
                continue;
            }
            g_view.flags &= 0xfffffffeu;
            PolygonBuffer *const p = &o->polygonB;
            p->vertexCount = 0;
            p->edgeCount[0] = 0;
            p->edgeCount[1] = 0;
            p->depthTriangleCount = 0;
            if (!objectWriteSilhouette(r.object, p, r.depth, r.camera) || p->vertexCount == 0)
            {
                ++statistic(kStatOccluderSilhouettesFailed);
                removeRecordBits(o, &r.tx0, r.mask[0], r.mask[1]);
                g_view.flags |= 1;
                continue;
            }
            ++written;
            coverageSetPlanes(&c->planes, 1, reinterpret_cast<const float *>(p->depthTriangles), static_cast<i32>(p->depthTriangleCount), r.depth[0], r.depth[1]);
            coverageSetCamera(c, r.camera);
            coverageSetClip(c, &r.x0);
            ++statistic(kStatOccludersWritten);
            const bool ok = coverageWritePolygon(c, p, &o->marksA, &o->marksB);
            objectUpdateWriteCost(r.object, static_cast<float>(c->budget + 4500 + (p->edgeCount[1] + p->edgeCount[0]) * 550));
            g_view.flags |= 1;
            if (!ok)
            {
                ++statistic(kStatOccluderWritesFailed);
                removeRecordBits(o, &r.tx0, r.mask[0], r.mask[1]);
            }
            else
            {
                wrote = true;
                const i32 need = (r.ty1 - r.ty0) * (r.tx1 - r.tx0) + o->linkCount;
                if (o->linkCapacity < need)
                    reserveLinks(o, ((need * 0xb) >> 3) + 0x20);
                for (i32 y = r.ty0; y < r.ty1; ++y)
                    for (i32 x = r.tx0; x < r.tx1; ++x)
                    {
                        const u32 index = static_cast<u32>(o->tx1 * y + x);
                        OccluderElement &e = elements[index];
                        const u32 word = index >> 5, bit = index & 0x1f;
                        if ((o->marksB[word] >> bit) & 1)
                            statistic(kStatOccluderLinksFolded) += static_cast<u32>(foldLinks(o, e));
                        if ((o->marksA[word] >> bit) & 1)
                        {
                            OccluderLink &l = o->links[o->linkCount];
                            l.object = r.object;
                            l.value = 0.0f;
                            l.next = e.head;
                            e.head = o->linkCount++;
                            ++e.count;
                        }
                        e.mask[0] &= ~r.mask[0];
                        e.mask[1] &= ~r.mask[1];
                    }
            }
            if (g_debugFlags & 0x10)
                unimplemented(0x61a2e60f, "the debug drawing of a written occluder (the library's debug flags; never set by the client)");
        }
        const u32 doneLo = ~skipped[0] & taken[0];
        const u32 doneHi = taken[1] & ~skipped[1];
        if (doneHi != 0 || doneLo != 0)
        {
            o->used[0] &= ~doneLo;
            o->used[1] &= ~doneHi;
        }
        return wrote;
    }

    // the visible object g_view.object offered as an occluder
    void occluderWrite(void *state)
    {
        OccluderState *const o = static_cast<OccluderState *>(state);
        ImpObject *const obj = g_view.object;
        CoverageBuffer *const c = o->coverage;
        if ((c->ty1 - c->ty0) * (c->tx1 - c->tx0) == c->fullTiles)
            return;
        if (!((obj->flags >> 17) & 1))
            return;
        float rect[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        objectDepthRange();
        float nearest = viewDepth()[0];
        float farthest = viewDepth()[1];
        if (belowOrUnordered(farthest, 0.0))
            return;
        if (!belowEqualOrUnordered(nearest, 1.0))
            return;
        if (belowEqualOrUnordered(nearest, 0.0))
            nearest = 0.0f;
        if (!belowOrUnordered(farthest, 1.0))
            farthest = 1.0f;
        const X87::Rounder q;
        float *const stats = queryStatisticsArea();
        float *const smooth = stats;
        i32 *const counts = reinterpret_cast<i32 *>(stats + 5);
        float *const sums = stats + 9;
        {
            i32 k = 1;
            while (k < 5 && !belowOrUnordered(nearest, smooth[k]))
                ++k;
            for (; k < 5; ++k)
            {
                ++counts[k - 1];
                sums[k - 1] = static_cast<float>(q(static_cast<double>(nearest) + sums[k - 1]));
                if (belowOrUnordered(farthest, smooth[k]))
                    break;
            }
        }
        if (!objectWorthWriting(obj, true))
        {
            if (belowEqualOrUnordered(o->budget, 0.0))
                return;
            const i32 phase = o->phase;
            if (!belowEqualOrUnordered(nearest, smooth[phase + 1]))
                return;
            if (belowOrUnordered(farthest, smooth[phase]))
                return;
            double t = equalOrUnordered(obj->writeCost, 0.0) ? 0.0 : divide(q, 1.0, obj->writeCost);
            t = q(t * o->budget);
            if (!belowEqualOrUnordered(t, 1.0))
                t = 1.0;
            const float t2 = static_cast<float>(q(t * t));
            if (!belowEqualOrUnordered(g_random.nextUnit(), t2))
                return;
            if (belowOrUnordered(t2, asFloat(kFloat0_04Bits)))
                return;
            if (!objectWriteRect(obj, rect))
                return;
            const float *const j = o->jitter;
            const float x0 = belowEqualOrUnordered(rect[0], j[0]) ? j[0] : rect[0];
            const float x1 = belowOrUnordered(rect[1], j[1]) ? rect[1] : j[1];
            if (belowEqualOrUnordered(x1, x0))
                return;
            const float y0 = belowEqualOrUnordered(rect[2], j[2]) ? j[2] : rect[2];
            const float y1 = belowOrUnordered(rect[3], j[3]) ? rect[3] : j[3];
            if (belowEqualOrUnordered(y1, y0))
                return;
            if (static_cast<u32>(objectFrame(obj) - objectWrittenFrame(obj)) <= 16)
            {
                const double area = q(q(static_cast<double>(rect[3]) - rect[2]) * q(static_cast<double>(rect[1]) - rect[0]));
                double v = equalOrUnordered(area, 0.0) ? 0.0 : divide(q, 1.0, q(area * 4.0));
                float vf = static_cast<float>(q(v * q(q(static_cast<double>(j[3]) - j[2]) * q(static_cast<double>(j[1]) - j[0]))));
                if (!belowEqualOrUnordered(vf, 1.0))
                    vf = 1.0f;
                if (!belowEqualOrUnordered(g_random.nextUnit(), vf))
                    return;
            }
            objectWrittenFrame(obj) = objectFrame(obj);
            o->budget = static_cast<float>(q(static_cast<double>(o->budget) - obj->writeCost));
            if (belowOrUnordered(o->budget, 0.0))
                o->budget = 0.0f;
        }
        else if (!objectWriteRect(obj, rect))
            return;
        if ((o->used[1] & o->used[0]) == 0xffffffffu)
        {
            o->writing = 1;
            const i32 none[4] = {0, 0, 0, 0};
            occluderRasterize(o, &o->tx0, none, viewDepth()[0], false);
            ++statistic(kStatOccluderRecordFlushes);
            if ((o->used[1] & o->used[0]) == 0xffffffffu)
            {
                occluderRasterize(o, &o->tx0, none, asFloat(kFloatMaxBits), false);
                ++statistic(kStatOccluderRecordFlushesAll);
            }
            o->writing = 0;
        }
        ++statistic(kStatOccludersAdded);
        const u32 freeLo = ~o->used[0];
        const u32 freeHi = ~o->used[1];
        const u32 borrow = freeLo == 0 ? freeHi - 1 : freeHi;
        const u32 bitLo = ((freeLo - 1) & freeLo) ^ freeLo;
        const u32 bitHi = (borrow & freeHi) ^ freeHi;
        o->used[0] |= bitLo;
        o->used[1] |= bitHi;
        i32 index = -1;
        if (bitHi != 0)
        {
            index = 31;
            while ((bitHi >> index) == 0)
                --index;
            index += 0x20;
        }
        else if (bitLo != 0)
        {
            index = 31;
            while ((bitLo >> index) == 0)
                --index;
        }
        OccluderRecord &r = o->records[index];
        r.mask[1] = bitHi;
        r.mask[0] = bitLo;
        r.object = obj;
        r.camera = g_view.camera;
        r.depth[0] = viewDepth()[0];
        r.depth[1] = viewDepth()[1];
        r.x0 = floorOf(static_cast<float>(q(static_cast<double>(rect[0]) * o->scaleX)));
        r.y0 = floorOf(static_cast<float>(q(static_cast<double>(rect[2]) * o->scaleY)));
        r.x1 = ceilingOf(static_cast<float>(q(static_cast<double>(rect[1]) * o->scaleX)));
        r.y1 = ceilingOf(static_cast<float>(q(static_cast<double>(rect[3]) * o->scaleY)));
        r.tx0 = r.x0 >> 5;
        r.ty0 = r.y0 >> 6;
        r.tx1 = (r.x1 + 0x1f) >> 5;
        r.ty1 = (r.y1 + 0x3f) >> 6;
        for (i32 y = r.ty0; y < r.ty1; ++y)
            for (i32 x = r.tx0; x < r.tx1; ++x)
            {
                OccluderElement &e = o->elements[o->tx1 * y + x];
                e.mask[0] |= r.mask[0];
                e.mask[1] |= r.mask[1];
            }
    }

    // true when the point {x, y (camera units), depth} is hidden (the pending occluders of its tile written first when needed)
    bool occluderTestPoint(OccluderState *o, const float point[3])
    {
        ++statistic(kStatOccluderPointTests);
        const X87::Rounder q;
        const i32 x = truncateBits(static_cast<float>(q(static_cast<double>(o->scaleX) * point[0])));
        const i32 y = truncateBits(static_cast<float>(q(static_cast<double>(o->scaleY) * point[1])));
        const u32 depth = bitsOf(point[2]);
        if (coverageTestPoint(o->coverage, x, y, depth))
            return true;
        if ((o->used[1] != 0 || o->used[0] != 0) && (g_view.flags & 0x4000) == 0x4000)
        {
            const i32 tiles[4] = {static_cast<i32>(static_cast<u32>(x) >> 5), static_cast<i32>(static_cast<u32>(x) >> 5) + 1,
                                  static_cast<i32>(static_cast<u32>(y) >> 6), static_cast<i32>(static_cast<u32>(y) >> 6) + 1};
            const i32 pixels[4] = {x, x + 1, y, y + 1};
            if (occluderRasterize(o, tiles, pixels, point[2], true) && coverageTestPoint(o->coverage, x, y, depth))
                return true;
        }
        return false;
    }

    // true when the object g_view.object is hidden by the occluders: its screen rectangle against the buffer, then (the pending occluders of its tiles
    // written) again, then its test model's silhouette at its depth planes (Model slot 6) pixel by pixel; a hidden object's area adds to the benefit of the
    // occluders of its tiles
    bool occluderTestObject(OccluderState *o)
    {
        ImpObject *const obj = g_view.object;
        ++statistic(kStatOccluderObjectTests);
        g_view.flags &= 0xfffffff7u;
        ImpCamera *const camera = g_view.camera;
        bool whole = true;
        float rect[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        if (!objectScreenRect(obj, rect))
            return true;
        if (!belowOrUnordered(viewDepth()[0], 1.0))
        {
            ++statistic(kStatOccluderTestsOutOfRange);
            return true;
        }
        CoverageBuffer *const c = o->coverage;
        const X87::Rounder q;
        if ((obj->flags >> 9) & 1)
        {
            if ((g_view.flags & 0x2000) == 0x2000 && !belowEqualOrUnordered(g_view.coverage[0], q(static_cast<double>(rect[1]) - rect[0])) &&
                !belowEqualOrUnordered(g_view.coverage[1], q(static_cast<double>(rect[3]) - rect[2])))
                return true;
            c->testWritten = (g_view.flags & 0x1000) == 0x1000 ? 1 : 0;
        }
        const float *const v = g_view.viewport;
        const auto clampToView = [&](float r[4]) {
            if (belowEqualOrUnordered(r[0], v[0]))
                r[0] = v[0];
            if (!belowOrUnordered(r[1], v[1]))
                r[1] = v[1];
            if (belowEqualOrUnordered(r[1], r[0]))
                return false;
            if (belowEqualOrUnordered(r[2], v[2]))
                r[2] = v[2];
            if (!belowOrUnordered(r[3], v[3]))
                r[3] = v[3];
            return !belowEqualOrUnordered(r[3], r[2]);
        };
        if (!clampToView(rect))
        {
            g_view.flags |= 0x8000;
            c->testWritten = 0;
            return true;
        }
        i32 pixels[4];
        i32 tiles[4];
        const auto toPixels = [&]() {
            pixels[0] = floorOf(static_cast<float>(q(static_cast<double>(rect[0]) * o->scaleX)));
            pixels[2] = floorOf(static_cast<float>(q(static_cast<double>(rect[2]) * o->scaleY)));
            pixels[1] = ceilingOf(static_cast<float>(q(static_cast<double>(rect[1]) * o->scaleX)));
            pixels[3] = ceilingOf(static_cast<float>(q(static_cast<double>(rect[3]) * o->scaleY)));
            tiles[0] = pixels[0] >> 5;
            tiles[3] = (pixels[3] + 0x3f) >> 6;
            tiles[2] = pixels[2] >> 6;
            tiles[1] = (pixels[1] + 0x1f) >> 5;
        };
        toPixels();
        const float nearest = viewDepth()[0];
        bool hidden = false;
        if (coverageTestRect(c, pixels, nearest))
            hidden = true;
        else if ((g_view.flags & 0x4000) == 0x4000 && (o->used[1] != 0 || o->used[0] != 0) && occluderRasterize(o, tiles, pixels, nearest, true) &&
                 coverageTestRect(c, pixels, nearest))
            hidden = true;
        else
        {
            PolygonBuffer *const p = &o->polygonA;
            p->vertexCount = 0;
            p->edgeCount[0] = 0;
            p->edgeCount[1] = 0;
            p->depthTriangleCount = 0;
            if (!obj->model->vtable->slot6(obj->model, p))
            {
                c->testWritten = 0;
                return false;
            }
            polygonBounds(p, rect);
            if (!clampToView(rect))
            {
                g_view.flags |= 0x8000;
                hidden = true;
                whole = false;
            }
            else
            {
                toPixels();
                if (pixels[0] + 2 < pixels[1] && pixels[2] + 2 < pixels[3])
                {
                    coverageSetPlanes(&c->planes, 0, reinterpret_cast<const float *>(p->depthTriangles), static_cast<i32>(p->depthTriangleCount), viewDepth()[0], viewDepth()[1]);
                    coverageSetCamera(c, camera);
                    coverageSetClip(c, pixels);
                    hidden = coverageTestPolygon(c, p);
                    std::memcpy(&g_view.visiblePoint[0], &c->visiblePoint[0], 12);
                    if (c->visiblePointFound)
                        g_view.flags |= 8;
                }
                else
                    hidden = false;
            }
            if (g_debugFlags & 0x100)
                unimplemented(0x61a2d703, "the debug drawing of a tested silhouette (the library's debug flags; never set by the client)");
            if (!hidden || !whole)
            {
                c->testWritten = 0;
                return hidden;
            }
        }
        const double area = q(q(q(static_cast<double>(rect[3]) - rect[2]) * q(static_cast<double>(rect[1]) - rect[0])) * 8.0);
        addBenefit(o, tiles, static_cast<float>(q(q(q(static_cast<double>(obj->writeCost) * asFloat(kWriteCostWeightBits)) + area) + obj->cost)));
        c->testWritten = 0;
        return hidden;
    }

    // true when the polygon (points {x, y pixels, depth 0 .. 1}) is hidden: its box against the buffer, then (the pending occluders of its tiles written)
    // again, then the polygon itself at the plane of three of its points; a hidden polygon gives `value` to the occluders of its tiles
    bool occluderTestPolygon(OccluderState *o, const float *points, i32 n, float value)
    {
        ++statistic(kStatOccluderPolygonTests);
        g_view.flags &= 0xfffffff7u;
        ImpCamera *const camera = g_view.camera;
        float minX = points[0], maxX = points[0], minY = points[1];
        float maxY = points[1];
        float minZ = points[2], maxZ = points[2];
        for (i32 k = 1; k < n; ++k)
        {
            const float *const p = points + 3 * k;
            if (belowOrUnordered(p[0], minX))
                minX = p[0];
            if (!belowEqualOrUnordered(p[0], maxX))
                maxX = p[0];
            if (belowOrUnordered(p[1], minY))
                minY = p[1];
            if (!belowEqualOrUnordered(p[1], maxY))
                maxY = p[1];
            if (!belowOrUnordered(minZ, p[2]))
                minZ = p[2];
            if (belowEqualOrUnordered(maxZ, p[2]))
                maxZ = p[2];
        }
        if (belowOrUnordered(maxZ, 0.0) || !belowOrUnordered(minZ, 1.0))
        {
            ++statistic(kStatOccluderTestsOutOfRange);
            return true;
        }
        if (belowEqualOrUnordered(minZ, 0.0))
            minZ = 0.0f;
        if (!belowOrUnordered(maxZ, 1.0))
            maxZ = 1.0f;
        const X87::Rounder q;
        float rect[4] = {minX, static_cast<float>(q(static_cast<double>(maxX) + 1.0)), minY, static_cast<float>(q(static_cast<double>(maxY) + 1.0))};
        const float *const v = g_view.viewport;
        if (belowEqualOrUnordered(rect[0], v[0]))
            rect[0] = v[0];
        if (!belowOrUnordered(rect[1], v[1]))
            rect[1] = v[1];
        if (belowEqualOrUnordered(rect[1], rect[0]))
            return true;
        if (belowEqualOrUnordered(rect[2], v[2]))
            rect[2] = v[2];
        if (!belowOrUnordered(rect[3], v[3]))
            rect[3] = v[3];
        if (belowEqualOrUnordered(rect[3], rect[2]))
            return true;
        g_view.flags |= 0x8000;
        i32 pixels[4];
        pixels[0] = floorOf(static_cast<float>(q(static_cast<double>(rect[0]) * o->scaleX)));
        pixels[2] = floorOf(static_cast<float>(q(static_cast<double>(rect[2]) * o->scaleY)));
        pixels[1] = ceilingOf(static_cast<float>(q(static_cast<double>(rect[1]) * o->scaleX)));
        pixels[3] = ceilingOf(static_cast<float>(q(static_cast<double>(rect[3]) * o->scaleY)));
        const i32 tiles[4] = {pixels[0] >> 5, (pixels[1] + 0x1f) >> 5, pixels[2] >> 6, (pixels[3] + 0x3f) >> 6};
        CoverageBuffer *const c = o->coverage;
        bool hidden;
        if (coverageTestRect(c, pixels, minZ))
            hidden = true;
        else if ((g_view.flags & 0x4000) == 0x4000 && (o->used[1] != 0 || o->used[0] != 0) && occluderRasterize(o, tiles, pixels, minZ, true) &&
                 coverageTestRect(c, pixels, minZ))
            hidden = true;
        else
        {
            PolygonBuffer *const p = &o->polygonA;
            p->vertexCount = 0;
            p->edgeCount[0] = 0;
            p->edgeCount[1] = 0;
            p->depthTriangleCount = 0;
            polygonSetVerticesStride12(p, points, n);
            for (i32 k = 0; k < n; ++k)
            {
                const i32 next = k + 1 == n ? 0 : k + 1;
                const i32 list = belowOrUnordered(points[3 * k + 1], points[3 * next + 1]) ? 1 : 0;
                polygonAddEdge(p, list, k, next);
            }
            const i32 third = (n * 2) / 3;
            DepthPlanes &planes = c->planes;
            planes.low = minZ;
            planes.high = maxZ;
            planes.mode = 0;
            planes.count = 1;
            coveragePortalPlane(&planes, 0, points, points + (third >> 1) * 3, points + third * 3);
            coverageSetCamera(c, camera);
            coverageSetClip(c, pixels);
            hidden = coverageTestPolygon(c, p);
            std::memcpy(&g_view.visiblePoint[0], &c->visiblePoint[0], 12);
            if (c->visiblePointFound)
                g_view.flags |= 8;
            if (!hidden)
                return false;
        }
        addBenefit(o, tiles, value);
        return hidden;
    }
}
