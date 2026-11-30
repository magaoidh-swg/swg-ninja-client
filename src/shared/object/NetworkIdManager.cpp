// NetworkIdManager.cpp -- see NetworkIdManager.h.
#include "NetworkIdManager.h"

#include "Fatal.h"
#include "Object.h"

#include <unordered_map>

namespace
{
    struct NetworkIdHash
    {
        size_t operator()(const NetworkId &id) const { return static_cast<size_t>(static_cast<uint64_t>(id.getValue()) ^ (static_cast<uint64_t>(id.getValue()) >> 32)); }
    };

    typedef std::unordered_map<NetworkId, Object *, NetworkIdHash> Map;

    Map &map()
    {
        static Map s_map;
        return s_map;
    }
}

void NetworkIdManager::addObject(Object &object)
{
    const NetworkId &id = object.getNetworkId();
    if (id.getValue() == 0)
        return;
    Map &m = map();
    if (m.find(id) != m.end())
    {
        // the original reports and then inserts, which leaves the earlier object registered
        WarningStrictFatal("Cannot add object with id %s because one already exists", id.getValueString().c_str());
    }
    m.insert(std::make_pair(id, &object));
}

Object *NetworkIdManager::getObjectById(const NetworkId &id)
{
    const Map &m = map();
    const Map::const_iterator it = m.find(id);
    return it == m.end() ? nullptr : it->second;
}

void NetworkIdManager::removeObject(const Object &object)
{
    const NetworkId &id = object.getNetworkId();
    if (id.getValue() == 0)
        return;
    map().erase(id);
}

size_t NetworkIdManager::getObjectCount() { return map().size(); }

std::vector<Object *> NetworkIdManager::getAllObjects()
{
    std::vector<Object *> out;
    for (const auto &kv : map())
        out.push_back(kv.second);
    return out;
}

void NetworkIdManager::clearForTesting() { map().clear(); }
