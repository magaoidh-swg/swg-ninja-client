// ShipDebrisSplit.h -- ShipObject::splitShipComponent(object, planes, debris): the object of a destroyed ship (the
// hull or a wing) cut along the planes into DynamicDebrisObject pieces that fly away from where the ship was, each with a velocity of the ship's own plus
// a push away from the ship's center (scaled by a random 0.5 .. 1), a spin from where it sits on the object (scaled by a random 1 .. 8, kept at 4 per axis
// at most, a nearly still piece spins up on its strongest axis), the lifespan of the "shipDebrisLifespan" option and the detail level of
// "shipDestroyDetailBias" for the cut.  The ship library reaches it through ShipObjectExternals::hooks().splitObjectIntoDebris (default: logged UNIMPLEMENTED);
// SpaceCombatInstall::bindShipObjectDestruction binds this.
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SHIPDEBRISSPLIT_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SHIPDEBRISSPLIT_H

#include "Vector.h"

#include <vector>

class Object;
class Plane;
class ShipObject;

namespace ShipDebrisSplit
{
    // thiscall on the ship; `debris`, when given, receives every piece in the world
    bool splitShipComponent(const ShipObject &ship, Object &object, const std::vector<Plane> &planes, std::vector<Object *> *debris);

    // the motion of one piece, for the differential test: `shipVelocity` is the ship's K axis times its speed, `offset` the
    // object's appearance center minus the ship's (world), `pieceCenter` the center of the piece's box turned into the world, `pieceSphereCenter` the
    // piece's appearance sphere center, `objectRadius` the object's appearance sphere radius; two to three draws of Random::random
    void computeMotion(const Vector &shipVelocity, const Vector &offset, const Vector &pieceCenter, const Vector &pieceSphereCenter, float objectRadius,
                       Vector &velocity, Vector &spin);
}

#endif
