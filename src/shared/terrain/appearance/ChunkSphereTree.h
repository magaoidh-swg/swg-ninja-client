// ChunkSphereTree.h -- SphereTree<ProceduralTerrainAppearance::Chunk const *, ChunkSphereExtentAccessor>: the template instantiation the server terrain appearance keeps its chunks in.
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_CHUNKSPHERETREE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_CHUNKSPHERETREE_H

#include "ProceduralTerrainAppearance.h"
#include "SphereTree.h"

class ChunkSphereExtentAccessor : public BaseSphereTreeAccessor<const ProceduralTerrainAppearance::Chunk *, ChunkSphereExtentAccessor>
{
public:
    // the sphere of the chunk's box extent (extent + 8)
    static Sphere getExtent(const ProceduralTerrainAppearance::Chunk *chunk) { return chunk->getBoxExtent().getSphere(); }
};

typedef SphereTree<const ProceduralTerrainAppearance::Chunk *, ChunkSphereExtentAccessor> ChunkSphereTree;

#endif
