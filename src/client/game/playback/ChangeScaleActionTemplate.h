// ChangeScaleActionTemplate.h -- playback action template for .pst tag "SCAL".
#ifndef SWG_CLIENT_GAME_PLAYBACK_CHANGESCALEACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_CHANGESCALEACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class ChangeScaleActionTemplate : public PlaybackActionTemplate
{
public:
    enum BlendMode
    {
        BM_objectToTarget = 0,   // blend from the object's authoritative scale to the target scale
        BM_targetToObject = 1    // blend from the target scale to the object's authoritative scale
    };

    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit ChangeScaleActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~ChangeScaleActionTemplate();

    int getActorIndex() const { return m_actorIndex; }
    BlendMode getBlendMode() const { return m_blendMode; }
    Tag getTargetScaleVariable() const { return m_targetScaleVariable; }
    Tag getTimeDurationVariable() const { return m_timeDurationVariable; }

private:
    void load_0000(Iff &iff);

    ChangeScaleActionTemplate(const ChangeScaleActionTemplate &);
    ChangeScaleActionTemplate &operator=(const ChangeScaleActionTemplate &);

    int       m_actorIndex;   // +0x8
    BlendMode m_blendMode;   // +0xc
    Tag       m_targetScaleVariable;   // +0x10
    Tag       m_timeDurationVariable;   // +0x14
};

#endif
