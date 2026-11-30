// FaceTargetAction.h -- the runtime action of the "FACE" playback action template: yaws a skeletal actor (the attacker of a combat script) towards a target actor at a
// limited rotational speed until it faces it within a threshold angle or its time to live runs out.  A creature controller of the rotating actor is told not to snap
// the creature back to its server transform for a while (CreatureController::setServerSnapDuration, slot 13; RemoteCreatureController keeps the longer window).
//
#ifndef SWG_CLIENT_GAME_COMBAT_FACETARGETACTION_H
#define SWG_CLIENT_GAME_COMBAT_FACETARGETACTION_H

#include "PlaybackAction.h"

class FaceTargetActionTemplate;

class FaceTargetAction : public PlaybackAction
{
public:
    explicit FaceTargetAction(const FaceTargetActionTemplate &actionTemplate);
    virtual ~FaceTargetAction();

    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    bool  isInitialized() const { return m_initialized; }
    float getMaxRotationalSpeed() const { return m_maxRotationalSpeed; }
    float getOnTargetThresholdAngle() const { return m_onTargetThresholdAngle; }
    float getTimeToLive() const { return m_timeToLive; }

    static float getDefaultMaxRotationalSpeed();
    static float getDegreeInRadians();
    static float getDefaultIgnoreDeadReckoningDuration();   // 5.0

private:
    FaceTargetAction(const FaceTargetAction &);
    FaceTargetAction &operator=(const FaceTargetAction &);

    const FaceTargetActionTemplate &getOurTemplate() const;

    bool  m_initialized;              // +8
    float m_maxRotationalSpeed;       // +0xc
    float m_onTargetThresholdAngle;   // +0x10
    float m_timeToLive;               // +0x14
};

#endif
