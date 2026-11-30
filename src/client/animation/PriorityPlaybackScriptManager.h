// PriorityPlaybackScriptManager.h -- admission control in front of PlaybackScriptManager: a submitted script only plays if it is not trumped by a
// running script that shares an active actor with it.
#ifndef SWG_CLIENT_ANIMATION_PRIORITYPLAYBACKSCRIPTMANAGER_H
#define SWG_CLIENT_ANIMATION_PRIORITYPLAYBACKSCRIPTMANAGER_H

#include <vector>

class Object;
class PlaybackScript;

class PriorityPlaybackScriptManager
{
public:
    typedef std::vector<const Object *> ObjectVector;
    typedef std::vector<const PlaybackScript *> PlaybackScriptVector;

    static bool submitPlaybackScript(PlaybackScript *playbackScript, bool alwaysPlayScript = false);

    // exposed for tests (the original keeps them private)
    static void getPlaybackScriptActors(const PlaybackScript &playbackScript, ObjectVector &actorObjects);
    static void getPlaybackScriptsWithActiveActors(const ObjectVector &actorObjects, PlaybackScriptVector &playbackScripts);
    static int  getMaxPlaybackScriptPriority(const PlaybackScriptVector &playbackScripts);
};

#endif
