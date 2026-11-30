// SwgCuiGroundRadarColors.h -- the two colour helpers the ground radar blips depend on and that no other package reconstructs yet.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARCOLORS_H
#define SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARCOLORS_H

#include "CuiGameColorManager.h"
#include "UITypes.h"

class Object;
class VectorArgb;

namespace SwgCuiGroundRadarColors
{
    // The category of `object` for the player of Game::getPlayerCreature (T_default without a player or for the player itself).  ignoreTarget skips
    // the look-at / combat target tests (they would hide the real category of the target).
    // The original takes a TangibleObject; a non-tangible Object counts as flagless (the name overlay host passes any object).
    CuiGameColorManager::Type findTypeForObject(const Object &object, bool ignoreTarget);

    // r, g, b, a = (int)(channel * 255) each, truncated (the CRT _ftol)
    UIColor convertColor(const VectorArgb &color);
}

#endif
