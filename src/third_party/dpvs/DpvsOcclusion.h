// dpvs.dll: the typed layouts of occlusion culling (the coverage buffer, the occluder state, the polygon
// buffers, the depth hierarchy) and the functions shared between the files of the occlusion part
// DpvsOcclusion.h
//
//
// The coverage buffer and the occluder state have typed
// layouts: on x86 the original's (every offset below is asserted with SWG_ORIGINAL_LAYOUT), on x64 natural layouts where
// the pointer fields are whole pointers (the original keeps them in 32-bit words).  Every allocation of a structure that holds a pointer is sized by
// `sizeof` (x86: the original's constants).
//
// The coverage buffer is the occlusion map of a camera: the screen in tiles of 32 x 64 pixels, each tile in 4 x 8 blocks of 8 x 8 pixels.  An occluder is a
// polygon (its silhouette in 28.4 fixed point) whose edges are scan converted tile by tile into a winding count (three bit planes per column of a tile,
// resolved into the 64-bit coverage mask of each 8 x 8 block (+0x94) and the bits "block full" / "block written" (+0x9c, +0xa0, +0xa4); the
// farthest depth of each block (+0x90, float bits) feeds a max hierarchy (the 0x114-byte block of +0xac) that the depth tests of objects and nodes read.
#ifndef SWG_THIRD_PARTY_DPVS_DPVSOCCLUSION_H
#define SWG_THIRD_PARTY_DPVS_DPVSOCCLUSION_H

#include "DpvsQuery.h"
#include "DpvsDatabase.h"

namespace dpvs
{
    using i16 = std::int16_t;

    void polygonSetVertices(PolygonBuffer *p, const Vector2f *v, i32 count);
    void polygonSetVerticesStride12(PolygonBuffer *p, const float *v, i32 count);
    void polygonSetVerticesStride16(PolygonBuffer *p, const float *v, i32 count);
    void polygonReserveEdges(PolygonBuffer *p, i32 list, i32 capacity);
    void polygonReserveVertices(PolygonBuffer *p, i32 capacity);
    void polygonAddEdge(PolygonBuffer *p, i32 list, i32 a, i32 b);                     // the inlined append of an edge
    void polygonBounds(const PolygonBuffer *p, float out[4]);

    // the depth hierarchy: the farthest depth over the blocks, level by level -
    struct HierarchyLevel
    {
        u8 *dirty;                         // +0x00: a bit per value of this level that has to be recomputed
        u8 *dirtyRows;                     // +0x04: a bit per row of 4 values
        u32 *values;                       // +0x08: the maximum of the 2 x 2 values below (float bits)
        i32 width;                         // +0x0c
        i32 height;                        // +0x10
    };
    struct DepthHierarchy
    {
        u32 *base;                         // +0x00: the depth of the blocks (coverage +0x90)
        u32 dirty;                         // +0x04: bit i: level i has dirty values (bit 0: the base)
        u32 maximum;                       // +0x08: the maximum of the top level
        i32 width;                         // +0x0c
        i32 height;                        // +0x10
        i32 stride;                        // +0x14: of the base, in values
        i32 levels;                        // +0x18
        HierarchyLevel level[12];          // +0x1c
        u8 *memory;                        // +0x10c
        u32 memorySize;                    // +0x110
    };
    struct DepthHierarchyHolder           // the 4-byte object the coverage buffer points to
    {
        DepthHierarchy *hierarchy;
    };

