// UnreconstructedGameAction.h -- stand-in for the runtime PlaybackAction classes of the game action templates that are not reconstructed yet.
//
// The clientGame action templates (UseLightningActionTemplate, ThrowSwordActionTemplate, ...) create their runtime action in
// createPlaybackAction.  Those action classes (UseLightningAction, ThrowSwordAction, ...) drive CreatureObject / weapons /
// appearances and belong to the object layer.  Until they exist the template returns this action: it keeps the script's thread structure
// intact (so indices used by StopActionTemplate / FireSetup etc. stay valid) and finishes on its first update, logging
// "UNIMPLEMENTED <ActionClass>::update (action class not reconstructed)" once per class.  It does not simulate the action's effect.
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
