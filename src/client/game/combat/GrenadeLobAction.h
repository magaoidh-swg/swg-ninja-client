// GrenadeLobAction.h -- the runtime action of the "GRLB" playback action template: the grenade throw.  It waits for the attacker's throw animation to signal its
// "throw" message (or to end), takes the grenade object off the attacker's hand hardpoint, lobs it on a ballistic arc (gravity from the script, flight time from
// the script) to a point at most half a metre from the defender (dropped onto the ground with two collision rays), spins it while it flies and plays the
// grenade's "explode" client effect where it lands.  When attacker and defender are not in the same cell the grenade is not shown in flight (it is deleted at
// once) and only the explosion plays.
//
#ifndef SWG_CLIENT_GAME_COMBAT_GRENADELOBACTION_H
#define SWG_CLIENT_GAME_COMBAT_GRENADELOBACTION_H

#include "CrcStrings.h"
#include "PlaybackAction.h"
#include "Vector.h"
#include "Watcher.h"

class CallbackAnimationNotification;
class CellProperty;
class CrcString;
class GrenadeLobActionTemplate;
class Object;

class GrenadeLobAction : public PlaybackAction
{
    friend struct GrenadeLobActionTestAccess;   // tests: puts the action into a state (the differential test starts both sides at S_initialize)

public:
    enum State
    {
        S_setupNotification = 0,
        S_waitingForAnimation = 1,
        S_initialize = 2,
        S_lobbing = 3,
        S_landed = 4
    };

    explicit GrenadeLobAction(const GrenadeLobActionTemplate &actionTemplate);
    virtual ~GrenadeLobAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);

    // a vector of random yaw (Random::random * 2 PI / 2^31 about +y applied to +z) and random length in [minDistance, maxDistance)
    static Vector createRandomVector(float minDistance, float maxDistance);
    // where the grenade lands: the target position plus createRandomVector(0, 0.5), moved onto what a downward collision ray hits (isHit is unused)
    static Vector getTargetPosition(const Object &targetObject, bool isHit);
    // not called by this build: the scaled collision radius of a creature's template, else its appearance sphere radius, else 1
    static float getObjectRadius(const Object &object);

    // the speed ranges of the spin (statics)
    static float getMinPitchSpeed();
    static float getMaxPitchSpeed();
    static float getMinYawSpeed();
    static float getMaxYawSpeed();

    // test support
    State getState() const { return m_state; }
    const Vector &getXzVelocity() const { return m_xzVelocity; }
    float getYAcceleration() const { return m_yAcceleration; }
    float getYStartVelocity() const { return m_yStartVelocity; }
    float getYStartPosition() const { return m_yStartPosition; }
    float getAccumulatedFlyTime() const { return m_accumulatedFlyTime; }
    float getTotalFlyTime() const { return m_totalFlyTime; }
    bool  getShowGrenadeDuringFlight() const { return m_showGrenadeDuringFlight; }
    Object *getGrenade() const { return m_grenade.getPointer(); }
    const Vector &getGrenadeDestination() const { return m_grenadeDestination; }
    const CellProperty *getGrenadeDestinationCell() const { return m_grenadeDestinationCell; }
    const CrcLowerString *getExplodeEffectName() const { return m_explodeEffectName; }
    float getGrenadePitchSpeed() const { return m_grenadePitchSpeed; }
    float getGrenadeYawSpeed() const { return m_grenadeYawSpeed; }
    bool  isGrenadeDeleted() const { return m_grenadeDeleted; }
    bool  hasReceivedThrowMessage() const { return m_receivedThrowMessage; }
    const CrcString &getThrowAnimationMessageName() const { return m_throwAnimationMessageName; }

private:
    GrenadeLobAction(const GrenadeLobAction &);
    GrenadeLobAction &operator=(const GrenadeLobAction &);

    const GrenadeLobActionTemplate &getOurTemplate() const;
    bool getIsHit(const PlaybackScript &script) const;
    bool updateUninitialized(PlaybackScript &script);
    bool updateLobbing(float deltaTime);
    bool updateLanded();
    void stopListening();                                                      // the notification part

    static void staticNotificationCallback(void *context, int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger);
    void notificationCallback(int channel, const CrcString &animationMessage);

    State            m_state;                      // +8
    Vector           m_xzVelocity;                 // +0xc
    float            m_yAcceleration;              // +0x18
    float            m_yStartVelocity;             // +0x1c
    float            m_yStartPosition;             // +0x20
    float            m_accumulatedFlyTime;         // +0x24
    float            m_totalFlyTime;               // +0x28
    bool             m_showGrenadeDuringFlight;    // +0x2c
    Watcher<Object>  m_grenade;                    // +0x30
    Vector           m_grenadeDestination;         // +0x34
    CellProperty    *m_grenadeDestinationCell;     // +0x40
    CrcLowerString  *m_explodeEffectName;          // +0x44 (owned)
    float            m_grenadePitchSpeed;          // +0x48
    float            m_grenadeYawSpeed;            // +0x4c
    bool             m_grenadeDeleted;             // +0x50
    CallbackAnimationNotification *m_animationNotification;   // +0x54
    TemporaryCrcString m_throwAnimationMessageName;   // +0x58
    bool             m_receivedThrowMessage;       // +0x260
};

#endif
