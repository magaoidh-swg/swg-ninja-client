// SpaceRuntimeStubBindings.h -- the bindings of four space seams whose targets are reconstructed.
//
#ifndef SWG_CLIENT_GAME_CORE_SPACERUNTIMESTUBBINDINGS_H
#define SWG_CLIENT_GAME_CORE_SPACERUNTIMESTUBBINDINGS_H

class Object;

namespace SpaceRuntimeStubBindings
{
    void install();            // idempotent

    // exposed for the tests
    void fireBarrelDynamics(Object &object);

    // GroundScene::setCurrentCamera on dynamic_cast<GroundScene *>(Game::getScene); nothing without a GroundScene.  Shared by every seam.
    void setGroundSceneCamera(int cameraId);
}

#endif
