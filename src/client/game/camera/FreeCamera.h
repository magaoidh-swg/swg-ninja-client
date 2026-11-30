// FreeCamera.h -- the debug fly camera of the client: moved by input messages (mouse look, keyboard fly, zoom) in a "free" mode, or orbiting a
// target object in a "chase" mode.
//
//
// Input message numbers (the values the InputMap sends): the enumerators carry the behaviour in their names.
#ifndef SWG_CLIENT_GAME_CAMERA_FREECAMERA_H
#define SWG_CLIENT_GAME_CAMERA_FREECAMERA_H

#include "GameCamera.h"
#include "Watcher.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CellProperty;
class MessageQueue;

#pragma pack(push, 4)
class FreeCamera : public GameCamera
{
public:
    enum Mode
    {
        M_free = 0,    // the position is moved directly
        M_orbit = 1    // the camera turns around the point `distance` in front of it
    };

    enum Message
    {
        MSG_strafeLeft = 0x52,       // sets +0x24e (alter moves along -x)
        MSG_strafeRight = 0x53,      // sets +0x24f (alter moves along +x)
        MSG_moveBackward = 0x55,     // sets +0x24d
        MSG_yaw = 0x5a,              // mode 0, yaw += value
        MSG_pitch = 0x5b,            // mode 0, pitch += value
        MSG_moveForward = 0x7c,      // sets +0x24c
        MSG_fast = 0x99,             // sets +0x250
        MSG_orbitYaw = 0x9e,         // mode 1, yaw += value
        MSG_orbitPitch = 0x9f,       // mode 1, pitch += value
        MSG_slideX = 0xa0,           // mode 1, moves along the camera x axis
        MSG_slideY = 0xa1,           // mode 1, moves along the camera y axis
        MSG_dolly = 0xa2,            // mode 1, changes the distance
        MSG_moveWorldX = 0xa3,       // mode 0, position.x += value
        MSG_moveWorldY = 0xa4,       // mode 0, position.y += value
        MSG_moveWorldZ = 0xa5,       // mode 0, position.z += value
        MSG_moveForwardAlt = 0x200   // sets +0x24c
    };

    FreeCamera();
    virtual ~FreeCamera();

    void setMessageQueue(MessageQueue *queue) { m_inputQueue = queue; }
    MessageQueue *getMessageQueue() const { return m_inputQueue; }

    virtual float alter(float elapsedTime);
    virtual void setActive(bool active);

    Vector getPosition_w() const;
    void setPosition_w(const Vector &position);
    // x, y, z, distance, yaw, pitch; position given in world space.  The binary returns with `ret 8`: a second stack argument exists
    // but is never read; it is kept so that callers that pass it stay source compatible.
    void setDestination_w(const float *destination, int unusedSecondArgument = 0);
    void getDestination_w(float *destination) const;
    void setMode(int mode);
    void setCell(CellProperty *cell);
    void setTarget(Object *target) { m_target = target; }          // inlined in the callers (the watcher assignment)
    Object *getTarget() const { return m_target.getPointer(); }

    int   getMode() const { return m_mode; }
    const Vector &getPosition() const { return m_position; }
    float getDistance() const { return m_distance; }
    float getYaw() const { return m_yaw; }
    float getPitch() const { return m_pitch; }
    bool  isSnapping() const { return m_snapping; }
    CellProperty *getCell() const { return m_cell; }

private:
    FreeCamera(const FreeCamera &);
    FreeCamera &operator=(const FreeCamera &);

    MessageQueue *m_inputQueue;      // +0x248
    bool          m_moveForward;     // +0x24c
    bool          m_moveBackward;    // +0x24d
    bool          m_strafeLeft;      // +0x24e
    bool          m_strafeRight;     // +0x24f
    bool          m_fast;            // +0x250
    Watcher<Object> m_target;        // +0x254 (vptr), +0x258 (target)
    int           m_mode;            // +0x25c
    Vector        m_position;        // +0x260
    float         m_distance;        // +0x26c
    float         m_yaw;             // +0x270
    float         m_pitch;           // +0x274
    Vector        m_destinationPosition;   // +0x278
    float         m_destinationDistance;   // +0x284
    float         m_destinationYaw;        // +0x288
    float         m_destinationPitch;      // +0x28c
    bool          m_snapping;        // +0x290
    float         m_minimumDistance; // +0x294
    float         m_speed;           // +0x298
    CellProperty *m_cell;            // +0x29c
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(FreeCamera) == 0x2a0, "FreeCamera is 0x2a0 bytes");

#endif
