// TerrainModificationHelper.h -- what the client does to a terrain modification layer (a TerrainGenerator::Layer loaded from a .lay file and attached to an object by
// ClientObject::setLayer) so that the ground follows the object: the layer's boundaries are moved to the object's position and turned to its heading, its height constant
// affectors get the ground height found there, and the layer's extent says which part of the terrain has to be rebuilt.
//
#ifndef SWG_SHARED_TERRAIN_TERRAINMODIFICATIONHELPER_H
#define SWG_SHARED_TERRAIN_TERRAINMODIFICATIONHELPER_H

#include "Terrain.h"

namespace swg { namespace terrain {

class TerrainModificationHelper
{
public:
    // Layer::setModificationHeight, every active AffectorHeightConstant of the layer (affector type 1) gets the height, then the active sub layers
    static void setHeight(Layer &layer, float height);
    // the centre of every active boundary of the layer and, recursively, of its active sub layers is moved to `position` (boundary slot +0x30)
    static void setPosition(Layer &layer, const Vec2 &position);
    // the same walk with boundary slot +0x34 (the heading, in radians)
    static void setRotation(Layer &layer, float angle);
};

// the 2D transform turned by `angle` (the sequence of x87 instructions of the original, so that it rounds like the original at the precision control in force)
void rotateTransform2d(Transform2d &transform, float angle);

}} // namespace swg::terrain

#endif