    // ---- the coverage buffer (0x67c bytes) ----------------------------------------------------------------------------------------------------------------------------
    struct CoverageEdge                    // 0x1c bytes: an edge in 28.4 fixed point, its step set up
    {
        i32 x0;                            // +0x00
        i32 x1;                            // +0x04
        i32 y0;                            // +0x08
        i32 y1;                            // +0x0c (y0 < y1)
        i32 x;                             // +0x10: x at the first pixel row (16.16 of the pixel)
        i32 step;                          // +0x14: dx / dy (16.16)
        u32 flags;                         // +0x18: 1 set up, 2 the other winding
    };
    struct CoverageTile                    // 16 bytes
    {
        u16 links;                         // +0x00: the first link of the tile's edges (coverage +0x00; 0xffff none)
        i16 nextOpen;                      // +0x02: the next tile of the row that is not full (-1 none)
        u8 fullBlocks;                     // +0x04: its full 8 x 8 blocks (0x20: all)
        u8 column;                         // +0x05
        u8 row;                            // +0x06
        u8 flags;                          // +0x07: 1 to clear, 2 partial at the right or bottom border, 4 the corner
        u32 depth;                         // +0x08: the farthest depth of its blocks (float bits)
        u32 offset;                        // +0x0c: its first block in the block arrays
    };
    struct TileSpan                        // 0x10 bytes (coverage +0xb0): the state of the tile being written
    {
        u8 full;                           // +0x00: the whole tile is covered
        u8 pad1[3];
        i32 mode;                          // +0x04: 0, 1 the columns from..to are known, 2 full
        i32 from;                          // +0x08
        i32 to;                            // +0x0c
    };
    struct BitPlaneHeader                  // 0x10 bytes (coverage +0xa8)
    {
        u8 *full;                          // +0x00: coverage +0x9c
        u8 *partial;                       // +0x04: coverage +0xa4
        i32 wordsPerRow;                   // +0x08
        i32 rows;                          // +0x0c
    };
    // the depth planes of the occluder being written (coverage +0x54c, 0xc8 bytes): depth(x, y) = (y - y0) c + (x - x0) b + a, the farthest of the
    // planes (mode 0) or the nearest (mode 1), clamped to [low, high]
    struct DepthPlanes
    {
        float a[8];                        // +0x00
        float b[8];                        // +0x20
        float c[8];                        // +0x40
        float x0[8];                       // +0x60
        float y0[8];                       // +0x80
        u32 fa0[4];                        // +0xa0
        float low;                         // +0xb0
        float high;                        // +0xb4
        float blocksPerUnitX;              // +0xb8 (1.0): the coverage buffer's scaleX / 8 (brings a triangle to block coordinates)
        float blocksPerUnitY;              // +0xbc (1.0): scaleY / 8
        i32 mode;                          // +0xc0
        i32 count;                         // +0xc4
    };
    struct CoverageBuffer
    {
        u32 *links;                        // +0x000: the links of the tiles' edges {next link (low 16 bits), edge (high 16 bits)} (allocated with a header)
        i32 linkCapacity;                  // +0x004
        i32 linkCount;                     // +0x008
        CoverageEdge *edges;               // +0x00c (allocated with a header)
        u32 edgeCapacity;                  // +0x010
        u32 *edgeTiles;                    // +0x014: the tile box of each edge {column 0, column 1, row 0, row 1} (allocated with a header)
        u32 edgeTileCapacity;              // +0x018
        i32 x0, x1, y0, y1;                // +0x01c: the pixels
        i32 rx0, rx1, ry0, ry1;            // +0x02c: rounded to the tiles
        i32 tx0, tx1, ty0, ty1;            // +0x03c: the tiles
        i32 bx0, bx1, by0, by1;            // +0x04c: the block grid (powers of two)
        i32 cx0, cx1, cy0, cy1;            // +0x05c: the blocks of the pixels
        i32 rcx0, rcx1, rcy0, rcy1;        // +0x06c: the blocks of the rounded area
        u32 f07c[4];                       // +0x07c
        u8 *memory;                        // +0x08c
        u32 *depth;                        // +0x090: the farthest depth of each block (float bits)
        u32 *masks;                        // +0x094: the 64-bit coverage mask of each block
        u32 *tileBits;                     // +0x098: 0x100 bytes per tile
        u8 *full;                          // +0x09c: a bit per block: full
        u8 *written;                       // +0x0a0: a bit per block: written (full, or partial with at least `threshold` pixels)
        u8 *partial;                       // +0x0a4: a bit per block: partially covered
        BitPlaneHeader *header;            // +0x0a8
        DepthHierarchyHolder *hierarchy;   // +0x0ac
        TileSpan *span;                    // +0x0b0
        CoverageTile *tiles;               // +0x0b4 (allocated with a header)
        i32 tileCount;                     // +0x0b8
        u32 *tileList;                     // +0x0bc: the tiles that became full {row << 16 | column} (allocated with a header)
        i32 tileListCapacity;              // +0x0c0
        u32 *blockList;                    // +0x0c4: the blocks written {row << 16 | column | 0x8000 full} (allocated with a header)
        i32 blockListCapacity;             // +0x0c8
        u32 *savedDepth;                   // +0x0cc: the state of a previous query (not set by what the client runs)
        CoverageTile *savedTiles;          // +0x0d0
        u8 *savedFull;                     // +0x0d4
        u8 *savedPartial;                  // +0x0d8
        u32 f0dc;                          // +0x0dc (not initialised by the constructor)
        float scaleX;                      // +0x0e0: pixels per unit of the camera's viewport
        float scaleY;                      // +0x0e4
        float inverseX;                    // +0x0e8
        float inverseY;                    // +0x0ec
        i32 linkEstimate;                  // +0x0f0: the links the edges of an occluder need
        i32 f0f4;                          // +0x0f4 (1)
        i32 blockStride;                   // +0x0f8: blocks per row (rcx1)
        i32 tileBlockStep;                 // +0x0fc (4): the blocks of a tile in x
        i32 tileRowStep;                   // +0x100: blockStride * 8
        ImpCamera *camera;                 // +0x104: the camera whose viewport limits the buffer
        PolygonBuffer *polygon;            // +0x108: the outside of a narrowed viewport
        u8 maskBelow[64][8];               // +0x10c
        u8 maskAbove[64][8];               // +0x30c
        float viewF[4];                    // +0x50c: the camera's viewport in pixels
        i32 view[4];                       // +0x51c: x0, x1, y0, y1 clipped to the buffer
        i32 view16[4];                     // +0x52c: in 28.4 (x1 - 1 / 16)
        i32 viewBlocks[4];                 // +0x53c
        DepthPlanes planes;                // +0x54c
        i32 clip[4];                       // +0x614: the area being written
        u32 *tileMarks;                    // +0x624: a bit per tile (allocated without a header)
        u32 tileMarkWords;                 // +0x628
        i32 clipTiles[4];                  // +0x62c
        u32 rowMask[2];                    // +0x63c: a byte per row of blocks of the tile being written
        i32 edgeCount;                     // +0x644
        i32 writtenBlocks;                 // +0x648: of this query
        i32 fullTiles;                     // +0x64c: of this query
        i32 occluderFullBlocks;            // +0x650: of the occluder being written
        i32 occluderFullTiles;             // +0x654
        i32 occluderBlocks;                // +0x658
        i32 threshold;                     // +0x65c (0x40): Camera::setObjectMinimumCoverage
        i32 mode;                          // +0x660 (1)
        u32 visiblePoint[3];               // +0x664: the visible pixel a polygon test found (float bits: x, y in the camera's units, depth)
        u8 visiblePointFound;              // +0x670: the last polygon test wrote visiblePoint
        u8 depthTest;                      // +0x671: the occluder is depth tested against the buffer
        u8 clean;                          // +0x672
        u8 clipValid;                      // +0x673
        u8 testWritten;                    // +0x674: the tests read the `written` bits in place of `full` (a block with `threshold` pixels hides)
        u8 pad675[3];
        i32 budget;                        // +0x678: the work estimate of the occluder being written
    };
    SWG_ORIGINAL_LAYOUT(sizeof(DepthHierarchy) == 0x114, "DepthHierarchy 0x114");
    SWG_ORIGINAL_LAYOUT(sizeof(CoverageEdge) == 0x1c && sizeof(CoverageTile) == 0x10 && sizeof(TileSpan) == 0x10 && sizeof(BitPlaneHeader) == 0x10,
                        "coverage records");
    SWG_ORIGINAL_LAYOUT(sizeof(DepthPlanes) == 0xc8, "DepthPlanes 0xc8");
    SWG_ORIGINAL_LAYOUT(sizeof(CoverageBuffer) == 0x67c, "CoverageBuffer 0x67c");
    DPVS_ORIGINAL_SIZE(DepthHierarchy, 0x114);
    DPVS_ORIGINAL_SIZE(DepthHierarchyHolder, 4);
    DPVS_ORIGINAL_SIZE(BitPlaneHeader, 0x10);
    DPVS_ORIGINAL_SIZE(CoverageBuffer, 0x67c);
    SWG_ORIGINAL_LAYOUT(offsetof(CoverageBuffer, x0) == 0x1c && offsetof(CoverageBuffer, memory) == 0x8c && offsetof(CoverageBuffer, savedDepth) == 0xcc &&
                            offsetof(CoverageBuffer, scaleX) == 0xe0 && offsetof(CoverageBuffer, camera) == 0x104 && offsetof(CoverageBuffer, maskBelow) == 0x10c &&
                            offsetof(CoverageBuffer, viewF) == 0x50c && offsetof(CoverageBuffer, planes) == 0x54c && offsetof(CoverageBuffer, clip) == 0x614 &&
                            offsetof(CoverageBuffer, rowMask) == 0x63c && offsetof(CoverageBuffer, threshold) == 0x65c && offsetof(CoverageBuffer, visiblePointFound) == 0x670 &&
                            offsetof(CoverageBuffer, budget) == 0x678,
                        "CoverageBuffer fields");

