// ArcTargetAction.h -- the runtime action of the "ATAT" playback action template: a TimerObject that starts above the defender (height multiple of the defender's
// extent radius), offset to one random side, and flies sideways (SimpleDynamics) for the arc time; while it lives it is the attacker's look-at target, so the
// attacker's aim sweeps across the defender.
//
#ifndef SWG_CLIENT_GAME_COMBAT_ARCTARGETACTION_H
#define SWG_CLIENT_GAME_COMBAT_ARCTARGETACTION_H

#include "PlaybackAction.h"
#include "Watcher.h"

class ArcTargetActionTemplate;
class CreatureController;
class Object;

class ArcTargetAction : public PlaybackAction
{
public:
    explicit ArcTargetAction(const ArcTargetActionTemplate &actionTemplate);
    virtual ~ArcTargetAction();

    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    Object *getTarget() const { return m_target.getPointer(); }
    bool isTargetCreated() const { return m_targetCreated; }
    bool hasCreatureController() const { return m_hasCreatureController; }

private:
    ArcTargetAction(const ArcTargetAction &);
    ArcTargetAction &operator=(const ArcTargetAction &);

    const ArcTargetActionTemplate &getOurTemplate() const;
    Object *getAttacker(PlaybackScript &script) const;
    Object *getDefender(PlaybackScript &script) const;
    CreatureController *getAttackerController(PlaybackScript &script) const;
    float getArcTime(const PlaybackScript &script) const;
    float getArcDistanceMultiple(const PlaybackScript &script) const;
    float getArcHeightMultiple(const PlaybackScript &script) const;
    Object *createTarget(PlaybackScript &script) const;

    bool            m_targetCreated;           // +8
    Watcher<Object> m_target;                  // +0xc
    bool            m_hasCreatureController;   // +0x10
};

#endif
