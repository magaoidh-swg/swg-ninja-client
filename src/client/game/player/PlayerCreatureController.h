// PlayerCreatureController.h -- the controller of the local player's CreatureObject: turns the input map messages of the frame (move forward / back,
// strafe, turn, mouse look, auto run, the light toggle) into movement of the creature, accelerates / decelerates the creature to the target speed, keeps
// it inside the world, and tells the server about it with DataTransform messages (unreliable about every 0.2 s while the transform changes, reliable
// about every 4 s / when the movement stops, see conclude()).  It also owns the target the player selected (a locked target is approached / faced), the
// player light and sends the client commands (CommandQueueEnqueue / Remove) and the TeleportAck of the server transforms.
//
#ifndef SWG_CLIENT_GAME_PLAYER_PLAYERCREATURECONTROLLER_H
#define SWG_CLIENT_GAME_PLAYER_PLAYERCREATURECONTROLLER_H

#include "CreatureController.h"
#include "HighFrameRate.h"
#include "NetworkId.h"
#include "Transform.h"
#include "Unicode.h"
#include "Vector.h"
#include "Watcher.h"

class CreatureObject;
struct PlayerCreatureControllerTestAccess;

class PlayerCreatureController : public CreatureController
{
    friend struct PlayerCreatureControllerTestAccess;   // tests seed / read the private state (no counterpart in the original)

public:
    // The input map message ids realAlter reacts to (the same ids the FreeCamera uses for the shared ones, see FreeCamera.h)
    enum Message
    {
        MSG_axes = 3,                  // MessageQueueDataInputAxes: adds data[1] to the strafe and data[2] to the forward input, the message is consumed
        MSG_toggleLight = 4,           // the player light is destroyed when it exists, created otherwise
        MSG_strafeLeft = 0x52,         // strafe input -1
        MSG_strafeRight = 0x53,        // strafe input +1
        MSG_moveBackward = 0x55,       // forward input -1
        MSG_moveForward = 0x7c,        // forward input +1
        MSG_mouseYaw = 0x88,           // value: the mouse yaw delta; turns the character (or strafes in mouse look)
        MSG_toggleRun = 0x99,          // inverts "run when moving" for this frame
        MSG_strafeAnalogA = 0x9b,      // strafe input += value
        MSG_strafeAnalogB = 0x9c,      // strafe input += value
        MSG_toggleAutoRun = 0x1f2,     // toggles auto run (cleared when a target is locked)
        MSG_mouseControlStart = 0x1ff, // auto run off, mouse control state 1 / 2
        MSG_moveForwardAlt = 0x200,    // mouse control: re-centres the cursor (state 2) or steps forward (state 1)
        MSG_stopAutoRun = 0x201        // auto run off
    };

    explicit PlayerCreatureController(Object *newOwner);
    virtual ~PlayerCreatureController();

    static void install();
    static void remove();                                       // the exit chain function
    static bool isInstalled();

    // the saved option "runWhenMoving"
    static void setRunWhenMoving(bool run);
    static bool getRunWhenMoving();

    // the debug flags of the section "ClientGame/PlayerCreatureController" (not registered with DebugFlags here: plain statics)
    static bool debugFlagReport() ;                             // "debugReport"
    static void setDebugFlags(bool report, bool printClosestObject, bool logTransformUpdates, bool renderServerTransform, bool logServerMovementData);
    static bool debugFlagLogTransformUpdates();

    // The static state of the movement code, for tests and for the teleport / warp code of the game
    static bool getForceSend();
    static void setForceSend(bool force);
    static bool getResendPending();                             // the resend burst: transforms are sent every frame for a while
    static void setResendPending(bool pending);
    static float getSmoothedTurn();
    static void resetStaticState();                             // test support: the initial values of the statics
    // test support (no counterpart in the original): the float statics smoothed turn / idle resend timer / resend burst
    // timer / periodic timer
    static void setStaticTimers(float smoothedTurn, float idleResendTimer, float burstResendTimer, float periodicTimer);
    static void getStaticTimers(float &smoothedTurn, float &idleResendTimer, float &burstResendTimer, float &periodicTimer);

