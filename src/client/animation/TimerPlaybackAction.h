// TimerPlaybackAction.h -- waits for a float script variable's worth of seconds.
#ifndef SWG_CLIENT_ANIMATION_TIMERPLAYBACKACTION_H
#define SWG_CLIENT_ANIMATION_TIMERPLAYBACKACTION_H

#include "PlaybackAction.h"

class TimerPlaybackActionTemplate;

class TimerPlaybackAction : public PlaybackAction
{
public:
    explicit TimerPlaybackAction(const TimerPlaybackActionTemplate &actionTemplate);
    virtual ~TimerPlaybackAction();
    virtual bool update(float deltaTime, PlaybackScript &script);

private:
    bool  m_initialized;        // +8
    float m_totalTime;          // +0xc
    float m_accumulatedTime;    // +0x10
};

#endif
