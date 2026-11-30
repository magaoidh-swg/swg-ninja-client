// PlaybackAction.cpp -- see PlaybackAction.h.
#include "PlaybackAction.h"

#include "PlaybackActionTemplate.h"

// keep a counted reference on the template
PlaybackAction::PlaybackAction(const PlaybackActionTemplate *playbackActionTemplate) : m_playbackActionTemplate(playbackActionTemplate)
{
    if (m_playbackActionTemplate)
        m_playbackActionTemplate->fetch();
}

// release the template reference
PlaybackAction::~PlaybackAction()
{
    if (m_playbackActionTemplate)
    {
        m_playbackActionTemplate->release();
        m_playbackActionTemplate = nullptr;
    }
}

void PlaybackAction::notifyActorAdded(PlaybackScript &, int) {}
void PlaybackAction::notifyRemovingActor(PlaybackScript &, int) {}
void PlaybackAction::cleanup(PlaybackScript &) {}

// `mov ecx,[this+4]; test; je; call [vtbl+8](script)` -- the template's stop (slot 2)
void PlaybackAction::stop(PlaybackScript &script)
{
    if (m_playbackActionTemplate)
        m_playbackActionTemplate->stop(script);
}

// `fld dword ptr` == 5.0f
float PlaybackAction::getMaxReasonableUpdateTime() const { return 5.0f; }
