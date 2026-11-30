// dpvs.dll: the commands of a camera's visible objects and regions of influence
// DpvsEmit.cpp
//
#include "DpvsVisibility.h"

#include "../../shared/foundation/X87Instructions.h"

namespace dpvs
{
    namespace
    {
        using X87::Ext;

        // the commands sent to the application's commander
        constexpr int kCommandInstance = 0x30;       // a visible object
        constexpr int kCommandRegionEnter = 0x40;    // a region of influence starts to reach the objects that follow
        constexpr int kCommandRegionLeave = 0x41;    // a region of influence stops reaching them

        // the grid of the sorted sweep (0x24 bytes + a byte)
        struct SweepGrid
        {
            float minimum[2];              // +0x00
            float scale[2];                // +0x08: cells per unit
            i32 cells[2];                  // +0x10
            u32 axis;                      // +0x18: the camera's main axis
            u32 u;                         // +0x1c: the two others
            u32 v;                         // +0x20
            u8 negative;                   // +0x24: the main axis points down
        };

        // the record of a region in the sweep (0x18 bytes): its sphere in the cell, the object entry it was last tested against, entered
        struct SweepEntry;
        struct SweepRecord
        {
            float sphere[4];               // +0x00
            const SweepEntry *stamp;       // +0x10
            u8 active;                     // +0x14
            u8 pad15[3];
        };
        SWG_ORIGINAL_LAYOUT(sizeof(SweepRecord) == 0x18, "the sweep's region record");
        // an object or region on the grid: its extent along the main axis (negated when the axis points down) and its cells
        struct SweepEntry
        {
            ImpObject *object;             // +0x00
            SweepRecord *record;           // +0x04: a region's record (0 for an object)
            float nearKey;                 // +0x08
            float farKey;                  // +0x0c
            u8 i0, j0, i1, j1;             // +0x10: the cells [i0, i1) x [j0, j1)
        };
        SWG_ORIGINAL_LAYOUT(sizeof(SweepEntry) == 0x14, "the sweep's grid entry");
        // the regions of a grid cell in the sweep's order (a singly linked list {last, first} of nodes {entry, next})
        struct SweepNode
        {
            SweepEntry *entry;
            SweepNode *next;
        };
        SWG_ORIGINAL_LAYOUT(sizeof(SweepNode) == 8, "the sweep's cell node");
        struct SweepCell
        {
            SweepNode *last;
            SweepNode *first;
        };
        SWG_ORIGINAL_LAYOUT(sizeof(SweepCell) == 8, "the sweep's cell");
        // the temporary stack is given the original sizes (0x14, 0x18, 8 below); x64 lays it out twice as wide (DpvsInternal.h)
        SWG_PORTABLE_LAYOUT(sizeof(SweepEntry) <= 0x14 * kMemoryScale && sizeof(SweepRecord) <= 0x18 * kMemoryScale && sizeof(SweepNode) <= 8 * kMemoryScale &&
                          sizeof(SweepCell) <= 8 * kMemoryScale,
                      "the sweep records fit the scaled temporary stack");

        inline i32 bytes(i32 count, std::size_t size) { return count * static_cast<i32>(size); }

        // command 0x30 for each object
        void sendInstances(DPVS::Commander *commander, ImpObject **objects, i32 count)
        {
            if (count <= 0)
                return;
            ImpCommanderHeader *const c = commanderImplementation(commander);
            for (; count != 0; --count, ++objects)
            {
                c->instanceObject = *objects;
                commander->command(kCommandInstance);
            }
            c->instanceObject = nullptr;
        }

        void sendEach(DPVS::Commander *commander, ImpCommanderHeader *c, void **items, i32 count, int command)
        {
            for (i32 k = 0; k < count; ++k)
            {
                c->instanceObject = items[k];
                commander->command(command);
            }
        }

