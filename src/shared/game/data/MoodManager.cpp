// MoodManager.cpp -- see MoodManager.h.
#include "MoodManager.h"

#include "GameDataText.h"
#include "IffSource.h"
#include "Tag.h"
#include "UtilityDiag.h"

namespace
{
    std::map<uint32_t, std::string> s_idToNameMap;
    std::map<std::string, uint32_t> s_nameToIdMap;
    bool s_installed = false;
    const char *const s_filename = "chat/mood_types.iff";           // string
}

void MoodManager::install()
{
    s_idToNameMap.clear();
    s_nameToIdMap.clear();
    s_installed = true;
    load(s_filename);
}

void MoodManager::remove()
{
    s_idToNameMap.clear();
    s_nameToIdMap.clear();
    s_installed = false;
}

bool MoodManager::isInstalled() { return s_installed; }

uint32_t MoodManager::getMoodByCanonicalName(const std::string &name)
{
    std::map<std::string, uint32_t>::const_iterator it = s_nameToIdMap.find(name);
    return it == s_nameToIdMap.end() ? 0 : it->second;
}

bool MoodManager::getCanonicalName(uint32_t id, std::string &name)
{
    std::map<uint32_t, std::string>::const_iterator it = s_idToNameMap.find(id);
    if (it == s_idToNameMap.end())
        return false;
    name = it->second;
    return true;
}

void MoodManager::getCanonicalMoods(StringIntMap &out)
{
    out = s_nameToIdMap;
}

void MoodManager::load(const std::string &filename)
{
    Iff iff;
    if (!IffSource::open(filename, iff, true))
    {
        UtilityDiag::warning("MoodManager No such file: '%s'", filename.c_str());                 // WarningStrictFatal
        return;
    }
    if (!iff.enterForm(TAG_STR("MOOD")))
    {
        UtilityDiag::warning("MoodManager file '%s' had no tag MOOD", filename.c_str());
        return;
    }
    if (!iff.enterForm(TAG_STR("0000")))
    {
        UtilityDiag::warning("MoodManager file '%s' had no tag 0000", filename.c_str());
        return;
    }
    if (!iff.enterChunk(TAG_STR("TYPS")))
    {
        UtilityDiag::warning("MoodManager file '%s' had no tag TYPS", filename.c_str());
        return;
    }

    uint32_t count = 0;
    // 'none' must be id 0 (static string)
    s_idToNameMap.insert(std::make_pair(count, std::string("none")));
    s_nameToIdMap.insert(std::make_pair(std::string("none"), count));

    while (iff.getChunkLengthLeft() > 0)
    {
        const std::string name = GameDataText::toLower(iff.read_string());
        ++count;
        s_idToNameMap.insert(std::make_pair(count, name));
        if (!s_nameToIdMap.insert(std::make_pair(name, count)).second)
            UtilityDiag::warning("SpatialChatManager file '%s' duplicate chat type '%s'", filename.c_str(), name.c_str());
    }
    iff.exitChunk();
}
