// PlayerMusicManagerMusician.h -- PlayerMusicManager::Musician: the client side state of one creature that plays music (the sound it plays, the queued flourishes,
// its two particle effects) as seen by a listener.
//
#ifndef SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PLAYERMUSICMANAGERMUSICIAN_H
#define SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PLAYERMUSICMANAGERMUSICIAN_H

#include "AudioTypes.h"
#include "CreatureObject.h"
#include "PlayerMusicManager.h"
#include "PlayerMusicManagerParticleSystem.h"
#include "Watcher.h"

#include <cstddef>
#include <list>
#include <string>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PlayerMusicManager::Musician
{
public:
    Musician();
    explicit Musician(CreatureObject *creatureObject);
    ~Musician();

    void alter(float deltaTime);
    void nextFrame(bool lowerVolume);
    void startPlaying();
    void addFlourish(int flourishIndex);
    void startParticleSystem(const std::string &path);

    CreatureObject *getCreatureObject() const;
    int getSampleTime() const;
    const SoundId &getSoundId() const;
    int getQueuedFlourishCount() const;
    int getSongPlaying() const;
    float getTimeSinceFlourish() const { return m_timeSinceFlourish; }
    int getConsecutiveFlourishes() const { return m_consecutiveFlourishCount; }

    bool isAboutToPerformFlourish() const;
    bool isPerforming() const;
    bool isStartingPerformance() const;
    bool isDonePerforming() const { return !isPerforming(); }
    bool isParticleSystemEnabled() const;
    bool isPlayingOutro() const;
    bool isPlayingIntro() const { return m_playingIntro; }

    const PlayerMusicManager::ParticleSystem &getParticleSystem1() const { return m_particleSystem1; }
    const PlayerMusicManager::ParticleSystem &getParticleSystem2() const { return m_particleSystem2; }

private:
    Musician(const Musician &);
    Musician &operator=(const Musician &);

    void stopPlaying();

    typedef std::list<int> Flourishes;

    Watcher<CreatureObject> m_creatureObject;                               // +0x00
    Flourishes *m_queuedFlourishes;                                         // +0x08
    SoundId m_soundId;                                                      // +0x0c
    bool m_playingIntro;                                                    // +0x218
    bool m_playingOutro;                                                    // +0x219
    float m_timeSinceFlourish;                                              // +0x21c
    int m_consecutiveFlourishCount;                                         // +0x220
    PlayerMusicManager::ParticleSystem m_particleSystem1;                   // +0x224
    PlayerMusicManager::ParticleSystem m_particleSystem2;                   // +0x23c
};

SWG_ORIGINAL_LAYOUT(sizeof(PlayerMusicManager::Musician) == 0x254, "Musician is 0x254 bytes (allocates 0x254)");

#endif
