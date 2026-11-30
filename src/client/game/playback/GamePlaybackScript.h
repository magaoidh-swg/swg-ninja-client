// GamePlaybackScript.h -- game level entry points that start the chair / saddle playback scripts.
#ifndef SWG_CLIENT_GAME_PLAYBACK_GAMEPLAYBACKSCRIPT_H
#define SWG_CLIENT_GAME_PLAYBACK_GAMEPLAYBACKSCRIPT_H

class CrcString;
class Object;

class GamePlaybackScript
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static void sitCreatureOnChair(Object &creatureObject, Object &chairObject, int positionIndex);
    static void standFromChair(Object &creatureObject);
    static void sitOnSaddle(Object &riderObject, Object &mountObject, const CrcString &riderHardpointName);
    static void standFromSaddle(Object &riderObject);
};

#endif
