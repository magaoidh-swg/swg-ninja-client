// AlignToHardpointAction.h -- the runtime action of the "ALHP" playback action template: moves an actor onto a named hardpoint of another actor (its cell, position
// and orientation), e.g. a creature mounting a vehicle or a seat; a remote creature's controller gets the same transform as its server transform so dead
// reckoning does not pull it back.  The action finishes in the frame it runs.
//
#ifndef SWG_CLIENT_GAME_COMBAT_ALIGNTOHARDPOINTACTION_H
#define SWG_CLIENT_GAME_COMBAT_ALIGNTOHARDPOINTACTION_H

#include "PlaybackAction.h"

class AlignToHardpointActionTemplate;

class AlignToHardpointAction : public PlaybackAction
{
public:
    explicit AlignToHardpointAction(const AlignToHardpointActionTemplate &actionTemplate);
    virtual ~AlignToHardpointAction();

    virtual bool update(float deltaTime, PlaybackScript &script);                           // slot 4 (always false)

private:
    AlignToHardpointAction(const AlignToHardpointAction &);
    AlignToHardpointAction &operator=(const AlignToHardpointAction &);

    const AlignToHardpointActionTemplate &getOurTemplate() const;
};

#endif
