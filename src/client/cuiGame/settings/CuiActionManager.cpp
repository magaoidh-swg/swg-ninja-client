// CuiActionManager.cpp -- see CuiActionManager.h.
#include "CuiActionManager.h"

#include <map>

namespace
{
    struct Entry
    {
        Entry() : action(nullptr), owned(false) {}
        Entry(CuiAction *a, bool o) : action(a), owned(o) {}
        CuiAction *action;          // +0x1c of the tree node
        bool owned;                 // +0x20
    };
    typedef std::map<std::string, Entry> ActionMap;
    typedef std::map<int, ActionMap> SceneMap;

    SceneMap *s_scenes = nullptr;
    bool s_installed = false;
    int s_sceneType = -1;

    ActionMap *findActionMap(int sceneType)
    {
        if (!s_scenes)
            return nullptr;
        const SceneMap::iterator it = s_scenes->find(sceneType);
        return it == s_scenes->end() ? nullptr : &it->second;
    }

    // the map is created through when the current scene type has none
    ActionMap *getCurrentActionMap()
    {
        if (!s_scenes)
            return nullptr;
        return &(*s_scenes)[s_sceneType];
    }

    CuiAction *findAction(const std::string &id, int sceneType)
    {
        ActionMap *const map = findActionMap(sceneType);
        if (!map)
            return nullptr;
        const ActionMap::const_iterator it = map->find(id);
        return it == map->end() ? nullptr : it->second.action;
    }
}

void CuiActionManager::install()
{
    delete s_scenes;
    s_scenes = new SceneMap;
    (*s_scenes)[-1];
    s_installed = true;
}

void CuiActionManager::remove()
{
    if (s_scenes)
    {
        for (SceneMap::iterator scene = s_scenes->begin(); scene != s_scenes->end(); ++scene)
        {
            ActionMap &map = scene->second;
            for (ActionMap::iterator it = map.begin(); it != map.end(); ++it)
            {
                if (!it->second.action)
                    continue;
                // every later entry that holds the same action forgets it, so an action filed under several ids is freed once
                ActionMap::iterator other = it;
                for (++other; other != map.end(); ++other)
                    if (other->second.action == it->second.action)
                        other->second.action = nullptr;
                if (it->second.owned)
                {
                    delete it->second.action;                                      // vtable slot 0 (1)
                    it->second.action = nullptr;
                }
            }
        }
        delete s_scenes;
    }
    s_scenes = nullptr;
    s_installed = false;
}

bool CuiActionManager::isInstalled() { return s_installed; }

void CuiActionManager::setSceneType(int sceneType) { s_sceneType = sceneType; }
void CuiActionManager::clearSceneType() { setSceneType(-1); }
int CuiActionManager::getSceneType() { return s_sceneType; }

bool CuiActionManager::addAction(const std::string &id, CuiAction *action, bool ownedByManager)
{
    ActionMap *const map = getCurrentActionMap();
    if (!map)
        return false;
    return map->insert(ActionMap::value_type(id, Entry(action, ownedByManager))).second;
}

int CuiActionManager::removeAction(CuiAction *action)
{
    if (!s_scenes)
        return 0;
    int removed = 0;
    for (SceneMap::iterator scene = s_scenes->begin(); scene != s_scenes->end(); ++scene)
    {
        ActionMap &map = scene->second;
        for (ActionMap::iterator it = map.begin(); it != map.end();)
        {
            if (it->second.action == action)
            {
                map.erase(it++);
                ++removed;
            }
            else
                ++it;
        }
    }
    return removed;
}

CuiAction *CuiActionManager::removeAction(const std::string &id)
{
    ActionMap *const map = getCurrentActionMap();
    if (!map)
        return nullptr;
    const ActionMap::iterator it = map->find(id);
    if (it == map->end())
        return nullptr;
    CuiAction *const action = it->second.action;
    map->erase(it);
    return action;
}

bool CuiActionManager::performAction(const std::string &id, const Unicode::String &params)
{
    CuiAction *action = findAction(id, s_sceneType);
    if (!action)
        action = findAction(id, -1);
    if (!action)
        return false;
    return action->performAction(id, params);                                      // vtable slot 1
}

bool CuiActionManager::hasAction(const std::string &id)
{
    return findAction(id, s_sceneType) != nullptr || findAction(id, -1) != nullptr;
}

int CuiActionManager::getActionCount(int sceneType)
{
    const ActionMap *const map = findActionMap(sceneType);
    return map ? static_cast<int>(map->size()) : 0;
}

std::vector<std::string> CuiActionManager::getActionIds(int sceneType)
{
    std::vector<std::string> ids;
    if (const ActionMap *const map = findActionMap(sceneType))
        for (ActionMap::const_iterator it = map->begin(); it != map->end(); ++it)
            ids.push_back(it->first);
    return ids;
}
