// PassthroughPlaybackAction.cpp -- see PassthroughPlaybackAction.h.
#include "PassthroughPlaybackAction.h"

#include "PlaybackActionTemplate.h"

PassthroughPlaybackAction::PassthroughPlaybackAction(const PlaybackActionTemplate &playbackActionTemplate)
    : PlaybackAction(&playbackActionTemplate)
{
}

PassthroughPlaybackAction::~PassthroughPlaybackAction() {}

bool PassthroughPlaybackAction::update(float deltaTime, PlaybackScript &script)
{
    const PlaybackActionTemplate *actionTemplate = getPlaybackActionTemplate();
    if (actionTemplate)
        return actionTemplate->update(deltaTime, script);
    return false;
}
