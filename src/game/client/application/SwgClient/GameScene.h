// the first interactive scene of the reconstructed client: a FreeCamera driven by the ground input map
// GameScene.h
//
// The retail GroundScene owns the game cameras, one InputMap per camera whose message queue is the queue of the camera's
// CameraController, and is the IoWin that receives the events from the IoWinManager: processEvent hands every event to the active
// input map (InputMap::processEvent) and the per-frame Update event to InputMap::handleRepeats (key repeats and "level" messages).
// This class (the --debug-scene mode) does the same for one camera, the FreeCamera (retail scene mode 3): arrow keys move it (messages
// 0x7c / 0x55 / 0x52 / 0x53), shift moves it fast (0x99).  The 3D content is a debug scene (ground grid, axes, markers) drawn with the Graphics debug primitives
// in place of the world: the terrain and the objects are drawn by GroundScene in the other modes (this scene logs their absence as UNIMPLEMENTED).
//
// Camera set-up values (GroundScene): near plane ConfigClientGame::getCameraNearPlane, far plane [ClientGame] cameraFarPlane, horizontal field of
// view = cameraFieldOfView * pi * (1/180) (x87: `fld fov; fmul pi; fmul 0.0055555557`).
#ifndef SWG_CLIENT_APPLICATION_GAMESCENE_H
#define SWG_CLIENT_APPLICATION_GAMESCENE_H

#include "IoWin.h"

class CameraController;
class FreeCamera;
class InputMap;
class Vector;

class GameScene : public IoWin
{
public:
    GameScene();
    virtual ~GameScene();

    // Creates the camera, its controller and the ground input map, positions the camera and opens the scene as the top IoWin.  false (logged) when the
    // input map cannot be loaded.
    bool install(int viewportWidth, int viewportHeight);
    void shutdown();

    virtual IoResult processEvent(IoEvent *event);       // GroundScene::processEvent (input map part)

    // one frame of the scene: the camera reads its messages and rebuilds its transform (FreeCamera::alter)
    void update(float elapsedTime);
    // draws the debug scene through the camera (between Graphics::beginScene and Graphics::endScene)
    void render() const;

    bool isQuitRequested() const { return m_quitRequested; }
    FreeCamera *getCamera() const { return m_camera; }
    InputMap *getInputMap() const { return m_inputMap; }
    // world position of the camera (cell space of the world cell)
    Vector getCameraPosition() const;

private:
    GameScene(const GameScene &);
    GameScene &operator=(const GameScene &);

    FreeCamera       *m_camera;
    CameraController *m_controller;      // owned by the camera (Object::setController)
    InputMap         *m_inputMap;
    bool              m_quitRequested;
    bool              m_open;
};

#endif
