// UnreconstructedGameAction.h -- stand-in for a runtime PlaybackAction class of the game action templates while no factory is installed for it.
//
// The clientGame action templates (UseLightningActionTemplate, ThrowSwordActionTemplate, ...) create their runtime action in
// createPlaybackAction.  Those action classes (UseLightningAction, ThrowSwordAction, ...) drive CreatureObject / weapons
// appearances and live in src/client/game/combat, which installs a factory per class (GamePlaybackServices::setActionFactory).  Without a factory the
// template returns this action: it keeps the script's thread structure
// intact (so indices used by StopActionTemplate / FireSetup etc. stay valid) and finishes on its first update, logging
// "UNIMPLEMENTED <ActionClass> (original ctor 0x....)" once per class.  It does not simulate the action's effect.
#ifndef SWG_CLIENT_GAME_PLAYBACK_UNRECONSTRUCTEDGAMEACTION_H
#define SWG_CLIENT_GAME_PLAYBACK_UNRECONSTRUCTEDGAMEACTION_H

#include "PlaybackAction.h"

class UnreconstructedGameAction : public PlaybackAction
{
public:
    UnreconstructedGameAction(const PlaybackActionTemplate &playbackActionTemplate, const char *actionClassName, unsigned originalConstructor);
    virtual ~UnreconstructedGameAction();

    virtual bool update(float deltaTime, PlaybackScript &script);     // logs UNIMPLEMENTED once, then reports "finished"

    const char *getActionClassName() const { return m_actionClassName; }
    unsigned    getOriginalConstructor() const { return m_originalConstructor; }

    static int getUpdateCount();   // number of update() calls so far (test support)

private:
    const char *m_actionClassName;
    unsigned    m_originalConstructor;
};

#endif
