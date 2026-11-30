// AnimationMessageActionTemplate.h -- playback action template (.pst tag "AMSG"): a trigger that stalls its thread until the actor's primary animation controller
// emits a named animation message.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONMESSAGEACTIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONMESSAGEACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class AnimationMessageActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static PlaybackActionTemplate *create(Iff &iff);

    explicit AnimationMessageActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~AnimationMessageActionTemplate();

    const Tag &getMessageNameVariable() const { return m_messageNameVariable; }
    int        getActorIndex() const { return m_actorIndex; }

private:
    void load_0000(Iff &iff);
    AnimationMessageActionTemplate(const AnimationMessageActionTemplate &);
    AnimationMessageActionTemplate &operator=(const AnimationMessageActionTemplate &);

    Tag m_messageNameVariable;     // +8
    int m_actorIndex;              // +0xc
};

#endif
