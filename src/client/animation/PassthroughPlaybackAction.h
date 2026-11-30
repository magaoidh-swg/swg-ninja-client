// PassthroughPlaybackAction.h -- an action whose update() simply calls the template's update().
#ifndef SWG_CLIENT_ANIMATION_PASSTHROUGHPLAYBACKACTION_H
#define SWG_CLIENT_ANIMATION_PASSTHROUGHPLAYBACKACTION_H

#include "PlaybackAction.h"

class PassthroughPlaybackAction : public PlaybackAction
{
public:
    explicit PassthroughPlaybackAction(const PlaybackActionTemplate &playbackActionTemplate);
    virtual ~PassthroughPlaybackAction();
    virtual bool update(float deltaTime, PlaybackScript &script);
};

#endif