    // ---- the occluder state (0x10bc bytes) -----------------------------------------------------------------------------------------------------------------------------
    struct OccluderElement                 // 16 bytes: per tile, the occluders written into it
    {
        u32 mask[2];                       // +0x00: a bit per occluder record
        i32 head;                          // +0x08: the first link of the objects tested against the tile (-1)
        i32 count;                         // +0x0c
    };
    struct OccluderLink                    // 12 bytes (occluder state +0x88)
    {
        ImpObject *object;                 // +0x00
        float value;                       // +0x04
        i32 next;                          // +0x08
    };
    struct OccluderRecord                  // 0x38 bytes: an occluder written this query (64 at most)
    {
        u32 mask[2];                       // +0x00: its bit
        ImpObject *object;                 // +0x08
        ImpCamera *camera;                 // +0x0c: the camera it was written for (0: free)
        i32 x0, x1, y0, y1;                // +0x10: its pixel rectangle
        float depth[2];                    // +0x20: its depth range
        i32 tx0, tx1, ty0, ty1;            // +0x28: its tiles
    };
    struct OccluderState
    {
        CoverageBuffer *coverage;          // +0x000
        OccluderElement *elements;         // +0x004: the static area or `owned`
        OccluderElement *owned;            // +0x008 (allocated with a header)
        float jitter[4];                   // +0x00c: the quarter of the viewport sampled this frame (x0, x1, y0, y1)
        float budget;                      // +0x01c (2500000)
        i32 phase;                         // +0x020
        float inverseHeight;               // +0x024
        u8 permutation[64];                // +0x028
        i32 permutationIndex;              // +0x068
        i32 tx0, tx1, ty0, ty1;            // +0x06c: the coverage buffer's tiles
        float scaleX;                      // +0x07c
        float scaleY;                      // +0x080
        u8 writing;                        // +0x084: inside the full-screen pass
        u8 pad85[3];
        OccluderLink *links;               // +0x088 (allocated with a header)
        i32 linkCapacity;                  // +0x08c
        i32 linkCount;                     // +0x090
        u32 *marksA;                       // +0x094 (allocated without a header)
        u32 marksAWords;                   // +0x098
        u32 *marksB;                       // +0x09c
        u32 marksBWords;                   // +0x0a0
        PolygonBuffer polygonA;            // +0x0a4
        PolygonBuffer polygonB;            // +0x1ac
        u32 used[2];                       // +0x2b4: the records in use
        OccluderRecord records[64];        // +0x2bc
    };
    SWG_ORIGINAL_LAYOUT(sizeof(OccluderElement) == 0x10 && sizeof(OccluderLink) == 0xc && sizeof(OccluderRecord) == 0x38, "occluder records");
    SWG_ORIGINAL_LAYOUT(sizeof(OccluderState) == 0x10bc, "OccluderState 0x10bc");
    DPVS_ORIGINAL_SIZE(OccluderLink, 0xc);
    DPVS_ORIGINAL_SIZE(OccluderState, 0x10bc);
    SWG_ORIGINAL_LAYOUT(offsetof(OccluderState, permutation) == 0x28 && offsetof(OccluderState, tx0) == 0x6c && offsetof(OccluderState, links) == 0x88 &&
                            offsetof(OccluderState, polygonA) == 0xa4 && offsetof(OccluderState, polygonB) == 0x1ac && offsetof(OccluderState, used) == 0x2b4 &&
                            offsetof(OccluderState, records) == 0x2bc,
                        "OccluderState fields");

