// VehicleHoverProbes.h -- the two terrain probes of the hover vehicle physics: VehicleHoverDynamics::alter asks them where the ground is below the vehicle
// (through VehicleHoverDynamics::externals(), which VehicleHoverBinding binds).
#ifndef SWG_CLIENT_GAME_VEHICLE_VEHICLEHOVERPROBES_H
#define SWG_CLIENT_GAME_VEHICLE_VEHICLEHOVERPROBES_H

class BoxExtent;
class Object;
class Transform;
class Vector;

namespace VehicleHoverProbes
{
    // out receives 10 points (x, y, z each): the centre, the four corners of the bottom face and the same five moved by lookAhead.  False when the box is
    // degenerate (equal x or equal z extent).
    bool sampleBoxExtent(const BoxExtent &extent, const Transform &objectToWorld, float *out30, const Vector &lookAhead);
    bool findMinimumHoverPlane(Object *vehicle, float &deltaRoll, float &deltaPitch, const Vector &lookAhead);
    bool findMinimumHoverHeight(Object *vehicle, float &targetY_w, const Vector &lookAheadVehicle);
}

#endif
