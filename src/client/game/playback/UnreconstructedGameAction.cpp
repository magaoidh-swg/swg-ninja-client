// UnreconstructedGameAction.cpp -- see UnreconstructedGameAction.h.
#include "UnreconstructedGameAction.h"

#include "GamePlaybackServices.h"

#include <cstdio>

namespace
{
    int s_updateCount = 0;
}

UnreconstructedGameAction::UnreconstructedGameAction(const PlaybackActionTemplate &playbackActionTemplate, const char *actionClassName, unsigned originalConstructor)
    : PlaybackAction(&playbackActionTemplate), m_actionClassName(actionClassName), m_originalConstructor(originalConstructor)
{
}

UnreconstructedGameAction::~UnreconstructedGameAction() {}

bool UnreconstructedGameAction::update(float, PlaybackScript &)
{
    ++s_updateCount;
    char text[96];
    snprintf(text, sizeof(text), "%s::update (action class not reconstructed)", m_actionClassName);
    GamePlaybackServices::reportUnimplemented(text, m_originalConstructor);
    return false;
}

int UnreconstructedGameAction::getUpdateCount() { return s_updateCount; }