        // the bounds (minimum / maximum, updated) of the objects' box centres on the axes u and v
        void boundsOfObjects(float minimum[2], float maximum[2], u32 u, u32 v, ImpObject **objects, i32 count)
        {
            const X87::Rounder r;
            for (i32 k = 0; k < count; ++k)
            {
                const float *const box = reinterpret_cast<const float *>(objects[k]->cellBox);
                const float cu = ((r.e(box[u]) + box[3 + u]) * 0.5).toFloat();
                const float cv = ((r.e(box[v]) + box[3 + v]) * 0.5).toFloat();
                if (!belowOrUnordered(minimum[0], cu))
                    minimum[0] = cu;
                if (!belowOrUnordered(minimum[1], cv))
                    minimum[1] = cv;
                if (belowEqualOrUnordered(maximum[0], cu))
                    maximum[0] = cu;
                if (belowEqualOrUnordered(maximum[1], cv))
                    maximum[1] = cv;
            }
        }

        // the grid entries of objects: the extent along the main axis, the cells their boxes cover (clamped to the grid)
        void gridEntries(SweepEntry *entries, ImpObject **objects, i32 count, const SweepGrid *grid)
        {
            const X87::Rounder r;
            for (i32 k = 0; k < count; ++k)
            {
                ImpObject *const o = objects[k];
                SweepEntry &e = entries[k];
                e.object = o;
                e.record = nullptr;
                const float *const box = reinterpret_cast<const float *>(o->cellBox);
                if (grid->negative)
                {
                    e.nearKey = -box[3 + grid->axis];
                    e.farKey = -box[grid->axis];
                }
                else
                {
                    e.nearKey = box[grid->axis];
                    e.farKey = box[3 + grid->axis];
                }
                const float lowU = box[grid->u];
                const float lowV = box[grid->v];
                const float highU = box[3 + grid->u];
                const float highV = box[3 + grid->v];
                i32 i0 = truncateBits(((r.e(lowU) - grid->minimum[0]) * grid->scale[0]).toFloat());
                i32 j0 = truncateBits(((r.e(lowV) - grid->minimum[1]) * grid->scale[1]).toFloat());
                i32 i1 = truncateBits(((r.e(highU) - grid->minimum[0]) * grid->scale[0]).toFloat()) + 1;
                i32 j1 = truncateBits(((r.e(highV) - grid->minimum[1]) * grid->scale[1]).toFloat()) + 1;
                if (i0 < 0)
                    i0 = 0;
                if (i0 >= grid->cells[0])
                    i0 = grid->cells[0] - 1;
                if (j0 < 0)
                    j0 = 0;
                if (j0 >= grid->cells[1])
                    j0 = grid->cells[1] - 1;
                if (i1 < 0)
                    i1 = 0;
                if (i1 > grid->cells[0])
                    i1 = grid->cells[0];
                if (j1 < 0)
                    j1 = 0;
                if (j1 > grid->cells[1])
                    j1 = grid->cells[1];
                e.i0 = static_cast<u8>(i0);
                e.j0 = static_cast<u8>(j0);
                e.i1 = static_cast<u8>(i1);
                e.j1 = static_cast<u8>(j1);
            }
        }

