// OverheadMapHost.h -- the draw half of the ground scene's overhead map (OverheadMap, src/client/game/residual keeps its state): the key bound to CMD_radarMap toggles a
// full screen top down map of the player's surroundings that is drawn over the world, with the debug draw of the radar shapes of the objects, the floor outlines of the
// cells of the building the player stands in, the planet map locations, the way points and every creature as a coloured arrow.
//
// In the space branch of render (Game::isSpace) a player inside the cell of a ship has the radar camera on the ship's transform,
// turned to the chase camera's heading in the ship's frame (fpatan) and standing over the player; a pilot in the world cell leaves
// the camera where the reset put it.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RADAR_OVERHEADMAPHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_RADAR_OVERHEADMAPHOST_H

#include "Colors.h"
#include "OverheadMap.h"
#include "Vector.h"

#include <vector>

class IndexedTriangleList;
class Transform;

namespace OverheadMapHost
{
    // installs the host (OverheadMap::setHost) once; later calls change nothing
    void install();
    OverheadMap::Host &get();

    // the colours of the map (VectorArgb a, r, g, b)
    extern const VectorArgb colorTangibleObjects;
    extern const VectorArgb colorOtherObjects;
    extern const VectorArgb colorCellFloor;
    extern const VectorArgb colorCellEdges;
    extern const VectorArgb colorBuildingOutline;
    extern const VectorArgb colorClientPath;
    extern const VectorArgb colorPlayerBorder;
    extern const VectorArgb colorPlayer;

    // the pitch of the radar camera: float(pi) * 0.5f
    float getCameraPitch();

    // the debug draw helpers of the original's translation unit.  The transform's height is dropped (y = 0) outside space.
    void renderIndexedTriangleList(const Transform &transform, const Vector &scale, const IndexedTriangleList &list, const VectorArgb &color);
    void renderLineList(const Transform &transform, const std::vector<Vector> &vertices, const VectorArgb &color);
    void renderLineStrip(const Transform &transform, const std::vector<Vector> &vertices, const VectorArgb &color);

    // the colour of the pulsing way point marker: 0.25 + 1.5 * (fraction < 0.5 ? fraction : 1 - fraction) with fraction = fmod(elapsed, 1)  (x87 at 24 bit)
    float getWaypointOpacity(float elapsedTime);
    // the zoom factor of the way point markers: 1 + clamp((zoom - 25) / 725, 0, 1)
    float getWaypointScale(float radarZoom);
}

#endif
