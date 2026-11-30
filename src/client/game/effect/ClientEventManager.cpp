// ClientEventManager.cpp -- see ClientEventManager.h.
#include "ClientEventManager.h"

#include "CellProperty.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "Object.h"
#include "Tag.h"
#include "TreeFile.h"

#include <map>
#include <vector>

namespace
{
    typedef std::map<CrcLowerString, CrcLowerString> DestinationMap;
    typedef std::map<CrcLowerString, DestinationMap> SourceMap;

    const char *const s_sourceDestMapName = "misc/client_event_source_dest_map.iff";
    const Tag TAG_ESDM = TAG_STR("ESDM");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_EMAP = TAG_STR("EMAP");

    SourceMap *s_eventSourceDestMap = nullptr;
    bool s_installed = false;
    const TreeFile *s_fileSystem = nullptr;
}

void ClientEventManager::setFileSystem(const TreeFile *fileSystem) { s_fileSystem = fileSystem; }

void ClientEventManager::install()
{
    s_eventSourceDestMap = new SourceMap();
    load();
    s_installed = true;
    ExitChain::add(remove, "ClientEventManager::remove", 0, false);
}

void ClientEventManager::remove()
{
    delete s_eventSourceDestMap;
    s_eventSourceDestMap = nullptr;
    s_installed = false;
}

bool ClientEventManager::isInstalled() { return s_installed; }

void ClientEventManager::load()
{
    std::vector<uint8_t> bytes;
    if (!s_fileSystem || !s_fileSystem->open(s_sourceDestMapName, bytes))
        Fatal("ClientEventManager: could not open [%s]", s_sourceDestMapName);   // Iff(filename, optional = false)
    Iff iff(std::move(bytes));
    if (!iff.enterForm(TAG_ESDM))
        Fatal("ClientEventManager: [%s] is not an ESDM form", s_sourceDestMapName);
    if (!iff.enterForm(TAG_0000))
        Fatal("ClientEventManager: [%s] has no 0000 form", s_sourceDestMapName);
    load_0000(iff);
    iff.exitForm();
    iff.exitForm();
}

// map[source][destination] = effect for every EMAP chunk
void ClientEventManager::load_0000(Iff &iff)
{
    while (!iff.atEndOfForm())
    {
        iff.enterChunk(TAG_EMAP);
        const std::string source = iff.read_string();
        const std::string destination = iff.read_string();
        const std::string effect = iff.read_string();
        (*s_eventSourceDestMap)[CrcLowerString(source.c_str())][CrcLowerString(destination.c_str())] = CrcLowerString(effect.c_str());
        iff.exitChunk();
    }
}

bool ClientEventManager::playEvent(const CrcLowerString &eventType, Object *object, const CrcLowerString &hardpoint)
{
    return playEvent(eventType, object, object, hardpoint, Transform::identity);
}

bool ClientEventManager::playEvent(const CrcLowerString &eventType, Object *object, const Transform &transform)
{
    return playEvent(eventType, object, object, CrcLowerString::getEmpty(), transform);
}

bool ClientEventManager::playEvent(const CrcLowerString &eventType, Object *objectToPlayEffectOn, const Object *objectWithEventBinding, const CrcLowerString &hardpoint)
{
    return playEvent(eventType, objectToPlayEffectOn, objectWithEventBinding, hardpoint, Transform::identity);
}

