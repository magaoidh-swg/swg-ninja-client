// PlayerMusicManagerPerformance.h -- the band logic of PlayerMusicManager (the part that works on CreatureObject, Musician and ParticleSystem): who is listening to
// whom, which musicians play, the synchronised start / next frame of the band and the not-listening particles.
//
#ifndef SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PLAYERMUSICMANAGERPERFORMANCE_H
#define SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PLAYERMUSICMANAGERPERFORMANCE_H

#include "PlayerMusicManager.h"

namespace PlayerMusicManagerPerformance
{
    // creates the sample finished timer (the part of that sits outside the tables) and registers the tear down in PlayerMusicManager::remove; call after
    // PlayerMusicManager::install().  Idempotent.
    void install();

    // test / diagnostics inspection
    struct State
    {
        int musicianCount;
        int performanceParticleSystemCount;
        int listenerGroupMemberCount;
        bool sampleFinished;
        float startPerformanceTimer;
    };
    State getState();
    // the musician of a creature (NULL when it is not in the band)
    const PlayerMusicManager::Musician *findMusician(const CreatureObject *creature);
    // the performance (not listening) particle system of a creature (NULL when there is none)
    const PlayerMusicManager::ParticleSystem *findPerformanceParticleSystem(const CreatureObject *creature);
    // the end-of-sample callback of the musicians' sounds
    void sampleFinished();
}

#endif
