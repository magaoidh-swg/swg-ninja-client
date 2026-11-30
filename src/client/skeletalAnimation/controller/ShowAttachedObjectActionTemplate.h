// ShowAttachedObjectActionTemplate.h -- playback action template (.pst tag "SOAT") that hides an object attached to a hardpoint of a skeletal appearance for the
// duration of a script and shows it again.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SHOWATTACHEDOBJECTACTIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SHOWATTACHEDOBJECTACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class ShowAttachedObjectActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static PlaybackActionTemplate *create(Iff &iff);

    explicit ShowAttachedObjectActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~ShowAttachedObjectActionTemplate();

    bool isShowCommand() const { return m_isShowCommand; }
    Tag  getHardpointNameVariable() const { return m_hardpointNameVariable; }
    int  getActorIndex() const { return m_actorIndex; }
    int  getHideCommandThreadIndex() const { return m_hideCommandThreadIndex; }
    int  getHideCommandActionIndex() const { return m_hideCommandActionIndex; }

private:
    void load_0000(Iff &iff);
    ShowAttachedObjectActionTemplate(const ShowAttachedObjectActionTemplate &);
    ShowAttachedObjectActionTemplate &operator=(const ShowAttachedObjectActionTemplate &);

    bool m_isShowCommand;              // +8
    Tag  m_hardpointNameVariable;      // +0xc
    int  m_actorIndex;                 // +0x10
    int  m_hideCommandThreadIndex;     // +0x14
    int  m_hideCommandActionIndex;     // +0x18
};

#endif