    // the winding scratch of the tile being written -
    // per column of the tile (32) three 64-bit planes of a 3-bit winding count of its 64 rows; plane 0 becomes the coverage of the column
    struct WindingColumn
    {
        u32 plane[3][2];
    };
    extern WindingColumn g_winding[32];
    SWG_ORIGINAL_LAYOUT(sizeof(WindingColumn) == 0x18, "WindingColumn");

    // ---- the coverage buffer (DpvsCoverage.cpp, DpvsCoverageRaster.cpp, DpvsCoverageTest.cpp) ------------------------------------------------------------------------
    void coverageSetCamera(CoverageBuffer *c, ImpCamera *camera);
    void coverageSetView(CoverageBuffer *c, const float *viewport);
    bool coverageSetClip(CoverageBuffer *c, const i32 rect[4]);
    void coverageReset(CoverageBuffer *c);
    void coverageClearDepth(CoverageBuffer *c);
    bool coverageWritePolygon(CoverageBuffer *c, PolygonBuffer *p, u32 **marksA, u32 **marksB);
    bool coverageSetupEdges(CoverageBuffer *c, PolygonBuffer *p, bool clip);
    float coverageFill(CoverageBuffer *c);
    void hierarchyUpdate(DepthHierarchyHolder *h, i32 x0, i32 y0, i32 x1, i32 y1);
    void hierarchyRefresh(DepthHierarchyHolder *holder, i32 level);
    u32 hierarchyMaximum(DepthHierarchyHolder *holder);
    bool hierarchyAnyAtLeast(DepthHierarchyHolder *holder, i32 x0, i32 y0, i32 x1, i32 y1, u32 depth);
    bool coverageTestRect(CoverageBuffer *c, const i32 *rect, float depth);             // true = hidden
    bool coverageTestPolygon(CoverageBuffer *c, PolygonBuffer *p);                      // true = hidden
    void coverageSetPlanes(DepthPlanes *p, i32 mode, const float *triangles, i32 count, float low, float high);
    void coveragePortalPlane(DepthPlanes *p, i32 i, const float *p0, const float *p1, const float *p2);
    bool coverageTestPoint(CoverageBuffer *c, i32 x, i32 y, u32 depth);                 // true = hidden
    // test support (no counterpart in the original): the polygon written ('W') or tested ('T') to DpvsReconstruction::setPolygonWriteProbe's callback
    void probePolygon(int kind, const CoverageBuffer *c, const PolygonBuffer *p);

