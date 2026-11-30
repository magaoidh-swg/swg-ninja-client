// FreeChaseCamera.h -- the third person camera that follows a creature (or a ship): it keeps an offset above the target, orbits it with the input
// messages (yaw, pitch, spin, zoom steps), pulls in when something is in the way and switches to the first person view when the distance becomes
// small enough.
//
#ifndef SWG_CLIENT_GAME_CAMERA_FREECHASECAMERA_H
#define SWG_CLIENT_GAME_CAMERA_FREECHASECAMERA_H

#include "GameCamera.h"
#include "Watcher.h"

#include <map>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MessageQueue;

#pragma pack(push, 4)
class FreeChaseCamera : public GameCamera
{
public:
    // messages of the input map: numbers the alter function reacts to
    enum Message
    {
        MSG_yawRate = 1,            // yaw delta += value * time
        MSG_pitchRate = 2,          // pitch delta += value * time
        MSG_yaw = 0x5a,             // yaw delta += value
        MSG_pitch = 0x5b,           // pitch delta += value
        MSG_zoomStep = 0x5c,        // value > 0 zooms in one setting, value <= 0 out
        MSG_freeLook = 0x5d,        // in free look mode the yaw rotates the camera instead of the target heading
        MSG_resetSpin = 0x5e,       // spin yaw := 0
        MSG_toggleMode = 0x61,      // chase <-> free look
        MSG_toggleSpin = 0x63,      // the camera spins around the target
        MSG_mouseYaw = 0x88,        // yaw input of the mouse (ignored while mouse look is off)
        MSG_zoomStepAlt = 0xa7      // same as 0x5c
    };

    // Reads camera/freechasecamera.iff through CameraExternals::hooks.loadFile (a missing file leaves the tables empty, as in the original).
    FreeChaseCamera();
    virtual ~FreeChaseCamera();

    void setMessageQueue(MessageQueue *queue) { m_inputQueue = queue; }
    void setTarget(Object *target);
    Object *getTarget() const { return m_target.getPointer(); }
    virtual void setActive(bool active);
    virtual float alter(float elapsedTime);

    void updateTargetOffset();
    void setHidden(bool hidden);
    bool isHidden() const { return m_hidden; }
    // a callback that runs once when the hidden state changes
    typedef void (*Callback)(void *data);
    void setCallback(Callback callback, void *data);
    void setZoomScale(float scale);                              // ignored when negative

    static void setCameraMode(int mode);
    static int  getCameraMode();
    static void setZoomSpeed(float speed);
    static void setSingleRayCollision(bool singleRay);           // one ray from the camera, otherwise four rays offset by 0.25
    // test / integration seams (no counterpart in the original): the statics of the class
    static int   getCurrentSetting();
    static void  setCurrentSetting(int setting);
    static float getPitch();
    static void  setPitch(float pitch);
    static float getSpinYawSpeed();
    static void  setSpinYawSpeed(float speed);
    static float getMaximumPitch();
    static void  installStaticInitialisers();                    // done on first use
    static void  resetStatics();                                 // test support

    // state accessors (tests / the scene)
    float getYaw() const { return m_yaw; }
    float getDistance() const { return m_distance; }
    int   getZoomLevelCount() const { return m_zoomLevelCount; }
    float getZoomLevel(int index) const { return m_zoomLevels[index]; }
    const Vector &getTargetOffset() const { return m_targetOffset; }
    const Vector &getCurrentOffset() const { return m_currentOffset; }

private:
    FreeChaseCamera(const FreeChaseCamera &);
    FreeChaseCamera &operator=(const FreeChaseCamera &);

    typedef std::map<int, Vector> OffsetMap;

    void collideSingleRay();                       // the single ray block of alter
    void collideOffsetRays(Object *ship);            // the four ray block of alter
    void moveBack();

    MessageQueue *m_inputQueue;      // +0x248
    Watcher<Object> m_target;        // +0x24c (vptr), +0x250 (target)
    unsigned char m_postureKey;      // +0x254
    int           m_stateKeyLow;     // +0x258
    int           m_stateKeyHigh;    // +0x25c
    Vector        m_targetOffset;    // +0x260
    Vector        m_currentOffset;   // +0x26c
    float         m_yaw;             // +0x278
    float         m_spinYaw;         // +0x27c
    float         m_targetDistance;  // +0x280
    float         m_zoomScale;       // +0x284
    float         m_targetRadius;    // +0x288
    float         m_distance;        // +0x28c
    bool          m_hidden;          // +0x290
    float         m_yawVelocity;     // +0x294
    int           m_zoomLevelCount;  // +0x298
    float        *m_zoomLevels;      // +0x29c
    float         m_firstPersonRatio;   // +0x2a0
    Vector        m_defaultOffset;   // +0x2a4
    OffsetMap    *m_postureOffsets;  // +0x2b0 (posture -> offset)
    OffsetMap    *m_stateOffsets;    // +0x2b4 (posture << 16 | state -> offset)
    Callback      m_callback;        // +0x2b8
    void         *m_callbackData;    // +0x2bc
    bool          m_callbackFlag;    // +0x2c0
    bool          m_spinning;        // +0x2c1
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(FreeChaseCamera) == 0x2c4, "FreeChaseCamera is 0x2c4 bytes here (the retail class is 0x2c8 with the tail alignment)");

#endif
