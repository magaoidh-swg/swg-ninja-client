// HardpointTargetAction.h -- the runtime action of the "HPTA" playback action template: creates a HardpointObject on a named hardpoint of the defender and makes
// it the attacker's look-at target (so a ranged attacker aims at the defender's hardpoint) for as long as the target lives.
//
#ifndef SWG_CLIENT_GAME_COMBAT_HARDPOINTTARGETACTION_H
#define SWG_CLIENT_GAME_COMBAT_HARDPOINTTARGETACTION_H

#include "PlaybackAction.h"
#include "Watcher.h"

class CreatureController;
class HardpointTargetActionTemplate;
class Object;

class HardpointTargetAction : public PlaybackAction
{
public:
    explicit HardpointTargetAction(const HardpointTargetActionTemplate &actionTemplate);
    virtual ~HardpointTargetAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);
    virtual void stop(PlaybackScript &script);

    Object *getTarget() const { return m_target.getPointer(); }        // test support

private:
    HardpointTargetAction(const HardpointTargetAction &);
    HardpointTargetAction &operator=(const HardpointTargetAction &);

    const HardpointTargetActionTemplate &getOurTemplate() const;
    Object *getAttacker(PlaybackScript &script) const;
    Object *getDefender(PlaybackScript &script) const;
    CreatureController *getAttackerController(PlaybackScript &script) const;
    Object *createTarget(PlaybackScript &script) const;
    void killTarget();

    bool            m_targetCreated;           // +8
    Watcher<Object> m_target;                  // +0xc
    bool            m_hasCreatureController;   // +0x14
};

#endif
