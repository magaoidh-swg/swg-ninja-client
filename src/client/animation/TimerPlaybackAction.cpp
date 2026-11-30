// TimerPlaybackAction.cpp -- see TimerPlaybackAction.h.
#include "TimerPlaybackAction.h"

#include "PlaybackScript.h"
#include "TimerPlaybackActionTemplate.h"

TimerPlaybackAction::TimerPlaybackAction(const TimerPlaybackActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_initialized(false), m_totalTime(0.0f), m_accumulatedTime(0.0f)
{
}

TimerPlaybackAction::~TimerPlaybackAction() {}

bool TimerPlaybackAction::update(float deltaTime, PlaybackScript &script)
{
    if (!m_initialized)
    {
        const TimerPlaybackActionTemplate *ourTemplate = static_cast<const TimerPlaybackActionTemplate *>(getPlaybackActionTemplate());
        Tag variable = ourTemplate->getTimeDurationVariable();
        if (!script.getFloatVariable(variable, m_totalTime))
            return false;
        // `fld [total]; fcomp [0.0f]; fnstsw; test ah,5; jnp fail` -- jnp is taken only for total < 0 (C0 alone); an unordered
        // compare sets C0 and C2 (even parity), so a NaN duration is ACCEPTED and the timer initialises (it then finishes at once: acc < NaN is false)
        if (m_totalTime < 0.0f)
            return false;
        m_initialized = true;
    }
    m_accumulatedTime += deltaTime;
    return m_accumulatedTime < m_totalTime;
}