    virtual void conclude();
    virtual void handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags);
    virtual float getTransformSendSpeed() const;
    virtual bool isMoving() const;
    virtual void slot15(float speed);                           // slot 15 (stores the current speed)
    virtual float getTargetSpeed() const;

    // the camera tells the controller its yaw; the value is only taken over when it moved by more than 0.001 radians
    void setCameraYaw(float yaw, bool moveRelativeToCamera);
    float getCameraYaw() const { return m_cameraYaw; }
    bool getMoveRelativeToCamera() const { return m_moveRelativeToCamera; }
    float getCurrentSpeed() const { return m_currentSpeed; }
    float getUnreliableTimer() const { return m_unreliableTimer; }
    float getReliableTimer() const { return m_reliableTimer; }
    bool isUnreliableDue() const { return m_unreliableDue; }
    bool isReliableDue() const { return m_reliableDue; }
    bool isAutoRunning() const { return m_autoRun; }
    int getMouseControlState() const { return m_mouseControlState; }
    float getInputActiveTime() const { return m_inputActiveTime; }
    const Transform &getLastSentTransform() const { return m_lastSentTransform; }
    const Transform &getLastReliableTransform() const { return m_lastReliableTransform; }
    Object *getLight() const { return m_light; }
    const Vector &getTargetDirection() const { return m_targetDirection; }
    const Unicode::String &getTargetName() const { return m_targetName; }

    // sends the transform as a DataTransform (0x71) controller message with flags 0x2b (movement counter + 1, the speed field 0)
    void sendDataTransform(const Transform &transform);
    // the callback runs once when the intended target of the player changed (the reference target is remembered)
    typedef void (*TargetCallback)(void *data);
    void setTargetChangedCallback(TargetCallback callback, void *data);
    // TeleportAck (0x13f): the server transform with that counter was applied
    void sendTeleportAck(int sequence);
    // CommandQueueEnqueue (0x116)
    void sendCommandQueueEnqueue(uint32_t sequenceId, uint32_t commandHash, const NetworkId &target, const Unicode::String &params);
    // CommandQueueRemove (0x117); sequence 0 clears the queue of the server
    void sendCommandQueueRemove(uint32_t sequenceId);
    // select (or clear with NULL) the target the player faces; announces the change in the chat window
    void setTarget(Object *target);
    Object *getTarget() const { return m_target.getPointer(); }
    // creates the player light when it does not exist
    void createLight();

    // the speed factor of the slope below the creature (1.0 on level ground / in buildings, down to the creature's slopeModPercent on steep ground)
    static double getSlopeSpeedFactor(Object *creature);
    // the movement input that approaches the locked target (out), and the target direction in the target's frame (targetDirection, also in/out)
    static void computeTargetApproach(float yaw, Object *owner, Object *target, Vector &out, Vector &targetDirection);

protected:
    virtual float realAlter(float time);
    virtual void handleNetUpdateTransform(const MessageQueueDataTransform &message);
    virtual void handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message);

private:
    PlayerCreatureController(const PlayerCreatureController &);
    PlayerCreatureController &operator=(const PlayerCreatureController &);

    void periodicCheck(float time);
    void updateLight(Object *owner, bool mounted);              // the light block of realAlter
    void clampToWorld(Object *mover);
    void sendTransformUpdate(const Transform &transform, bool reliable, Object *cell);

    int m_unusedWord;                              // +0x58
    float m_cameraYaw;                             // +0x5c
    bool m_moveRelativeToCamera;                   // +0x60
    float m_currentSpeed;                          // +0x64
    float m_unreliableInterval;                    // +0x68
    float m_unreliableTimer;                       // +0x6c
    bool m_unreliableDue;                          // +0x70
    Transform m_lastSentTransform;                 // +0x74
    float m_reliableInterval;                      // +0xa4
    float m_reliableTimer;                         // +0xa8
    bool m_reliableDue;                            // +0xac
    Transform m_lastReliableTransform;             // +0xb0
    TargetCallback m_targetCallback;               // +0xe0
    void *m_targetCallbackData;                    // +0xe4
    NetworkId m_callbackReferenceTarget;           // +0xe8
    Watcher<Object> m_target;                      // +0xf0
    Vector m_targetDirection;                      // +0xf4
    bool m_autoRun;                                // +0x100
    int m_mouseControlState;                       // +0x104
    Object *m_light;                               // +0x108
    Watcher<Object> m_unusedWatcher;               // +0x10c
    Transform m_unusedTransform;                   // +0x114
    Unicode::String m_targetName;                  // +0x144
    float m_inputActiveTime;                       // +0x150
    float m_unscaledSpeed;                         // +0x154
    // New code, no counterpart in the original: the DataTransform timers count the frames of the original's 30 frames a second pacing
    // (HighFrameRate.h), so the server sees the transforms at the original's rhythm whatever the frame rate; [ClientImprovements] off: the frame time.
    // The frames are counted as the scheduler's milliseconds count them (OriginalSchedulerFrames: 33 ms each, the original's alter time of a 1/30 s frame)
    OriginalSchedulerFrames m_transformFrames;
    // New code (improved path only): realAlter's timer step ended a frame of the original's pacing in this frame; conclude sends a DataTransform only
    // then (and clears it), so at most one leaves per frame of the original's pacing, as at 30 frames a second (such frames end on real frames, so two sends can
    // be up to one real frame closer than 1/30 s).  Not read when the pacing is off
    bool m_transformSendFrame;
};

#endif
