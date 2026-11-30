// TimerPlaybackActionTemplate.h -- template for TimerPlaybackAction (.pst tag "TIMR").
#ifndef SWG_CLIENT_ANIMATION_TIMERPLAYBACKACTIONTEMPLATE_H
#define SWG_CLIENT_ANIMATION_TIMERPLAYBACKACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class TimerPlaybackActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);

    explicit TimerPlaybackActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~TimerPlaybackActionTemplate();

    Tag getTimeDurationVariable() const { return m_timeDurationVariable; }

private:
    void load_0000(Iff &iff);

    Tag m_timeDurationVariable;   // +8
};

#endif
