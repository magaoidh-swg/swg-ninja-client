// TerrainRiverWater.h -- the water quads of a river affector (AffectorRiver water table).
#ifndef SWG_CLIENT_TERRAIN_WIRING_TERRAINRIVERWATER_H
#define SWG_CLIENT_TERRAIN_WIRING_TERRAINRIVERWATER_H

#include "Vector.h"

#include <vector>

namespace swg { namespace terrain { struct Affector; } }

namespace TerrainRiverWater
{
    // one entry of the list that createSegments fills (0x38 bytes in the original): the four corner vertices of one river segment's water quad and the flow direction
    // (x, z) of the segment, not yet normalised
    struct Segment
    {
        Vector corner[4];       // +0x00 .. +0x2f
        float flowX;            // +0x30
        float flowZ;            // +0x34
    };

    // the water quads of the river path.  Returns the number of segments appended.
    int createSegments(const swg::terrain::Affector &river, std::vector<Segment> &segments);
}

#endif
