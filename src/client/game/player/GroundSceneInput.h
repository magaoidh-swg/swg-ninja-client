// GroundSceneInput.h -- the two input helpers of the GroundScene (mouse look and the routing of the input events) as functions GroundScene calls; GroundScene itself
// (src/client/game/core) is not edited by this package.
//
#ifndef SWG_CLIENT_GAME_PLAYER_GROUNDSCENEINPUT_H
#define SWG_CLIENT_GAME_PLAYER_GROUNDSCENEINPUT_H

#include "IoEvent.h"

#include <cstdint>

class InputMap;

namespace GroundSceneInput
{
    // mouse look
    enum QueueSlot
    {
        QS_ground = 0x4c,   // scene +0x4c: the ground input map (cameras 0, 1, 2, 4 and the default)
        QS_map50 = 0x50,    // camera 5
        QS_map54 = 0x54,    // camera 6
        QS_map58 = 0x58     // camera 3 (FreeCamera)
    };

    struct MouseLookInput
    {
        float viewportLeft, viewportTop, viewportRight, viewportBottom;   // Camera::getViewport of the active camera
        int mouseDeltaX, mouseDeltaY;                                      // the device axes behind scene +0x5c: **(+0x14) / **(+0x18)
        double smoothing;                                                  // float10: the mouse smoothing setting
        int cameraMode;                                                    // scene +0x9c
        bool flagA2;                                                       // scene +0xa2
        bool disableYaw;
        bool disablePitch;
        bool invertPitch;
    };

    struct MouseLookOutput
    {
        int queueSlot;   // QueueSlot
        int message;     // 0x5a yaw, 0x5b pitch, 0x57 yaw only
        float value;
    };

    // Runs once: `previous` is the pair of floats at scene +0x60 (updated), `output` receives up to two messages; returns how many.
    int mouseLook(const MouseLookInput &input, float previous[2], MouseLookOutput output[2]);

    // the mouse sensitivity (initially 1.0)
    float getMouseSensitivity();
    void setMouseSensitivity(float sensitivity);

    // input event routing -
    // What the routing needs of an InputMap (the original reads the shift state at +0x98c and the message queue at +0xc of the map object).
    class InputTarget
    {
    public:
        virtual ~InputTarget() {}
        virtual uint32_t getShiftState() const = 0;
        virtual void appendMessage(int message, float value, uint32_t flags) = 0;   // MessageQueue::appendMessage on the queue of the map
        virtual void processEvent(const IoEvent &event) = 0;
        virtual void handleRepeats(float elapsedTime) = 0;
    };

    // InputTarget over a real InputMap
    class InputMapTarget : public InputTarget
    {
    public:
        explicit InputMapTarget(InputMap &map) : m_map(map) {}
        virtual uint32_t getShiftState() const;
        virtual void appendMessage(int message, float value, uint32_t flags);
        virtual void processEvent(const IoEvent &event);
        virtual void handleRepeats(float elapsedTime);

    private:
        InputMap &m_map;
    };

    struct InputRoutes
    {
        InputTarget *ground;   // scene +0x4c
        InputTarget *map50;    // scene +0x50
        InputTarget *map54;    // scene +0x54
        InputTarget *map58;    // scene +0x58
    };
    // `mouseTracker` stands for (the tracker at scene +0x5c); it may be NULL
    typedef void (*MouseTracker)(const IoEvent &event);
    void routeInputEvent(const IoEvent &event, int cameraMode, const InputRoutes &routes, MouseTracker mouseTracker);
}

#endif
