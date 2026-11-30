// PlayParticleSystemActionTemplate.h -- playback action template for .pst tag "PPRT".
#ifndef SWG_CLIENT_GAME_PLAYBACK_PLAYPARTICLESYSTEMACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_PLAYPARTICLESYSTEMACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

#include <cstddef>

class Iff;

class PlayParticleSystemActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    explicit PlayParticleSystemActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~PlayParticleSystemActionTemplate();

    int getEmittingActorIndex() const { return m_emittingActorIndex; }
    Tag getHardpointNameTag() const { return m_hardpointNameTag; }
    Tag getAppearanceNameTag() const { return m_appearanceNameTag; }
    Tag getTimeDurationTag() const { return m_timeDurationTag; }
    Tag getLoopSoundNameTag() const { return m_loopSoundNameTag; }
    Tag getStartSoundNameTag() const { return m_startSoundNameTag; }
    Tag getStopSoundNameTag() const { return m_stopSoundNameTag; }

private:
    void load_0000(Iff &iff);

    PlayParticleSystemActionTemplate(const PlayParticleSystemActionTemplate &);
    PlayParticleSystemActionTemplate &operator=(const PlayParticleSystemActionTemplate &);

    int       m_emittingActorIndex;   // +0x8
    Tag       m_hardpointNameTag;   // +0xc
    Tag       m_appearanceNameTag;   // +0x10
    Tag       m_timeDurationTag;   // +0x14
    Tag       m_loopSoundNameTag;   // +0x18
    Tag       m_startSoundNameTag;   // +0x1c
    Tag       m_stopSoundNameTag;   // +0x20
};

#endif
