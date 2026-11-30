// WaitForBoltAction.h -- the runtime action of the "WFBO" playback action template: keeps its script thread waiting for as long as a bolt (blaster bolt, projectile)
// takes to fly from the attacker to the defender, so the defender's hit reaction plays when the bolt arrives.
//
#ifndef SWG_CLIENT_GAME_COMBAT_WAITFORBOLTACTION_H
#define SWG_CLIENT_GAME_COMBAT_WAITFORBOLTACTION_H

#include "PlaybackAction.h"

class WaitForBoltActionTemplate;

class WaitForBoltAction : public PlaybackAction
{
public:
    explicit WaitForBoltAction(const WaitForBoltActionTemplate &actionTemplate);
    virtual ~WaitForBoltAction();

    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    bool  isInitialized() const { return m_initialized; }
    float getTimeRemaining() const { return m_timeRemaining; }

    static float getDefaultBoltSpeed();

private:
    WaitForBoltAction(const WaitForBoltAction &);
    WaitForBoltAction &operator=(const WaitForBoltAction &);

    const WaitForBoltActionTemplate &getOurTemplate() const;

    bool  m_initialized;     // +8
    float m_timeRemaining;   // +0xc
};

#endif
