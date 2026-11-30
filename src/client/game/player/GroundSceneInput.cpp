// GroundSceneInput.cpp -- see GroundSceneInput.h.  The floating point expressions follow the original's x87 evaluation (53 bit precision control: doubles, every store to
// a float rounds; the yaw keeps its unrounded value in st0 for the comparisons after the stores).
#include "GroundSceneInput.h"

#include "InputMap.h"
#include "MessageQueue.h"

#include <cmath>

namespace
{
    float s_mouseSensitivity = 1.0f;

    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    const float k_pi = 3.1415927f;
    const float k_pitchFactor = 0.4f;
    const float k_one = 1.0f;
}

namespace GroundSceneInput
{
    float getMouseSensitivity() { return s_mouseSensitivity; }
    void setMouseSensitivity(float sensitivity) { s_mouseSensitivity = sensitivity; }

    int mouseLook(const MouseLookInput &in, float previous[2], MouseLookOutput output[2])
    {
        if (in.viewportLeft == in.viewportRight)
            return 0;
        if (in.viewportTop == in.viewportBottom)
            return 0;

        // the movement in radians
        const double a = d(s_mouseSensitivity) * d(k_pi);
        float yaw = f((a * static_cast<double>(in.mouseDeltaX)) / (d(in.viewportRight) - d(in.viewportLeft)));
        float pitch = f(((a * static_cast<double>(in.mouseDeltaY)) * d(k_pitchFactor)) / (d(in.viewportBottom) - d(in.viewportTop)));

        // the smoothing: s = max(0, setting), scale = 1 / (s + 1)
        const float setting = f(in.smoothing);
        const float s = (0.0f < setting) ? setting : 0.0f;
        const float scale = f(d(k_one) / (d(s) + d(k_one)));

        // the previous movement: the same direction and a smaller previous amount are blended in
        double yawValue = d(yaw);   // st0 (unrounded after the blend)
        const float pitchTimesPrevious = f(d(pitch) * d(previous[1]));   // [ebp-0x20]
        if (!(yawValue * d(previous[0]) < 0.0) && !std::isnan(yawValue * d(previous[0])))
        {
            if (std::fabs(d(previous[0])) < std::fabs(yawValue))
            {
                yawValue = (d(s) * d(previous[0]) + yawValue) * d(scale);
                yaw = f(yawValue);
            }
        }
        if (!(d(pitchTimesPrevious) < 0.0) && !std::isnan(d(pitchTimesPrevious)))
        {
            if (std::fabs(d(previous[1])) < std::fabs(d(pitch)))
                pitch = f((d(s) * d(previous[1]) + d(pitch)) * d(scale));
        }

        if (in.disableYaw)
        {
            yawValue = 0.0;
            yaw = 0.0f;
        }
        if (in.disablePitch)
            pitch = 0.0f;
        previous[0] = f(yawValue);   // fst [ecx]
        previous[1] = pitch;
        if (yawValue == 0.0 && pitch == 0.0f)   // an unordered compare continues
            return 0;
        if (in.invertPitch)
            pitch = -pitch;

        int slot;
        bool yawOnly = false;
        switch (in.cameraMode)
        {
        case 0:
        case 1:
        case 2:
            slot = QS_ground;
            break;
        case 3:
            slot = in.flagA2 ? QS_ground : QS_map58;
            break;
        case 5:
            slot = QS_map50;
            break;
        case 6:
            slot = QS_map54;
            break;
        default:   // 4 and everything above 6: yaw only, message 0x57
            slot = QS_ground;
            yawOnly = true;
            break;
        }
        int count = 0;
        if (yawValue != 0.0 || std::isnan(yawValue))
        {
            output[count].queueSlot = slot;
            output[count].message = yawOnly ? 0x57 : 0x5a;
            output[count].value = yaw;
            ++count;
        }
        if (!yawOnly && (pitch != 0.0f || std::isnan(pitch)))
        {
            output[count].queueSlot = slot;
            output[count].message = 0x5b;
            output[count].value = pitch;
            ++count;
        }
        return count;
    }

    // InputMapTarget
    uint32_t InputMapTarget::getShiftState() const { return m_map.getShiftState(); }                               // +0x98c
    void InputMapTarget::appendMessage(int message, float value, uint32_t flags)
    {
        if (MessageQueue *const queue = m_map.getMessageQueue())                                                   // +0xc
            queue->appendMessage(message, value, flags);
    }
    void InputMapTarget::processEvent(const IoEvent &event) { m_map.processEvent(&event); }
    void InputMapTarget::handleRepeats(float elapsedTime) { m_map.handleRepeats(elapsedTime); }

    void routeInputEvent(const IoEvent &event, int cameraMode, const InputRoutes &routes, MouseTracker mouseTracker)
    {
        if (mouseTracker)
            mouseTracker(event);
        bool wheel = event.type == IOET_MouseMove && event.arg2 == IOMT_TranslateZ;
        InputTarget *target;
        switch (cameraMode)
        {
        case 3:
            target = routes.map58;
            wheel = false;
            break;
        case 5:
            target = routes.map50;
            wheel = false;
            break;
        case 6:
            target = routes.map54;
            break;
        default:
            target = routes.ground;
            break;
        }
        if (!target)
            return;
        if (wheel)
            target->appendMessage(target->getShiftState() == 2 ? 0x1f1 : 0xa7, event.arg3, 0);
        target->processEvent(event);
        if (event.type == IOET_Update)
            target->handleRepeats(event.arg3);
    }
}
