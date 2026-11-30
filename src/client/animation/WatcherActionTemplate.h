// WatcherActionTemplate.h -- template for WatcherAction (.pst tag "WATR").
#ifndef SWG_CLIENT_ANIMATION_WATCHERACTIONTEMPLATE_H
#define SWG_CLIENT_ANIMATION_WATCHERACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"

class Iff;

class WatcherActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);

    explicit WatcherActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~WatcherActionTemplate();
};

#endif
