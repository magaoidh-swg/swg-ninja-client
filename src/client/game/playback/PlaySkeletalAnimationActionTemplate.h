// PlaySkeletalAnimationActionTemplate.h -- playback action template for .pst tag "PSKA".
#ifndef SWG_CLIENT_GAME_PLAYBACK_PLAYSKELETALANIMATIONACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_PLAYSKELETALANIMATIONACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class PlaySkeletalAnimationActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit PlaySkeletalAnimationActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~PlaySkeletalAnimationActionTemplate();

    // second constructor: used by FireSetupActionTemplate::update to append per-shot animation actions in code
    PlaySkeletalAnimationActionTemplate(int actorIndex, Tag animationNameVariable, bool postureChangeEnabled, Tag newServerPostureVariable);

    int getActorIndex() const { return m_actorIndex; }
    Tag getActionNameVariable() const { return m_animationNameVariable; }
    bool getPostureChangeEnabled() const { return m_postureChangeEnabled; }
    Tag getPostureVariable() const { return m_newServerPostureVariable; }
    bool getFaceTrackingEnabled() const { return m_faceTrackingEnabled; }
    int getFaceTrackTargetActorIndex() const { return m_faceTrackTargetActorIndex; }
    bool getStopAnimationOnAbort() const { return m_stopAnimationOnAbort; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);

    PlaySkeletalAnimationActionTemplate(const PlaySkeletalAnimationActionTemplate &);
    PlaySkeletalAnimationActionTemplate &operator=(const PlaySkeletalAnimationActionTemplate &);

    int       m_actorIndex;   // +0x8
    Tag       m_animationNameVariable;   // +0xc
    bool      m_postureChangeEnabled;   // +0x10
    Tag       m_newServerPostureVariable;   // +0x14
    bool      m_faceTrackingEnabled;   // +0x18
    int       m_faceTrackTargetActorIndex;   // +0x1c
    bool      m_stopAnimationOnAbort;   // +0x20
};

#endif
