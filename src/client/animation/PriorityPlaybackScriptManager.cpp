// PriorityPlaybackScriptManager.cpp -- see PriorityPlaybackScriptManager.h.
#include "PriorityPlaybackScriptManager.h"

#include "ConfigClientAnimation.h"
#include "Fatal.h"
#include "PlaybackScript.h"
#include "PlaybackScriptManager.h"
#include "Random.h"

#include <algorithm>

namespace
{
    PriorityPlaybackScriptManager::ObjectVector         s_actorObjects;
    PriorityPlaybackScriptManager::PlaybackScriptVector s_playbackScripts;
}

bool PriorityPlaybackScriptManager::submitPlaybackScript(PlaybackScript *playbackScript, bool alwaysPlayScript)
{
    if (alwaysPlayScript)
    {
        PlaybackScriptManager::addPlaybackScript(playbackScript);
        return true;
    }
    if (!playbackScript)
    {
        WarningStrictFatal("playbackScript is NULL, ignoring.");
        return false;
    }
    if (ConfigClientAnimation::getDisableCombatTrumping())
    {
        PlaybackScriptManager::addPlaybackScript(playbackScript);
        return true;
    }

    s_actorObjects.clear();
    getPlaybackScriptActors(*playbackScript, s_actorObjects);
    s_playbackScripts.clear();
    getPlaybackScriptsWithActiveActors(s_actorObjects, s_playbackScripts);

    if (!s_playbackScripts.empty())
    {
        const int submittedPriority = playbackScript->getPriority();
        const int maxCurrentPriority = getMaxPlaybackScriptPriority(s_playbackScripts);
        // a lower priority, or an equal priority and a coin toss (random % 101 > 50): the submitted script is thrown away
        if (submittedPriority < maxCurrentPriority || (maxCurrentPriority == submittedPriority && (Random::random() % 101) > 50))
        {
            delete playbackScript;
            return false;
        }
    }

    // accepted: kill the conflicting scripts (iterating a copy of the scratch list, killPlaybackScript touches the manager's own vector only)
    for (size_t i = 0; i < s_playbackScripts.size(); ++i)
        PlaybackScriptManager::killPlaybackScript(s_playbackScripts[i]);
    PlaybackScriptManager::addPlaybackScript(playbackScript);
    return true;
}

// every actor slot of the script that isActorActive, as the Object pointers
void PriorityPlaybackScriptManager::getPlaybackScriptActors(const PlaybackScript &playbackScript, ObjectVector &actorObjects)
{
    const int count = playbackScript.getSupportedActorCount();
    for (int i = 0; i < count; ++i)
        if (playbackScript.isActorActive(i))
            actorObjects.push_back(playbackScript.getActor(i));
}

// running scripts that hold at least one of `actorObjects` as an ACTIVE actor
void PriorityPlaybackScriptManager::getPlaybackScriptsWithActiveActors(const ObjectVector &actorObjects, PlaybackScriptVector &playbackScripts)
{
    const int count = PlaybackScriptManager::getPlaybackScriptCount();
    for (int i = 0; i < count; ++i)
    {
        const PlaybackScript *script = PlaybackScriptManager::getPlaybackScript(i);
        if (!script)
        {
            WarningStrictFatal("NULL PlaybackScript instance index [%d] of count [%d].", i, count);
            continue;
        }
        const int actorCount = script->getSupportedActorCount();
        for (int actorIndex = 0; actorIndex < actorCount; ++actorIndex)
        {
            const Object *object = script->getActor(actorIndex);
            if (object && script->isActorActive(actorIndex))
            {
                if (std::find(actorObjects.begin(), actorObjects.end(), object) != actorObjects.end())
                {
                    playbackScripts.push_back(script);
                    break;
                }
            }
        }
    }
}

// the largest priority in the list (the first one wins a tie), -1 for an empty list
int PriorityPlaybackScriptManager::getMaxPlaybackScriptPriority(const PlaybackScriptVector &playbackScripts)
{
    if (playbackScripts.empty())
        return -1;
    const PlaybackScript *best = playbackScripts[0];
    for (size_t i = 1; i < playbackScripts.size(); ++i)
        if (best->getPriority() < playbackScripts[i]->getPriority())
            best = playbackScripts[i];
    return best->getPriority();
}
