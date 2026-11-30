// PlaybackScriptManager.h -- owns every running PlaybackScript and updates them once per frame.
#ifndef SWG_CLIENT_ANIMATION_PLAYBACKSCRIPTMANAGER_H
#define SWG_CLIENT_ANIMATION_PLAYBACKSCRIPTMANAGER_H

#include <vector>

class Object;
class PlaybackScript;

class PlaybackScriptManager
{
public:
    typedef std::vector<const PlaybackScript *> ConstPlaybackScriptVector;

    static void install();
    static void remove();
    static void cleanup();                                            // delete every managed script, empty the vector

    static void update(float deltaTime);
    static unsigned long getUpdateCount();                            // reconstruction addition: how many times update ran (GroundScene::alter calls it once per frame)

    static void addPlaybackScript(PlaybackScript *playbackScript);
    static void killPlaybackScript(const PlaybackScript *playbackScript);

    static int                   getPlaybackScriptCount();
    static const PlaybackScript *getPlaybackScript(int index);

    static void                  getPlaybackScriptsForActor(const Object *object, ConstPlaybackScriptVector &playbackScripts);
    static const PlaybackScript *getPlaybackScriptForActorAtIndex(int actorIndex, const Object *object);

    static bool isUpdating();
};

#endif