        // ---- the sorts of the sweep: entry pointers by their near key -------------------------------------------------------------------------------------------
        inline bool keyNotAbove(const SweepEntry *a, const SweepEntry *b) { return belowEqualOrUnordered(a->nearKey, b->nearKey); }
        inline void swapEntries(SweepEntry **a, i32 i, i32 j)
        {
            SweepEntry *const t = a[i];
            a[i] = a[j];
            a[j] = t;
        }
        // the insertion sort of [0, n) (n <= 15)
        void insertionSort(SweepEntry **a, i32 n)
        {
            for (i32 k = 1; k < n; ++k)
            {
                SweepEntry *const x = a[k];
                if (keyNotAbove(a[k - 1], x))
                    continue;
                i32 j = k;
                do
                {
                    if (keyNotAbove(a[j - 1], x))
                        break;
                    a[j] = a[j - 1];
                    --j;
                } while (j != 0);
                a[j] = x;
            }
        }
        // one partition of [first, end) around the median of first, end - 2 and the middle (moved to end - 1); returns the pivot's final index
        i32 partition(SweepEntry **a, i32 first, i32 end)
        {
            i32 low = first, high = end - 2;
            i32 middle = static_cast<i32>(static_cast<u32>(first + end) >> 1);
            if (!keyNotAbove(a[first], a[end - 2]))
            {
                low = end - 2;
                high = first;
            }
            if (!keyNotAbove(a[low], a[middle]))
                middle = low;
            if (!keyNotAbove(a[middle], a[high]))
                middle = high;
            swapEntries(a, middle, end - 1);
            const SweepEntry *const pivot = a[end - 1];
            i32 i = first - 1;
            i32 j = end - 1;
            if (i < j)
            {
                do
                {
                    do
                        ++i;
                    while (belowOrUnordered(a[i]->nearKey, pivot->nearKey));
                    do
                        --j;
                    while (!belowEqualOrUnordered(a[j]->nearKey, pivot->nearKey));
                    swapEntries(a, i, j);
                } while (i < j);
            }
            SweepEntry *const t = a[j];
            a[j] = a[i];
            a[i] = a[end - 1];
            a[end - 1] = t;
            return i;
        }
        // [first, end) (the recursion on the left part, the loop on the right one; the insertion sort below 16)
        void sortRange(SweepEntry **a, i32 first, i32 end)
        {
            while (end - first > 15)
            {
                const i32 i = partition(a, first, end);
                if (i - first > 1)
                    sortRange(a, first, i);
                if (end - i - 1 <= 1)
                    return;
                first = i + 1;
            }
            insertionSort(a + first, end - first);
        }
        // the whole array
        void sortEntries(SweepEntry **a, i32 n)
        {
            if (n <= 15)
            {
                insertionSort(a, n);
                return;
            }
            const i32 i = partition(a, 0, n);
            if (i > 1)
                sortRange(a, 0, i);
            if (n - i - 1 > 1)
                sortRange(a, i + 1, n);
        }

