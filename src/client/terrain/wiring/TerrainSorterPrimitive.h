// ClientTerrainSorter::PrimitiveNode and the sorter flush / clear callbacks
// TerrainSorterPrimitive.h
//
#ifndef SWG_CLIENT_GAME_CORE_TERRAINSORTERPRIMITIVE_H
#define SWG_CLIENT_GAME_CORE_TERRAINSORTERPRIMITIVE_H

#include "ClientTerrainSorter.h"
#include "clientGraphics/ShaderPrimitive.h"

class TerrainSorterPrimitive : public ShaderPrimitive
{
public:
    explicit TerrainSorterPrimitive(const ClientTerrainSorter::Node &node);
    virtual ~TerrainSorterPrimitive();

    virtual const StaticShader &prepareToView() const;
    virtual const Vector        getPosition_w() const;
    virtual float               getDepthSquaredSortKey() const;
    virtual int                 getVertexBufferSortKey() const;
    virtual void                prepareToDraw() const;
    virtual void                draw() const;

    const ClientTerrainSorter::Node &getNode() const { return m_node; }

    // ShaderPrimitiveSorter::add for every node of the buckets (called from the world cell's pre draw hook).
    struct FlushResult { int nodes; int tiles; };
    static FlushResult flush();
    // destroys the primitives of the frame and the sorter nodes
    static void clear();
    // diagnostics: the totals of the last flush
    static int getLastFlushNodes();
    static int getLastFlushTiles();

private:
    TerrainSorterPrimitive(const TerrainSorterPrimitive &);
    TerrainSorterPrimitive &operator=(const TerrainSorterPrimitive &);

    ClientTerrainSorter::Node m_node;     // copied: the tile pointers stay valid for the frame
};

#endif
