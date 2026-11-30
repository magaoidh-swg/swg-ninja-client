// CameraPlayerBinding.h -- binds the CameraExternals seams of the clientGame cameras (FreeChaseCamera, GameCamera) to the real CreatureObject /
// PlayerCreatureController, so that the chase camera follows the player: the camera asks the creature for its states, posture, scale, mount and turn rate, tells the
// PlayerCreatureController the camera yaw (setCameraYaw, called by FreeChaseCamera::alter) and reads its speed (virtual slot 12).
//
#ifndef SWG_CLIENT_GAME_PLAYER_CAMERAPLAYERBINDING_H
#define SWG_CLIENT_GAME_PLAYER_CAMERAPLAYERBINDING_H

namespace CameraPlayerBinding
{
    void install();
    bool isInstalled();
}

#endif
