// FaceTargetActionTemplate.h -- playback action template for .pst tag "FACE".
#ifndef SWG_CLIENT_GAME_PLAYBACK_FACETARGETACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_FACETARGETACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class FaceTargetActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit FaceTargetActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~FaceTargetActionTemplate();

    int getRotationActorIndex() const { return m_rotationActorIndex; }
    int getTargetActorIndex() const { return m_targetActorIndex; }
    Tag getMaxRotationalSpeedVariable() const { return m_maxRotationalSpeedVariable; }
    Tag getOnTargetThresholdAngleVariable() const { return m_onTargetThresholdAngleVariable; }
    Tag getMaxTimeToLiveVariable() const { return m_maxTimeToLiveVariable; }
    Tag getIgnoreDeadReckoningDurationVariable() const { return m_ignoreDeadReckoningDurationVariable; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    FaceTargetActionTemplate(const FaceTargetActionTemplate &);
    FaceTargetActionTemplate &operator=(const FaceTargetActionTemplate &);

    int       m_rotationActorIndex;   // +0x8
    int       m_targetActorIndex;   // +0xc
    Tag       m_maxRotationalSpeedVariable;   // +0x10
    Tag       m_onTargetThresholdAngleVariable;   // +0x14
    Tag       m_maxTimeToLiveVariable;   // +0x18
    Tag       m_ignoreDeadReckoningDurationVariable;   // +0x1c
};

#endif
