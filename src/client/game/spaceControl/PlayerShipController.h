// PlayerShipController.h -- the controller of the ship the local player pilots: the input map messages (stick, mouse, throttle, weapon fire) fly the ship
// through the client side ShipDynamicsModel, the server model mirrors the last transform that was sent, the transform is sent to the server on a timer, and an
// autopilot (roll level, fully level, turn to a heading, fly to a location, follow a ship) can take over the stick.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_PLAYERSHIPCONTROLLER_H
#define SWG_CLIENT_GAME_SPACECONTROL_PLAYERSHIPCONTROLLER_H

#include "CachedNetworkId.h"
#include "HighFrameRate.h"
#include "NetworkId.h"
#include "ShipController.h"
#include "ShipTimer.h"
#include "Transform.h"
#include "Vector.h"

class ShipUpdateTransformCollisionMessage;

class PlayerShipController : public ShipController
{
public:
    // the modes of m_autopilotMode (switch)
    enum AutopilotMode { AM_rollLevel = 0, AM_fullyLevel = 1, AM_toHeading = 2, AM_toLocation = 3, AM_follow = 4 };

    // reads [ClientGame/PlayerShipController] deadZone through SpaceControlExternals::hooks().configGetFloat (the original reads the process wide ConfigFile)
    static void install();
    static void remove();

    explicit PlayerShipController(ShipObject *newOwner);
    virtual ~PlayerShipController();

    virtual void conclude();
    void receiveTransform(const ShipUpdateTransformCollisionMessage &message);
    virtual void receiveTransform(const ShipUpdateTransformMessage &message);
    virtual void handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags);
    virtual PlayerShipController *asPlayerShipController() { return this; }
    virtual const PlayerShipController *asPlayerShipController() const { return this; }

    bool isVirtualJoystickActive() const { return m_virtualJoystickActive; }
    float getThrottlePosition() const;                                          // 1 while the booster is active
    void setThrottlePosition(float throttlePosition, bool stopAutopilot);
    void lockInputState(bool lock, bool allowTransforms = false);
    bool isInputStateLocked() const { return m_lockInputState; }

    void cancelAutopilot();
    void engageAutopilotRollLevel();
    void engageAutopilotFullyLevel();
    void engageAutopilotToLocation(const Vector &target);
    void engageAutopilotToDirection(const Vector &direction);
    void engageAutopilotFollow(ShipObject &target);
    void matchSpeed(const ShipObject &target);
    ShipObject *getShipToFollow() const;
    bool isFollowing() const { return m_autopilotMode == AM_follow; }
    bool isAutoPilotEngaged() const { return m_autopilotEngaged; }

    // state accessors for tests
    float getThrottleAcceleration() const { return m_throttleAcceleration; }
    float getThrottleRepeatDelay() const { return m_throttleRepeatDelay; }
    bool getSendTransformThisFrame() const { return m_sendTransformThisFrame; }
    bool getSendReliableTransformThisFrame() const { return m_sendReliableTransformThisFrame; }
    int getAutopilotMode() const { return m_autopilotMode; }
    const Vector &getAutopilotTargetHeading() const { return m_autopilotTargetHeading; }   // set by internalEngageAutopilotToDirection
    bool isNearZoneEdge() const { return m_nearZoneEdge; }
    ShipDynamicsModel *getServerShipDynamicsModel() { return m_serverShipDynamicsModel; }

    // Test support: one alter of the throttle key's repeat exactly as realAlter runs it -- the repeat delay counts down by `time`,
    // `changes` CM_shipThrottleChange messages of `value` (the input map's one a frame while the key is held), the decay of the repeat acceleration when there
    // are none -- without the rest of realAlter (no ship dynamics).  The three steps are the ones realAlter calls.
    void alterThrottleRepeatForTesting(float time, int changes, float value);

protected:
    virtual float realAlter(float time);
    virtual void handleNetUpdateTransform(const MessageQueueDataTransform &message);
    virtual void handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message);