        // ---- the sweep ----
        // The objects in the order of their near key; for each, the regions in the cells it covers whose extent along the axis overlaps its own are tested
        // (once per object: the record's stamp): the bounding spheres, then the boxes.  A region that touches the object is entered (0x40) before the object's
        // 0x30, one that stops touching is left (0x41); regions that lie wholly before the object leave their cell lists.  The regions of the previous object not
        // tested again are left, and after the last object every region still entered.
        void sweep(SweepState *state, DPVS::Commander *commander, SweepEntry *objectEntries, SweepEntry *regionEntries, i32 objectCount, i32 regionCount,
                   const SweepGrid *grid)
        {
            state->commander = commander;
            state->header = commanderImplementation(commander);
            state->active = 0;
            u32 tested = 0;                        // added to the statistic at the end
            u32 touched = 0;                       // added to the statistic at the end
            const auto setActive = [state](SweepEntry *region, u8 active) {
                state->active += active ? 1 : -1;
                region->record->active = active;
                ++statistic(kStatRegionCommands);
                state->header->instanceObject = region->object;
                state->commander->command(active ? kCommandRegionEnter : kCommandRegionLeave);
            };
            SweepEntry **const objects = static_cast<SweepEntry **>(g_temporary.push(bytes(objectCount, originalSize<SweepEntry *>())));
            SweepEntry **const regions = static_cast<SweepEntry **>(g_temporary.push(bytes(regionCount, originalSize<SweepEntry *>())));
            for (i32 k = 0; k < objectCount; ++k)
                objects[k] = objectEntries + k;
            for (i32 k = 0; k < regionCount; ++k)
                regions[k] = regionEntries + k;
            sortEntries(objects, objectCount);
            sortEntries(regions, regionCount);
            const i32 cellCount = grid->cells[1] * grid->cells[0];
            i32 nodeCount = 0;
            for (i32 k = 0; k < regionCount; ++k)
            {
                const SweepEntry *const e = regions[k];
                nodeCount += (static_cast<i32>(e->j1) - e->j0) * (static_cast<i32>(e->i1) - e->i0);
            }
            SweepCell *const cells = static_cast<SweepCell *>(g_temporary.push(bytes(cellCount, 8)));
            SweepNode *const nodes = static_cast<SweepNode *>(g_temporary.push(bytes(nodeCount, 8)));
            SweepEntry **listA = static_cast<SweepEntry **>(g_temporary.push(bytes(regionCount * 2, originalSize<SweepEntry *>())));
            SweepEntry **listB = listA + regionCount;
            i32 countA = 0, countB = 0;
            for (i32 k = 0; k < cellCount; ++k)
            {
                cells[k].first = nullptr;
                cells[k].last = nullptr;
            }
            // the regions into the cells they cover, in their sorted order
            i32 used = 0;
            for (i32 k = 0; k < regionCount; ++k)
            {
                SweepEntry *const e = regions[k];
                for (i32 j = e->j0; j < e->j1; ++j)
                    for (i32 i = e->i0; i < e->i1; ++i)
                    {
                        SweepCell &cell = cells[grid->cells[0] * j + i];
                        SweepNode *const node = nodes + used++;
                        node->entry = e;
                        node->next = nullptr;
                        if (cell.last)
                            cell.last->next = node;
                        cell.last = node;
                        if (!cell.first)
                            cell.first = node;
                    }
            }
            const X87::Rounder r;
            for (i32 k = 0; k < objectCount; ++k)
            {
                SweepEntry *const entry = objects[k];
                const float *const box = reinterpret_cast<const float *>(entry->object->cellBox);
                const Ext dx = r.e(box[3]) - box[0];
                const Ext dy = r.e(box[4]) - box[1];
                const Ext dz = r.e(box[5]) - box[2];
                const float cx = ((r.e(box[3]) + box[0]) * 0.5).toFloat();
                const float cy = ((r.e(box[1]) + box[4]) * 0.5).toFloat();
                const float cz = ((r.e(box[5]) + box[2]) * 0.5).toFloat();
                const float radius = (r.sqrt((dx * dx + dz * dz) + dy * dy) * 0.5).toFloat();
                for (i32 j = entry->j0; j < entry->j1; ++j)
                    for (i32 i = entry->i0; i < entry->i1; ++i)
                    {
                        SweepCell &cell = cells[grid->cells[0] * j + i];
                        SweepNode *previous = nullptr;
                        for (SweepNode *node = cell.first; node; previous = node, node = node->next)
                        {
                            SweepEntry *const region = node->entry;
                            if (!belowEqualOrUnordered(region->nearKey, entry->farKey))
                                break;
                            if (belowOrUnordered(region->farKey, entry->nearKey))
                            {
                                // wholly before this object (and every later one): left, out of the cell's list (the walk's previous node stays the
                                // removed one, as in the original)
                                if (region->record->active)
                                {
                                    --state->active;
                                    region->record->active = 0;
                                    ++statistic(kStatRegionCommands);
                                    state->header->instanceObject = region->object;
                                    state->commander->command(kCommandRegionLeave);
                                }
                                if (previous)
                                    previous->next = node->next;
                                else
                                    cell.first = node->next;
                                continue;
                            }
                            ++tested;
                            SweepRecord *const record = region->record;
                            if (record->stamp == entry)
                                continue;
                            record->stamp = entry;
                            u8 touches = 0;
                            {
                                const Ext ex = r.e(cx) - record->sphere[0];
                                const Ext ey = r.e(cy) - record->sphere[1];
                                const Ext ez = r.e(cz) - record->sphere[2];
                                const Ext reach = r.e(record->sphere[3]) + radius;
                                const Ext distance = (ez * ez + ey * ey) + ex * ex;
                                const Ext reach2 = reach * reach;
                                if (!belowEqualOrUnordered(reach2.v, distance.v))
                                {
                                    const float *const rb = reinterpret_cast<const float *>(region->object->cellBox);
                                    if (!belowOrUnordered(box[3], rb[0]) && belowEqualOrUnordered(box[0], rb[3]) && !belowOrUnordered(box[4], rb[1]) &&
                                        belowEqualOrUnordered(box[1], rb[4]) && !belowOrUnordered(box[5], rb[2]) && belowEqualOrUnordered(box[2], rb[5]))
                                    {
                                        listB[countB++] = region;
                                        ++touched;
                                        touches = 1;
                                    }
                                }
                            }
                            if (touches != record->active)
                                setActive(region, touches);
                        }
                    }
                // the regions of the previous object that were not tested against this one are left
                for (i32 m = 0; m < countA; ++m)
                {
                    SweepEntry *const region = listA[m];
                    SweepRecord *const record = region->record;
                    if (record->stamp != entry && record->active)
                    {
                        --state->active;
                        record->active = 0;
                        ++statistic(kStatRegionCommands);
                        state->header->instanceObject = region->object;
                        state->commander->command(kCommandRegionLeave);
                    }
                }
                SweepEntry **const t = listA;
                listA = listB;
                listB = t;
                countA = countB;
                countB = 0;
                state->header->instanceObject = entry->object;
                state->commander->command(kCommandInstance);
            }
            for (i32 m = 0; m < countA; ++m)
            {
                SweepEntry *const region = listA[m];
                if (region->record->active)
                {
                    --state->active;
                    region->record->active = 0;
                    ++statistic(kStatRegionCommands);
                    state->header->instanceObject = region->object;
                    state->commander->command(kCommandRegionLeave);
                }
            }
            statistic(kStatSweepPairsTested) += tested;
            statistic(kStatSweepPairsTouching) += touched;
            state->header->instanceObject = nullptr;
            state->commander = nullptr;
            state->header = nullptr;
            for (int k = 0; k < 5; ++k)
                g_temporary.pop();
        }

