// PlayParticleSystemAction.h -- the runtime action of the "PPRT" playback action template: attaches a particle effect appearance (flame thrower, muzzle flash,
// impact) to a hardpoint of a script actor for a duration, with begin / loop / end sounds.
//
#ifndef SWG_CLIENT_GAME_COMBAT_PLAYPARTICLESYSTEMACTION_H
#define SWG_CLIENT_GAME_COMBAT_PLAYPARTICLESYSTEMACTION_H

#include "AudioTypes.h"
#include "PlaybackAction.h"
#include "Watcher.h"

class Object;
class PlayParticleSystemActionTemplate;

class PlayParticleSystemAction : public PlaybackAction
{
public:
    explicit PlayParticleSystemAction(const PlayParticleSystemActionTemplate &actionTemplate);
    virtual ~PlayParticleSystemAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);
    virtual void stop(PlaybackScript &script);

    // test support
    bool    isInitialized() const { return m_initialized; }
    Object *getParticleObject() const { return m_object.getPointer(); }
    float   getDuration() const { return m_duration; }

private:
    PlayParticleSystemAction(const PlayParticleSystemAction &);
    PlayParticleSystemAction &operator=(const PlayParticleSystemAction &);

    const PlayParticleSystemActionTemplate &getOurTemplate() const;
    bool startup(PlaybackScript &script);
    void shutdown(PlaybackScript &script);

    float           m_startupWaitTime;     // +0x8 (0.25: lets the attacker's animation reach the muzzle before the effect starts)
    float           m_startupElapsed;      // +0xc
    bool            m_initialized;         // +0x10
    float           m_duration;            // +0x14
    float           m_elapsed;             // +0x18
    Watcher<Object> m_object;              // +0x1c
    SoundId         m_loopSound;           // +0x24
};

#endif