    // ---- the occluder state (DpvsCoverage.cpp, DpvsOccluders.cpp) ------------------------------------------------------------------------------------------------------
    void occluderStateUpdate(OccluderState *o, ImpCamera *camera);
    bool occluderRasterize(OccluderState *o, const i32 *tiles, const i32 *pixels, float depth, bool clip);
    bool occluderTestPoint(OccluderState *o, const float point[3]);                     // true = hidden
    bool occluderTestObject(OccluderState *o);                                          // true = hidden (g_view.object)

    // ---- the object's occluder bookkeeping: ImpObject +0x78 .. +0x8f (occlusionWords[0 .. 5]) ------------------------------------------------------------------------
    inline float &objectBenefit(ImpObject *o) { return *reinterpret_cast<float *>(&o->occlusionWords[0]); }   // +0x78: the gain of the last frame
    inline float &objectGain(ImpObject *o) { return *reinterpret_cast<float *>(&o->occlusionWords[1]); }      // +0x7c: the gain of this frame (the objects it hid)
    inline float &objectAverage(ImpObject *o) { return *reinterpret_cast<float *>(&o->occlusionWords[2]); }   // +0x80: the running average of the gain
    inline i32 &objectFrame(ImpObject *o) { return *reinterpret_cast<i32 *>(&o->occlusionWords[3]); }         // +0x84: the query frame of the last objectUpdateFrame
    inline i32 &objectLastFrame(ImpObject *o) { return *reinterpret_cast<i32 *>(&o->occlusionWords[4]); }     // +0x88
    inline i32 &objectWrittenFrame(ImpObject *o) { return *reinterpret_cast<i32 *>(&o->occlusionWords[5]); }  // +0x8c
    void objectUpdateWriteCost(ImpObject *o, float cost);
    bool objectWorthWriting(ImpObject *o, bool refresh);
    bool objectWriteSilhouette(ImpObject *o, PolygonBuffer *p, float *range, ImpCamera *camera);   // the model writes the depth range
    bool objectWriteRect(ImpObject *o, float rect[4]);
    void objectDepthRange();