        // `this`: the sweep state
        void emitObjectsCore(SweepState *state, DPVS::Commander *commander, ImpObject **objects, void **regions, i32 objectCount, i32 regionCount, const float axis[3])
        {
            if (objectCount == 0)
                return;
            statistic(kStatObjectsEmitted) += static_cast<u32>(objectCount);
            statistic(kStatRegionsEmitted) += static_cast<u32>(regionCount);
            // the bounded ones first, the unbounded ones (Object::set(7)) from the end backwards
            ImpObject **const sortedObjects = static_cast<ImpObject **>(g_temporary.push(bytes(objectCount, originalSize<ImpObject *>())));
            void **const sortedRegions = static_cast<void **>(g_temporary.push(bytes(regionCount, originalSize<void *>())));
            i32 bounded = 0, unbounded = 0;
            {
                ImpObject **front = sortedObjects;
                ImpObject **back = sortedObjects + objectCount;
                for (i32 k = 0; k < objectCount; ++k)
                {
                    ImpObject *const o = objects[k];
                    if (((o->flags >> 19) & 1) == 0)
                    {
                        ++bounded;
                        *front++ = o;
                    }
                    else
                    {
                        ++unbounded;
                        *--back = o;
                    }
                }
            }
            i32 boundedRegions = 0, unboundedRegions = 0;
            {
                void **front = sortedRegions;
                void **back = sortedRegions + regionCount;
                for (i32 k = 0; k < regionCount; ++k)
                {
                    void *const r = regions[k];
                    if (((static_cast<ImpObject *>(r)->flags >> 19) & 1) == 0)
                    {
                        *front++ = r;
                        ++boundedRegions;
                    }
                    else
                    {
                        ++unboundedRegions;
                        *--back = r;
                    }
                }
            }
            ImpCommanderHeader *const c = commanderImplementation(commander);
            if (unboundedRegions != 0)
            {
                sendEach(commander, c, sortedRegions + boundedRegions, unboundedRegions, kCommandRegionEnter);
                statistic(kStatRegionCommands) += static_cast<u32>(unboundedRegions);
            }
            if (unbounded != 0)
            {
                sendEach(commander, c, sortedRegions, boundedRegions, kCommandRegionEnter);
                sendEach(commander, c, reinterpret_cast<void **>(sortedObjects + bounded), unbounded, kCommandInstance);
                sendEach(commander, c, sortedRegions, boundedRegions, kCommandRegionLeave);
                statistic(kStatRegionCommands) += static_cast<u32>(boundedRegions * 2);
            }
            if (boundedRegions == 0 || bounded == 0)
                sendInstances(commander, sortedObjects, bounded);
            else
            {
                // the sweep: the camera's main axis, a grid over the two others
                u32 main = belowOrUnordered(std::fabs(axis[0]), std::fabs(axis[1])) ? 1u : 0u;
                if (belowOrUnordered(std::fabs(axis[main]), std::fabs(axis[2])))
                    main = 2;
                SweepGrid grid;
                grid.negative = belowOrUnordered(axis[main], 0.0) ? 1 : 0;
                u32 u = 1, v = 2;
                if (main == 1)
                {
                    u = 0;
                    v = 2;
                }
                else if (main == 2)
                {
                    u = 0;
                    v = 1;
                }
                float minimum[2] = {asFloat(kFloatMaxBits), asFloat(kFloatMaxBits)};
                float maximum[2] = {asFloat(kFloatLowestBits), asFloat(kFloatLowestBits)};
                boundsOfObjects(minimum, maximum, u, v, sortedObjects, bounded);
                boundsOfObjects(minimum, maximum, u, v, reinterpret_cast<ImpObject **>(sortedRegions), boundedRegions);
                // the CRT pow (fyl2x / f2xm1 under the precision control) of the item count and 1/3
                const float root = static_cast<float>(X87::Instr::powPositive(static_cast<double>(bounded + boundedRegions), static_cast<double>(asFloat(kFloatThirdBits))));
                i32 cells = truncateBits(root);
                if (cells < 1 || boundedRegions <= 3)
                    cells = 1;
                else if (cells > 0xff)
                    cells = 0xff;
                const X87::Rounder r;
                const Ext width = r.e(maximum[0]) - minimum[0];
                const float height = (r.e(maximum[1]) - minimum[1]).toFloat();
                grid.minimum[0] = minimum[0];
                grid.minimum[1] = minimum[1];
                grid.cells[0] = cells;
                grid.cells[1] = cells;
                grid.axis = main;
                grid.u = u;
                grid.v = v;
                grid.scale[0] = equalOrUnordered(width.v, 0.0) ? 0.0f : (r.e(static_cast<double>(cells)) / width).toFloat();
                grid.scale[1] = equalOrUnordered(height, 0.0) ? 0.0f : (r.e(static_cast<double>(cells)) / height).toFloat();
                SweepEntry *const objectEntries = static_cast<SweepEntry *>(g_temporary.push(bytes(bounded, 0x14)));
                SweepEntry *const regionEntries = static_cast<SweepEntry *>(g_temporary.push(bytes(boundedRegions, 0x14)));
                SweepRecord *const regionRecords = static_cast<SweepRecord *>(g_temporary.push(bytes(boundedRegions, 0x18)));
                gridEntries(objectEntries, sortedObjects, bounded, &grid);
                gridEntries(regionEntries, reinterpret_cast<ImpObject **>(sortedRegions), boundedRegions, &grid);
                for (i32 k = 0; k < boundedRegions; ++k)
                {
                    SweepRecord *const record = regionRecords + k;
                    regionEntries[k].record = record;
                    record->active = 0;
                    record->stamp = nullptr;
                    float sphere[4];
                    const float *const p = objectSphere(regionEntries[k].object, sphere);
                    std::memcpy(record->sphere, p, 16);
                }
                sweep(state, commander, objectEntries, regionEntries, bounded, boundedRegions, &grid);
                g_temporary.pop();
                g_temporary.pop();
                g_temporary.pop();
            }
            if (unboundedRegions != 0)
            {
                sendEach(commander, c, sortedRegions + boundedRegions, unboundedRegions, kCommandRegionLeave);
                statistic(kStatRegionCommands) += static_cast<u32>(unboundedRegions);
            }
            c->instanceObject = nullptr;
            g_temporary.pop();
            g_temporary.pop();
        }
    }

    // the holder's sweep state is `this`
    void emitObjects(void **holder, DPVS::Commander *commander, ImpObject **objects, void **regions, i32 objectCount, i32 regionCount, const float axis[3])
    {
        emitObjectsCore(static_cast<SweepState *>(*holder), commander, objects, regions, objectCount, regionCount, axis);
    }
}
