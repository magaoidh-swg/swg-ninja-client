// PlaybackScriptManager.cpp -- see PlaybackScriptManager.h.
#include "PlaybackScriptManager.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "PlaybackScript.h"

#include <algorithm>
#include <cstdint>

namespace
{
    std::vector<PlaybackScript *> s_playbackScripts;
    bool s_updating = false;
    unsigned long s_updateCount = 0;                    // reconstruction addition
}

void PlaybackScriptManager::install()
{
    ExitChain::add(remove, "PlaybackScriptManager", 0, false);
}

// the vector storage is released; the scripts themselves are NOT deleted (cleanup is the owner's job before the exit chain runs)
void PlaybackScriptManager::remove()
{
    std::vector<PlaybackScript *>().swap(s_playbackScripts);
}

void PlaybackScriptManager::cleanup()
{
    for (size_t i = 0; i < s_playbackScripts.size(); ++i)
    {
        PlaybackScript *script = s_playbackScripts[i];
        if (script)
            delete script;
    }
    s_playbackScripts.clear();
}

bool PlaybackScriptManager::isUpdating() { return s_updating; }

unsigned long PlaybackScriptManager::getUpdateCount() { return s_updateCount; }

void PlaybackScriptManager::update(float deltaTime)
{
    ++s_updateCount;
    s_updating = true;

    const std::vector<PlaybackScript *> local = s_playbackScripts;     // update() can add scripts, so work on a copy
    std::vector<PlaybackScript *> toDelete;
    for (size_t i = 0; i < local.size(); ++i)
    {
        PlaybackScript *script = local[i];
        if (script && !script->update(deltaTime))
            toDelete.push_back(script);
    }

    for (size_t i = 0; i < toDelete.size(); ++i)
    {
        PlaybackScript *script = toDelete[i];
        if (!script)
            continue;
        std::vector<PlaybackScript *>::iterator found = std::find(s_playbackScripts.begin(), s_playbackScripts.end(), script);
        if (found != s_playbackScripts.end())
            s_playbackScripts.erase(found);
        delete script;
    }

    s_updating = false;
}

void PlaybackScriptManager::addPlaybackScript(PlaybackScript *playbackScript)
{
    s_playbackScripts.push_back(playbackScript);
}

// delete the script and drop it from the vector; an unmanaged pointer only produces the warning
void PlaybackScriptManager::killPlaybackScript(const PlaybackScript *playbackScript)
{
    std::vector<PlaybackScript *>::iterator found = std::find(s_playbackScripts.begin(), s_playbackScripts.end(), playbackScript);
    if (found == s_playbackScripts.end())
    {
        WarningStrictFatal("playbackScript at [0x%08x] is not managed, ignoring request.", static_cast<unsigned>(reinterpret_cast<uintptr_t>(playbackScript)));
        return;
    }
    PlaybackScript *script = *found;
    if (script)
        delete script;
    s_playbackScripts.erase(found);
}

int PlaybackScriptManager::getPlaybackScriptCount()
{
    return static_cast<int>(s_playbackScripts.size());
}

// no range check in retail
const PlaybackScript *PlaybackScriptManager::getPlaybackScript(int index)
{
    if (index < 0 || index >= static_cast<int>(s_playbackScripts.size()))
    {
        WarningStrictFatal("PlaybackScriptManager::getPlaybackScript: index [%d] out of range [0, %d).", index, static_cast<int>(s_playbackScripts.size()));
        return nullptr;
    }
    return s_playbackScripts[static_cast<size_t>(index)];
}

// scripts that contain `object` as any actor, each listed once
void PlaybackScriptManager::getPlaybackScriptsForActor(const Object *object, ConstPlaybackScriptVector &playbackScripts)
{
    if (!object)
    {
        WarningStrictFatal("object arg is NULL.");
        return;
    }
    const int count = getPlaybackScriptCount();
    for (int i = 0; i < count; ++i)
    {
        const PlaybackScript *script = getPlaybackScript(i);
        if (!script)
            continue;
        const int actorCount = script->getSupportedActorCount();
        for (int actorIndex = 0; actorIndex < actorCount; ++actorIndex)
        {
            if (script->getActor(actorIndex) == object)
            {
                playbackScripts.push_back(script);
                break;
            }
        }
    }
}

// the first script holding `object` in actor slot `actorIndex`
const PlaybackScript *PlaybackScriptManager::getPlaybackScriptForActorAtIndex(int actorIndex, const Object *object)
{
    if (actorIndex < 0)
    {
        WarningStrictFatal("actorIndex arg [%d] out of valid range.", actorIndex);
        return nullptr;
    }
    if (!object)
    {
        WarningStrictFatal("object arg is NULL.");
        return nullptr;
    }
    const int count = getPlaybackScriptCount();
    for (int i = 0; i < count; ++i)
    {
        const PlaybackScript *script = getPlaybackScript(i);
        if (script && actorIndex < script->getSupportedActorCount() && script->getActor(actorIndex) == object)
            return script;
    }
    return nullptr;
}