    // ---- shared with the portal code (DpvsPortal.cpp) -----------------------------------------------------------------------------------------------------------------
    void depthRangeOfBox(float depth[2], const Matrix3x4 &objectToCamera, const ImpCamera *camera, const Matrix3x4 &box);
    i32 clipPolygonByPlane(float *out, const float *in, const float plane[4], i32 n);
    void eyeInBox(float out[4], const Matrix3x4 &box, const Matrix3x4 &objectToCamera);
    void projectToPixels(float *out, const float *in, i32 n, const Matrix4x4f &projection, const float viewport[4]);
    bool boxScreenRect(float rect[4], float depth[2], const Matrix3x4 &objectToCamera, ImpCamera *camera, const Matrix3x4 &box);

    // ---- the boxes' silhouettes and rectangles (DpvsSilhouette.cpp) ----------------------------------------------------------------------------------------------------
    bool modelBoxSilhouette(PolygonBuffer *p);                                          // Model slot 6 (g_view.object's test model box)
    // the depth triangles of a written occluder: one triangle of every face of its model's box that faces away from the eye (p->depthTriangles, p->depthTriangleCount)
    void boxBackFaceTriangles(PolygonBuffer *p, const Matrix3x4 &objectToCamera, ImpCamera *camera, const Matrix3x4 &box);
    void projectionTimes(Matrix4x4f &out, const Matrix3x4 &a, const Matrix4x4f &projection);   // DpvsPortal.cpp: out = projection * a

    // ---- the silhouette of a mesh occluder (DpvsMeshSilhouette.cpp; the mesh cache's part in DpvsModel.cpp) -----------------------------------------------------------
    // the silhouette edges of a mesh seen from an eye (0x10 bytes on the caller's stack): the vertices they use (copied, 3 floats each) and
    // the edges as pairs of indices into them, oriented by the side the eye sees
    struct MeshSilhouette
    {
        const float *vertices;             // +0x00
        const EdgeIndex *edges;            // +0x04
        i32 vertexCount;                   // +0x08
        i32 edgeCount;                     // +0x0c
    };
    // the derived data of a mesh brought up to date: made when it has none, else the entry moved to the front of the derived list
    void meshEnsureDerived(MeshCacheEntry *e);
    // the silhouette of the entry's mesh from `eye` (4 floats: a position, w 1, or a direction, w 0): from a cached block of the entry whose eye is
    // near enough, a new block, or for small meshes and a full cache from the planes directly
    void meshCacheSilhouette(MeshCache *cache, MeshCacheEntry *e, MeshSilhouette *out, const float eye[4]);
    // MeshModel slot 7: the silhouette of the mesh as an occluder (pixels, two edge lists by direction) with the box's depth triangles; `range` gets
    // the box's depth range clamped to [0, 1]
    bool meshOccluderSilhouette(ImpModel *self, PolygonBuffer *p, float *range, const Matrix3x4 &objectToCamera, ImpCamera *camera);

    // ---- the occlusion test of a database node (DpvsOcclusionQuery.cpp) ------------------------------------------------------------------------------------------------
    u8 nodeVisible(DatabaseNode *node, u32 mask);                                       // 1 visible, 0 hidden
    bool occluderTestPolygon(OccluderState *o, const float *points, i32 n, float value);   // true = hidden

    // ---- the static area of the occluder elements (DpvsCoverage.cpp) ---------------------------------------------------------------------------------------------------
    OccluderElement *occluderStaticElements();
}

#endif
