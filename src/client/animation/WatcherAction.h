// WatcherAction.h -- an action that stalls its thread for as long as a watched Object is alive.
#ifndef SWG_CLIENT_ANIMATION_WATCHERACTION_H
#define SWG_CLIENT_ANIMATION_WATCHERACTION_H

#include "PlaybackAction.h"
#include "Watcher.h"

class Object;
class WatcherActionTemplate;

class WatcherAction : public PlaybackAction
{
public:
    WatcherAction();
    explicit WatcherAction(const WatcherActionTemplate &actionTemplate);
    virtual ~WatcherAction();

    virtual bool update(float deltaTime, PlaybackScript &script);

    void    setWatcherObject(Object *object);
    Object *getWatcherObject() const;

private:
    Watcher<Object> *m_watcher;   // +8
};

#endif
