// StructureSeams.h -- binds the seams of the structure outline objects (StructureVisualExternals of src/client/game/structure) to the reconstructed terrain, render world and
// ribbon appearance.
//
#ifndef SWG_CLIENT_GAME_CORE_STRUCTURESEAMS_H
#define SWG_CLIENT_GAME_CORE_STRUCTURESEAMS_H

namespace StructureSeams
{
    // after the object system, the terrain and the structure install (SetupClientGame; TerrainSeams::bind calls it); idempotent
    void bind();
}

#endif
