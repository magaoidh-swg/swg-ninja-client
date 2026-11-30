// PlayerMusicManager.h -- the player band / performance music: the song table (datatables/performance/performance.iff, "music" rows) and the particle
// effect tables (datatables/player_music/*_particles.iff).
//
#ifndef SWG_CLIENT_GAME_MUSIC_PLAYERMUSICMANAGER_H
#define SWG_CLIENT_GAME_MUSIC_PLAYERMUSICMANAGER_H

#include <string>

class CreatureObject;

class PlayerMusicManager
{
public:
    class Musician;                                                                 // PlayerMusicManagerMusician.h (0x254 bytes in the binary)
    class ParticleSystem;                                                           // PlayerMusicManagerParticleSystem.h (0x18 bytes)

    enum ParticleType
    {
        PT_musicLoopBoring,                 // 0
        PT_musicLoopEntertaining,           // 1
        PT_musicPaused,                     // 2
        PT_musicNotListening,               // 3
        PT_none
    };

    static void install();
    static void remove();
    static bool isInstalled();

    static std::string getMusicParticleSystemPath(ParticleType particleType);
    static std::string getFlourishParticleSystemPath(int skillMod, int flourishCount);
    static std::string getIntroSoundPath(int songIndex);
    static std::string getMainLoopSoundPath(int songIndex);
    static std::string getFlourishSoundPath(int songIndex, int flourishIndex);
    static std::string getOutroSoundPath(int songIndex);
    static int getMaximumFlourishCount();
    // Called with the creature's performance type (CreatureObject+0x824) as the argument: row (performanceType - 1) of the song table, 0 outside
    static int getInstrumentId(int performanceType);
    static int getNumberOfSongs();

    // defined by swg_client_game_performance (PlayerMusicManagerPerformance.cpp)
    static void alter(float deltaTime);
    static void queueFlourish(const CreatureObject *creatureObject, int flourishIndex);
    static void startPerformance(CreatureObject &musician);
    static void stopPerformance(CreatureObject &musician);
    static void checkStatus(const CreatureObject *creatureObject);

private:
    PlayerMusicManager();
};

#endif
