// test support of the dPVS reconstruction (src/third_party/dpvs); no counterpart in the original
// DpvsReconstruction.h
//
// What the trace replay test (tests/dpvsTrace/w64b_06_trace_replay_test.cpp, built as w64c_04a_trace_replay_recon) needs from the reconstruction to compare its
// memory with the original dll's:
//   originalAddressOf  the address in dpvs.dll (preferred base) of a table or static object of the reconstruction whose address the library stores in
//                       its heap objects (the explicit vtables, the static buffers), 0 for any other address
//   unimplemented...    what was not reconstructed and was reached (the UNIMPLEMENTED lines of stderr, counted)
//   setTimeStampCounter the library's time stamp counter (rdtsc, which budgets the database's upkeep) replaced by the caller's -- the
//                       replay gives the reconstruction the same fixed-step counter it patches into the original dll; null restores rdtsc
//   setPolygonWriteProbe a callback at the start of every polygon written into a coverage buffer or tested against it: its vertices
//                       (pixels), its two edge lists, its depth triangles, the buffer's depth planes (50 floats) and clip area -- the
//                       replay's --probe-polygons compares them with the original dll's at the same point; null (the default) turns it off
#ifndef SWG_THIRD_PARTY_DPVS_DPVSRECONSTRUCTION_H
#define SWG_THIRD_PARTY_DPVS_DPVSRECONSTRUCTION_H

namespace DpvsReconstruction
{
    unsigned originalAddressOf(const void *pointer);
    long unimplementedCount();
    void forEachUnimplemented(void (*callback)(unsigned address, long count, void *context), void *context);
    unsigned cpuFlags();                   // the CPU detection's flags
    void setTimeStampCounter(double (*counter)());
    struct PolygonWrite
    {
        int kind;                          // 'W' a polygon written, 'T' a polygon tested
        const float *vertices;             // x, y pairs
        int vertexCount;
        const int *edges[2];               // a, b pairs of each list
        int edgeCount[2];
        const float *triangles;            // 9 floats each
        int triangleCount;
        const unsigned *planes;            // the 50 words of the depth planes (a[8], b[8], c[8], x0[8], y0[8], 4 words, low, high, 2 floats, mode, count)
        const int *clip;                   // 4
        const unsigned *view;              // the 64 words of the running query's view from +0x64 (cell-to-clip, its inverse, the 8 planes)
    };
    void setPolygonWriteProbe(void (*probe)(const PolygonWrite &write));
    // a callback at every allocation ('A', the request in the original's bytes, the block) and release ('R', 0, the block) of the library's
    // allocator -- the replay's --probe-allocations writes the sequence of the blocks reused, which the x64 build must repeat
    void setAllocationProbe(void (*probe)(int operation, unsigned size, const void *pointer));
}

#endif
