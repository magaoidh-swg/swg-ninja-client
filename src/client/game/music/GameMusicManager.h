// GameMusicManager.h -- ambient sound / event music of the game scene: environment block ambience, first-visit / sunrise / sunset music, combat,
// incapacitation and death stingers, space combat music.
//
#ifndef SWG_CLIENT_GAME_MUSIC_GAMEMUSICMANAGER_H
#define SWG_CLIENT_GAME_MUSIC_GAMEMUSICMANAGER_H

#include "MusicExternals.h"

#include <string>

class NetworkId;
class Object;

class GameMusicManager
{
public:
    enum Event
    {
        E_none,
        E_enter,
        E_exit,
        E_spaceEnter,
        E_spaceExit,
        E_death,
        E_incapacitation,
        E_sunrise,
        E_sunset
    };

    static void install();
    static void remove();

    static void setReferenceObject(const Object *referenceObject);
    static void setMusicTrackOverride(const char *soundTemplateName);
    static void setSoundTrackOverride(const char *soundTemplateName);
    static void update(float elapsedTime);
    static void startCombatMusic(const NetworkId &attacker);
    static float computeWaterVolume();                              // min(water, 12) / 12 over the 5 x 5 chunks around the reference object

    // ---- state read-back for tests and diagnostics (the original keeps all of this in file statics) -----------------------------------------
    struct State
    {
        const char *currentAmbient1SoundTemplateName;
        const char *currentAmbient2SoundTemplateName;
        const char *currentMusicSoundTemplateName;
        int currentAmbient1SoundId;
        int currentAmbient2SoundId;
        int currentSoundSoundId;
        int currentMusicSoundId;
        bool overrideMusic;
        int event;
        int lastPosture;
        bool lastCombatState;
        bool lastDay;
        bool lastSpaceCombatState;
        int lastSpaceCombatEnterIndex;
        int numberOfEnterSounds, numberOfExitSounds, numberOfDeathSounds, numberOfIncapacitationSounds;
        int numberOfSpaceEnterSounds, numberOfSpaceExitSounds;
        int numberOfEnvironmentBlocksPlayed, numberOfInteriorBlocksPlayed;
        int numberOfAttackers;
        float spaceCombatTimerElapsed;
    };
    static State getState();
    static const char *getCombatEnterSound(int index);
    static const char *getCombatExitSound(int index);
    static const char *getDeathSound(int index);
    static const char *getIncapacitationSound(int index);
    static const char *getSpaceEnterSound(int index);
    static const char *getSpaceExitSound(int index);
    static const char *getWaterSound();                             // null when the file has no WATR chunk
    static void setEvent(int event);                                // test hook

private:
    GameMusicManager();
};

#endif
