// ShowAttachedObjectAction.h -- playback action that hides (and later shows again) the object attached to a hardpoint of the actor's skeletal appearance.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SHOWATTACHEDOBJECTACTION_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SHOWATTACHEDOBJECTACTION_H

#include "PlaybackAction.h"

class ShowAttachedObjectActionTemplate;

class ShowAttachedObjectAction : public PlaybackAction
{
public:
    static void install();                                          // memory block manager only
    static void remove();

    explicit ShowAttachedObjectAction(const ShowAttachedObjectActionTemplate &actionTemplate);
    virtual bool update(float deltaTime, PlaybackScript &script);
    virtual void cleanup(PlaybackScript &playbackScript);
    void showObject(PlaybackScript &script);
    bool isObjectHidden() const { return m_objectIsHidden; }

private:
    ShowAttachedObjectAction(const ShowAttachedObjectAction &);
    ShowAttachedObjectAction &operator=(const ShowAttachedObjectAction &);

    bool m_objectIsHidden;      // +8
};

#endif
