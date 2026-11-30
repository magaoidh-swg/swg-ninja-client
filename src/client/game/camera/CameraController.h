// CameraController.h -- the controller of a game camera: it owns the MessageQueue the camera reads its input messages from.
//
#ifndef SWG_CLIENT_GAME_CAMERA_CAMERACONTROLLER_H
#define SWG_CLIENT_GAME_CAMERA_CAMERACONTROLLER_H

#include "Controller.h"

class CameraController : public Controller
{
public:
    explicit CameraController(Object *camera) : Controller(camera) {}
    virtual ~CameraController() {}
};

#endif