bool ClientEventManager::playEvent(const CrcLowerString &eventType, Object *objectToPlayEffectOn, const Object *objectWithEventBinding, const CrcLowerString &hardpoint, const Transform &transform)
{
    if (!objectWithEventBinding)
        return false;
    if (!objectToPlayEffectOn)
        return false;

    std::string effectName;
    if (!ClientEffectExternals::hooks().getEffectForEvent(*objectWithEventBinding, eventType, effectName))   // via SharedObjectTemplate -> ClientDataFile
        return false;

    if (effectName.empty())
        return false;

    const CrcLowerString effect(effectName.c_str());
    const char *const string = effect.getString();
    if (!string)
        return false;

    bool success = false;
    switch (string[0])
    {
        case 'c':
            if (hardpoint.isEmpty())
                success = ClientEffectManager::playClientEffect(effect, objectToPlayEffectOn, transform);
            else
                success = ClientEffectManager::playClientEffect(effect, objectToPlayEffectOn, hardpoint);
            break;

        case 's':
        case 'v':
            ClientEffectExternals::hooks().playSound(string, objectToPlayEffectOn->getTransform_o2w().getPosition_p(), objectToPlayEffectOn->getParentCell());
            success = true;
            break;

        default:
            success = false;
            break;
    }
    return success;
}

void ClientEventManager::getEffectName(const CrcLowerString &eventType, const Object &object, CrcLowerString &effectName)
{
    std::string name;
    if (!ClientEffectExternals::hooks().getEffectForEvent(object, eventType, name))
    {
        effectName = CrcLowerString::getEmpty();
        return;
    }
    effectName = CrcLowerString(name.c_str());
}

bool ClientEventManager::playEvent(const CrcLowerString &sourceType, const CrcLowerString &destType, const CellProperty *cell, const Vector &position, const Vector &up)
{
    const CrcLowerString &effect = (*s_eventSourceDestMap)[sourceType][destType];   // operator on both levels
    if (effect != CrcLowerString::getEmpty())
        return ClientEffectManager::playClientEffect(effect, cell, position, up);
    return false;
}

// PlayClientEventObjectMessage
bool ClientEventManager::handlePlayClientEventObject(const std::string &eventName, const std::string &hardpoint, Object *object)
{
    return playEvent(CrcLowerString(eventName.c_str()), object, CrcLowerString(hardpoint.c_str()));
}

// PlayClientEventLocMessage
bool ClientEventManager::handlePlayClientEventLoc(const std::string &sourceName, const std::string &destName, const Vector &location, float terrainDelta)
{
    float terrainHeight = 0.0f;
    // the original calls the terrain without a null test; without a terrain hook the event is not played
    if (!ClientEffectExternals::hooks().getTerrainHeight(location, terrainHeight))
        return false;
    const Vector playLoc(location.x, terrainDelta + terrainHeight, location.z);
    return playEvent(CrcLowerString(sourceName.c_str()), CrcLowerString(destName.c_str()), CellProperty::getWorldCellProperty(), playLoc, Vector::unitY);
}

int ClientEventManager::getSourceCount() { return s_eventSourceDestMap ? static_cast<int>(s_eventSourceDestMap->size()) : 0; }

int ClientEventManager::getEntryCount()
{
    int count = 0;
    if (s_eventSourceDestMap)
        for (SourceMap::const_iterator i = s_eventSourceDestMap->begin(); i != s_eventSourceDestMap->end(); ++i)
            count += static_cast<int>(i->second.size());
    return count;
}

bool ClientEventManager::lookup(const char *source, const char *destination, std::string &effect)
{
    if (!s_eventSourceDestMap)
        return false;
    const SourceMap::const_iterator s = s_eventSourceDestMap->find(CrcLowerString(source));
    if (s == s_eventSourceDestMap->end())
        return false;
    const DestinationMap::const_iterator d = s->second.find(CrcLowerString(destination));
    if (d == s->second.end())
        return false;
    effect = d->second.getString();
    return true;
}

void ClientEventManager::getEntries(std::vector<std::string> &entries)
{
    entries.clear();
    if (!s_eventSourceDestMap)
        return;
    for (SourceMap::const_iterator s = s_eventSourceDestMap->begin(); s != s_eventSourceDestMap->end(); ++s)
        for (DestinationMap::const_iterator d = s->second.begin(); d != s->second.end(); ++d)
            entries.push_back(std::string(s->first.getString()) + "|" + d->first.getString() + "|" + d->second.getString());
}
