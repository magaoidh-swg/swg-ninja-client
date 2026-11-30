// HomingTargetAction.h -- the runtime action of the "HTAT" playback action template: a short lived TimerObject that slides from the attacker towards the defender
// and is the attacker's look-at target while it lives, so a ranged attacker's aim follows a homing shot.
//
#ifndef SWG_CLIENT_GAME_COMBAT_HOMINGTARGETACTION_H
#define SWG_CLIENT_GAME_COMBAT_HOMINGTARGETACTION_H

#include "PlaybackAction.h"
#include "Watcher.h"

class CreatureController;
class HomingTargetActionTemplate;
class Object;

class HomingTargetAction : public PlaybackAction
{
public:
    explicit HomingTargetAction(const HomingTargetActionTemplate &actionTemplate);
    virtual ~HomingTargetAction();

    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    Object *getTarget() const { return m_target.getPointer(); }
    bool  isTargetCreated() const { return m_targetCreated; }
    bool  hasCreatureController() const { return m_hasCreatureController; }
    float getTargetFraction() const { return m_targetFraction; }
    float getDeltaTargetFractionPerTime() const { return m_deltaTargetFractionPerTime; }

private:
    HomingTargetAction(const HomingTargetAction &);
    HomingTargetAction &operator=(const HomingTargetAction &);

    const HomingTargetActionTemplate &getOurTemplate() const;
    Object *getAttacker(PlaybackScript &script) const;
    Object *getDefender(PlaybackScript &script) const;
    CreatureController *getAttackerController(PlaybackScript &script) const;
    float getTravelTime(const PlaybackScript &script) const;
    float getStartDistanceFraction(const PlaybackScript &script) const;
    float getEndDistanceFraction(const PlaybackScript &script) const;
    float calculateDeltaTargetFraction(const PlaybackScript &script) const;
    Object *createTarget(const PlaybackScript &script) const;
    void updateTargetPosition(PlaybackScript &script) const;

    bool            m_targetCreated;                // +8
    Watcher<Object> m_target;                       // +0xc
    bool            m_hasCreatureController;        // +0x10
    float           m_targetFraction;               // +0x14
    float           m_deltaTargetFractionPerTime;   // +0x18
};

#endif
