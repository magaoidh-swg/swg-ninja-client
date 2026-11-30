// SaddleExternals.h -- the seams between the client mount layer (SaddleManager) and the classes of other libraries it reaches into.
//
// HardpointObject (clientObject) and VehicleHoverDynamicsClient belong to other libraries;
// until their hooks are bound the saddle code cannot create or recognise those objects.
#ifndef SWG_CLIENT_GAME_MOUNT_SADDLEEXTERNALS_H
#define SWG_CLIENT_GAME_MOUNT_SADDLEEXTERNALS_H

class CrcString;
class Dynamics;
class Object;

namespace SaddleExternals
{
    struct Hooks
    {
        // HardpointObject creation: operator new (MemoryBlockManager) + HardpointObject::HardpointObject(CrcString const &hardpointName).
        // The returned object is owned by the caller (it is attached as a child object of the mount).  Default: UNIMPLEMENTED log, NULL.
        Object *(*createHardpointObject)(const CrcString &hardpointName);
        // dynamic_cast<HardpointObject *>(object) .  When the object IS a HardpointObject the
        // function stores its hardpoint name (the PersistentCrcString at +0xa0) in `name` and returns true.  Default: UNIMPLEMENTED log, false.
        bool (*getHardpointObjectName)(const Object &object, const CrcString *&name);
        // new VehicleHoverDynamicsClient(owner, 0.0f, 0.5f, clientDataFilename) (0x159c bytes in the original).  Default: UNIMPLEMENTED log, NULL.
        Dynamics *(*createVehicleHoverDynamicsClient)(Object &owner, float yaw, float hoverHeight, const char *clientDataFilename);
    };

    Hooks &hooks();
    void resetHooks();
    void unimplemented(const char *what);            // logs "UNIMPLEMENTED: <what>" once per distinct text
    int  getUnimplementedCount();
    void resetUnimplementedLog();
}

#endif
