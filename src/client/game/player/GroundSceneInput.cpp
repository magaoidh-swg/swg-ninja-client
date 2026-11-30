// GroundSceneInput.cpp -- see GroundSceneInput.h.  The floating point expressions follow the original (x87, 53 bit precision control: doubles, every store to
// a float rounds; the yaw keeps its unrounded value in st0 for the comparisons after the stores).
#include "GroundSceneInput.h"

#include "HighFrameRate.h"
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

    namespace
    {
    // the viewport test
    bool hasViewport(const MouseLookInput &in)
    {
        if (in.viewportLeft == in.viewportRight)
            return false;
        if (in.viewportTop == in.viewportBottom)
            return false;
        return true;
    }

    // the movement and the smoothing of the mouse look for a movement of (dx, dy) device units (the original's are whole; the paced path hands it the movement of a
    // frame of the original's pacing scaled to a whole one): `yawValue` (the unrounded yaw that the comparisons use), `yaw` and `pitch`; `previous` updated
    void smooth(const MouseLookInput &in, double dx, double dy, float previous[2], double &yawValue, float &yaw, float &pitch)
    {
        // the movement in radians
        const double a = d(s_mouseSensitivity) * d(k_pi);
        yaw = f((a * dx) / (d(in.viewportRight) - d(in.viewportLeft)));
        pitch = f(((a * dy) * d(k_pitchFactor)) / (d(in.viewportBottom) - d(in.viewportTop)));

        // the smoothing: s = max(0, setting), scale = 1 / (s + 1)
        const float setting = f(in.smoothing);
        const float s = (0.0f < setting) ? setting : 0.0f;
        const float scale = f(d(k_one) / (d(s) + d(k_one)));

        // the previous movement: the same direction and a smaller previous amount are blended in
        yawValue = d(yaw);   // unrounded after the blend
        const float pitchTimesPrevious = f(d(pitch) * d(previous[1]));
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
        previous[0] = f(yawValue);
        previous[1] = pitch;
    }

    // the messages of for the movement of the frame (after the smoothing)
    int route(const MouseLookInput &in, double yawValue, float yaw, float pitch, MouseLookOutput output[2])
    {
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
    }   // namespace

    int mouseLook(const MouseLookInput &in, float previous[2], MouseLookOutput output[2])
    {
        if (!hasViewport(in))
            return 0;
        double yawValue = 0.0;
        float yaw = 0.0f;
        float pitch = 0.0f;
        smooth(in, static_cast<double>(in.mouseDeltaX), static_cast<double>(in.mouseDeltaY), previous, yawValue, yaw, pitch);
        return route(in, yawValue, yaw, pitch, output);
    }

    // ---- new code, no counterpart in the original: the mouse look's smoothing on the frames of the original's pacing ------------------------------------------------
    //
    // The smoothing blends a movement into the previous frame's when it goes on in the same direction and grows: (s * previous + movement) / (s + 1), with s the
    // camera inertia (3.5 by default, 5 in the first person view, twice the inertia while the pointer is shown).  It is a rule of frames: at 30 frames a second a
    // movement that starts loses s / 30 s of itself (the blend never catches up, the deficit is not carried); at 144 frames a second it loses s / 144 s, and a slow
    // movement, which then brings a pixel only every few frames (0 in between resets `previous`), is blended down to 1 / (s + 1) of itself: the original's slow
    // mouse look turns 4.2 times less at 144 frames a second, a quick flick 1.6 times more.
    //
    // The paced path runs the original's smoothing on the original's frames: the movement of the real frames is gathered into the current frame of the original's
    // pacing (OriginalPacing's rule; the real frame in which one ends gives it the movement estimated up to its end, in whole units), and every real frame hands the camera the growth of what
    // the original's smoothing gives that frame's movement so far, as a whole frame's: p * smooth(movement / p) with p the part of the frame elapsed.  When the
    // frame of the original's pacing ends, p is 1: the camera got exactly the original's output for the frame's movement, and `previous` (the scene's +0x60) becomes
    // the original's.  A real frame that is a whole frame of the original's pacing on its own (every frame at and below 30 frames a second) is the original's call
    // itself, bit for bit.
    MouseLookPacing::MouseLookPacing() : m_carry(0.0)
    {
        reset();
    }

    void MouseLookPacing::reset()
    {
        m_carry = 0.0;
        m_movement[0] = m_movement[1] = 0.0;
        m_given[0] = m_given[1] = 0.0;
        m_quiet[0] = m_quiet[1] = 0.0;
    }

    // the original's output for the movement gathered so far as a whole frame's, times the part `p` of the frame (no change of `previous`)
    void MouseLookPacing::target(const MouseLookInput &in, double p, const float previous[2], double &yaw, double &pitch) const
    {
        float scratch[2] = { previous[0], previous[1] };
        double yawValue = 0.0;
        float yawFloat = 0.0f;
        float pitchFloat = 0.0f;
        smooth(in, m_movement[0] / p, m_movement[1] / p, scratch, yawValue, yawFloat, pitchFloat);
        yaw = yawValue * p;
        pitch = d(pitchFloat) * p;
    }

    int MouseLookPacing::step(const MouseLookInput &in, float frameTime, float previous[2], MouseLookOutput output[2])
    {
        if (!HighFrameRate::isActive())
            return mouseLook(in, previous, output);
        if (!hasViewport(in))
            return 0;

        const double before = m_carry;
        bool ended = false;
        static_cast<void>(OriginalPacing::advance(m_carry, frameTime, ended));
        const double dx = static_cast<double>(in.mouseDeltaX);
        const double dy = static_cast<double>(in.mouseDeltaY);
        const double time = d(frameTime);
        const double quietBefore[2] = { m_quiet[0], m_quiet[1] };
        m_quiet[0] = dx != 0.0 ? 0.0 : std::fmin(m_quiet[0] + time, OriginalPacing::kFrameSeconds);
        m_quiet[1] = dy != 0.0 ? 0.0 : std::fmin(m_quiet[1] + time, OriginalPacing::kFrameSeconds);
        if (ended && before == 0.0 && m_carry == 0.0 && m_movement[0] == 0.0 && m_movement[1] == 0.0)
            return mouseLook(in, previous, output);   // a whole frame of the original's pacing on its own: the original's call

        double giveYaw = 0.0;
        double givePitch = 0.0;
        if (!(frameTime > 0.0f))
        {
            // no time: the movement waits for the frame's time
            m_movement[0] += dx;
            m_movement[1] += dy;
            return 0;
        }
        if (ended)
        {
            // the frame of the original's pacing ends in this real frame (OriginalPacing ends them on real frames; the carry is the time past the end).  It gets
            // what the device would have reported at its end, in whole units as the original's frames get them: the movement of this real frame is spread
            // over the time in which it can have come -- this real frame, and the quiet time before it since the axis last moved (at most a frame of the
            // original's pacing: a slow movement brings a pixel every few real frames) -- and the part before the end, rounded, goes to the ending frame, the
            // rest to the next one.  (All of a real frame's movement in the ending frame would make the frames' movements uneven, 4 or 5 real frames each at 144
            // frames a second, and the smoothing would blend where the original's even frames do not; a pixel of a slow movement split by this frame's time alone
            // would go to the wrong frame every few frames, 0 and 2 instead of 1 and 1, and be blended away.)  A long frame is that frame: all of it.
            const double partBefore = (time >= OriginalPacing::kFrameSeconds) ? time : time - m_carry;
            const double firstX = std::round(dx * (quietBefore[0] + partBefore) / (quietBefore[0] + time));
            const double firstY = std::round(dy * (quietBefore[1] + partBefore) / (quietBefore[1] + time));
            m_movement[0] += firstX;
            m_movement[1] += firstY;
            double yaw = 0.0;
            double pitch = 0.0;
            target(in, 1.0, previous, yaw, pitch);
            giveYaw = yaw - m_given[0];
            givePitch = pitch - m_given[1];
            // the original's frame: its smoothing's state
            double yawValue = 0.0;
            float yawFloat = 0.0f;
            float pitchFloat = 0.0f;
            smooth(in, m_movement[0], m_movement[1], previous, yawValue, yawFloat, pitchFloat);
            m_movement[0] = dx - firstX;
            m_movement[1] = dy - firstY;
            m_given[0] = m_given[1] = 0.0;
        }
        else
        {
            m_movement[0] += dx;
            m_movement[1] += dy;
        }
        const double p = m_carry / OriginalPacing::kFrameSeconds;
        if (p > 0.0 && (m_movement[0] != 0.0 || m_movement[1] != 0.0 || m_given[0] != 0.0 || m_given[1] != 0.0))
        {
            double yaw = 0.0;
            double pitch = 0.0;
            target(in, p, previous, yaw, pitch);
            giveYaw += yaw - m_given[0];
            givePitch += pitch - m_given[1];
            m_given[0] = yaw;
            m_given[1] = pitch;
        }
        return route(in, giveYaw, f(giveYaw), f(givePitch), output);
    }

    // InputMapTarget
    uint32_t InputMapTarget::getShiftState() const { return m_map.getShiftState(); }
    void InputMapTarget::appendMessage(int message, float value, uint32_t flags)
    {
        if (MessageQueue *const queue = m_map.getMessageQueue())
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
