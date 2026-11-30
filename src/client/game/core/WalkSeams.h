// binds the seams that waited for the collision world, the player controller and the third person camera
// WalkSeams.h
//
#ifndef SWG_CLIENT_GAME_CORE_WALKSEAMS_H
#define SWG_CLIENT_GAME_CORE_WALKSEAMS_H

#include "ControllerWireBridge.h"

#include <cstdint>

class ConfigFile;

namespace WalkSeams
{
    // SetupSharedCollision::install with the collision world: binds the terrain hooks of the world, reads the SharedCollision keys (ConfigSharedCollision)
    // installs the world (CollisionWorld::install, BoxTree::install) and the spatial sweep mask for a client (3).  Idempotent.
    void installCollision(const ConfigFile &config);

    // after the object system, the player control and the camera libraries are installed (SetupClientGame): ClientCollisionProperty on StaticObject / TangibleObject
    // the cell lights, the player light and the seams of PlayerCreatureController and the cameras
    void bind();

    // The game connection of the application: `sink` receives every controller message the player's controller sends (GameNetwork::send), `syncStamp` is the clock the
    // messages are stamped with (GameNetwork::getServerSyncStampLong).  Called by the application once it has a connection; a NULL sink removes the binding.
    void bindNetwork(ControllerWireBridge::Sink sink, uint32_t (*syncStamp)());
}

#endif