private:
    PlayerShipController(const PlayerShipController &);
    PlayerShipController &operator=(const PlayerShipController &);

    void doAutopilot(float &yawPosition, float &pitchPosition, float &rollPosition, float &throttlePosition);
    bool doAutopilotRollLevel(float &rollPosition);
    double doAutopilotTurnToHeading(float &pitchPosition, float &yawPosition);
    void internalEngageAutopilot(int mode);
    void internalEngageAutopilotRollLevel();
    void internalEngageAutopilotFullyLevel();
    void internalEngageAutopilotToLocation(const Vector &target);
    void internalEngageAutopilotToDirection(const Vector &direction);
    void internalEngageAutopilotFollow(ShipObject &target);
    void sendTransform(bool reliable);
    void setThrottlePositionFromJoystick(float joystickThrottlePosition, bool forceOverride);
    void turnOffBooster() const;
    // the throttle key's repeat inside realAlter (three steps with the original's arithmetic, so that alterThrottleRepeatForTesting runs the same code)
    void beginThrottleRepeat(float time);                 // the repeat delay counts down; new code: the pacing of the repeat steps (m_throttleFrames)
    void throttleRepeatChange(float value);               // case CM_shipThrottleChange once the repeat delay ran out
    void decayThrottleRepeat(float time);                 // no throttle change message in this alter: the repeat acceleration relaxes to zero

    ShipDynamicsModel *m_serverShipDynamicsModel;        // +0x18
    ShipTimer m_sendTransformTimer;                      // +0x1c
    bool m_sendTransformThisFrame;                       // +0x24
    ShipTimer m_sendReliableTransformTimer;              // +0x28
    bool m_sendReliableTransformThisFrame;               // +0x30
    Transform m_previousTransform_p;                     // +0x34
    float m_throttlePosition;                            // +0x64
    float m_throttleAcceleration;                        // +0x68
    float m_throttleRepeatDelay;                         // +0x6c
    bool m_virtualJoystickActive;                        // +0x70
    CachedNetworkId m_shipToFollow;                      // +0x78
    uint32_t m_serverToClientLastSyncStamp;              // +0x88
    bool m_lockInputState;                               // +0x8c
    bool m_allowTransformsWhileLocked;                   // +0x8d
    bool m_sentFinalTransform;                           // +0x8e
    bool m_autopilotEngaged;                             // +0x8f
    int m_autopilotMode;                                 // +0x90
    Vector m_autopilotTargetHeading;                     // +0x94
    Vector m_autopilotTargetLocation;                    // +0xa0
    Vector m_autopilotFollowLocation;                    // +0xac
    ShipTimer m_autoLevelTimer;                          // +0xb8
    bool m_inFormation;                                  // +0xc0
    float m_lastJoystickThrottlePosition;                // +0xc4
    NetworkId m_shipThatLastShotPlayer;                  // +0xc8
    bool m_swapRollYawAxes;                              // +0xd0
    bool m_nearZoneEdge;                                 // +0xd1
    float m_throttleDeltaSliderPosition;                 // +0xd4
    float m_throttleDeltaAxisPosition;                   // +0xd8
    bool m_sentAutoPilotEngagedMessage;                  // +0xdc
    bool m_boosterWasActive;                             // +0xdd
    // New code, no counterpart in the original: the two send timers count the frames of the original's 30 frames a second pacing (HighFrameRate.h), as the
    // scheduler's milliseconds count them (OriginalSchedulerFrames: 33 ms each).  [ClientImprovements] off: the frame time.
    OriginalSchedulerFrames m_transformFrames;
    // New code, no counterpart in the original: the throttle key's repeat (CM_shipThrottleChange) adds its acceleration to the throttle once per alter, and
    // the acceleration grows by 0.015 * the alter time per step: a rule of the frame count, which the original ran at 30 frames a second.  While the original's
    // pacing is emulated a step is made only in an alter in which a frame of that pacing ended, with that frame's time (33 ms), so the throttle opens at the
    // original's speed at any frame rate.  [ClientImprovements] off: every alter steps with its own time, as in the original.
    OriginalSchedulerFrames m_throttleFrames;
    float m_throttleStepTime = 0.0f;
    bool m_throttleStepDue = true;
};

#endif
