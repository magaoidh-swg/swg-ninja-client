// terrain_appearance_unit_test.cpp -- behaviour tests of the quad tree of the shared procedural terrain appearance: the direction and traversal tables of TerrainQuadTree
// and the node functions that need no chunks (quadrants, half quadrants, enclosure, distance, lookup).  The expectations are derived by hand.
#include "TestHarness.h"

#include "AlterResult.h"
#include "ChunkSphereTree.h"
#include "ConfigSharedTerrain.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PerThreadData.h"
#include "ProceduralTerrainAppearance.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "Rectangle2d.h"
#include "TerrainAppearance.h"
#include "TerrainObject.h"
#include "TerrainQuadTree.h"
#include "Transform.h"
#include "X87Precision.h"

#include <windows.h>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

using swg::terrain::Array2d;
using swg::terrain::FloraInfo;
using swg::terrain::ShaderInfo;

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------
    void testTables()
    {
        CHECK_EQ(TerrainQuadTree::Node::REVERSE_DIRECTIONS[0], TerrainQuadTree::Node::SOUTH);
        CHECK_EQ(TerrainQuadTree::Node::REVERSE_DIRECTIONS[1], TerrainQuadTree::Node::EAST);
        CHECK_EQ(TerrainQuadTree::Node::REVERSE_DIRECTIONS[2], TerrainQuadTree::Node::NORTH);
        CHECK_EQ(TerrainQuadTree::Node::REVERSE_DIRECTIONS[3], TerrainQuadTree::Node::WEST);
        for (int i = 0; i < 4; ++i)
            CHECK_EQ(TerrainQuadTree::Node::REVERSE_DIRECTIONS[TerrainQuadTree::Node::REVERSE_DIRECTIONS[i]], i);
        for (int i = 0; i < 8; ++i)
            CHECK_EQ(TerrainQuadTree::Node::OPPOSITE_HALFQUADRANTS[TerrainQuadTree::Node::OPPOSITE_HALFQUADRANTS[i]], i);
        // every traversal order is a permutation of 0..3
        for (int o = 0; o < 8; ++o)
        {
            std::set<int> seen;
            for (int i = 0; i < 4; ++i)
                seen.insert(TerrainQuadTree::IteratorConstants::HALF_QUADRANT_ORDERS[o][i]);
            CHECK_EQ(seen.size(), 4u);
        }
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    void testQuadTree()
    {
        const float mc = 32.0f;
        {
            TerrainQuadTree tree(16, mc);                                  // top node (-8, -8) size 16
            TerrainQuadTree::Node *top = tree.getTopNode();
            CHECK_EQ(top->getX(), -8);
            CHECK_EQ(top->getZ(), -8);
            CHECK_EQ(top->getSize(), 16);
            CHECK(!top->isBoxExtentInitialized());
            CHECK_EQ(top->getBoxExtent().getMin().x, -8.0f * mc);
            CHECK_EQ(top->getBoxExtent().getMax().x, (-8.0f + 16.0f) * mc);
            CHECK_EQ(top->getBoxExtent().getMin().y, 0.0f);

            // only the node functions that do not need chunks are checked
            CHECK(top->nodeEncloses(-8, -8));
            CHECK(top->nodeEncloses(7, 7));
            CHECK(!top->nodeEncloses(8, 0));
            CHECK(!top->nodeEncloses(0, -9));
            CHECK_EQ(top->getQuadrant(0, 0), TerrainQuadTree::Node::NORTHEAST);     // relative to the centre (0, 0): dx = 0, dz = 0 is not < 0
            CHECK_EQ(top->getQuadrant(-1, 0), TerrainQuadTree::Node::NORTHWEST);
            CHECK_EQ(top->getQuadrant(-1, -1), TerrainQuadTree::Node::SOUTHWEST);
            CHECK_EQ(top->getQuadrant(0, -1), TerrainQuadTree::Node::SOUTHEAST);
            // half quadrants (dx = x - cx, dz = z - cz)
            CHECK_EQ(top->getHalfQuadrant(3, 1), TerrainQuadTree::Node::ENE);        // dx 3, dz 1: dx > dz
            CHECK_EQ(top->getHalfQuadrant(1, 3), TerrainQuadTree::Node::NNE);
            CHECK_EQ(top->getHalfQuadrant(2, 2), TerrainQuadTree::Node::NNE);        // dx <= dz -> NNE
            CHECK_EQ(top->getHalfQuadrant(-1, 3), TerrainQuadTree::Node::WNW);        // dx -1, dz 3: -dx > dz fails
            CHECK_EQ(top->getHalfQuadrant(-3, 1), TerrainQuadTree::Node::NNW);
            CHECK_EQ(top->getHalfQuadrant(-3, 3), TerrainQuadTree::Node::WNW);       // -dz == dx... the tie rule of the original
            CHECK_EQ(top->getHalfQuadrant(-1, -3), TerrainQuadTree::Node::SSW);
            CHECK_EQ(top->getHalfQuadrant(-3, -1), TerrainQuadTree::Node::WSW);
            CHECK_EQ(top->getHalfQuadrant(1, -3), TerrainQuadTree::Node::SSE);
            CHECK_EQ(top->getHalfQuadrant(3, -1), TerrainQuadTree::Node::ESE);
            // the world position quadrant is relative to the sphere centre of the extent
            CHECK_EQ(top->getQuadrant(Vector(10.0f, 0.0f, 10.0f)), TerrainQuadTree::Node::NORTHEAST);
            CHECK_EQ(top->getQuadrant(Vector(-10.0f, 0.0f, 10.0f)), TerrainQuadTree::Node::NORTHWEST);
            CHECK_EQ(top->getQuadrant(Vector(-10.0f, 0.0f, -10.0f)), TerrainQuadTree::Node::SOUTHWEST);
            CHECK_EQ(top->getQuadrant(Vector(10.0f, 0.0f, -10.0f)), TerrainQuadTree::Node::SOUTHEAST);
            // distance: inside the (uninitialised) extent in x / z is 0 (y ignored while uninitialised)
            CHECK_EQ(top->getDistanceSquared(Vector(0.0f, 123.0f, 0.0f)), 0.0f);
            // outside by 100 m in x: 100^2
            const float outside = top->getBoxExtent().getMax().x + 100.0f;
            CHECK_EQ(top->getDistanceSquared(Vector(outside, 0.0f, 0.0f)), 10000.0f);
            TerrainQuadTree::setUseDistance2d(true);
            CHECK_EQ(top->getDistanceSquared(Vector(outside, 55.0f, 0.0f)), 10000.0f);
            TerrainQuadTree::setUseDistance2d(false);
            CHECK(top->findChunkNode(nullptr, 1, 1, 1) == nullptr);                 // no sub nodes yet
            CHECK_EQ(top->findNode(-8, -8, 16), top);
            CHECK_EQ(tree.getNumberOfChunks(), 0);
            CHECK(!tree.hasChunk(0, 0, 1));
        }
    }
}

static LONG WINAPI crashHandler(EXCEPTION_POINTERS *ep)
{
    std::printf("CRASH code %08lx at %p\n", ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
    const unsigned long *sp = reinterpret_cast<const unsigned long *>(ep->ContextRecord->Esp);
    for (int i = 0; i < 24; ++i)
        std::printf(" [esp+%02x] %08lx\n", i * 4, sp[i]);
    std::printf(" ebp %08lx eax %08lx ecx %08lx edx %08lx esi %08lx edi %08lx\n", ep->ContextRecord->Ebp, ep->ContextRecord->Eax, ep->ContextRecord->Ecx, ep->ContextRecord->Edx, ep->ContextRecord->Esi, ep->ContextRecord->Edi);
    return EXCEPTION_CONTINUE_SEARCH;
}

int main()
{
    AddVectoredExceptionHandler(1, crashHandler);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    ConfigSharedTerrain::resetToDefaults();

    testTables();
    std::printf("testTables done\n");
    testQuadTree();
    std::printf("testQuadTree done\n");
    std::printf("terrain_appearance_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
