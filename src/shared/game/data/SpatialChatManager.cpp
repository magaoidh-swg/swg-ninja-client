// SpatialChatManager.cpp -- see SpatialChatManager.h.
#include "SpatialChatManager.h"

#include "GameDataText.h"
#include "IffSource.h"
#include "Tag.h"
#include "UtilityDiag.h"

#include <map>
#include <set>

namespace
{
    std::map<uint32_t, std::string> s_idToNameMap;
    std::map<std::string, uint32_t> s_nameToIdMap;
    std::map<uint32_t, uint16_t> s_idToVolumeMap;
    std::set<uint32_t> s_privateIds;
    std::map<uint32_t, std::vector<std::string> > s_skillsProviding;
    const std::vector<std::string> s_defaultSkills;
    uint16_t s_defaultVolume = 1024;                                // initialised .data word 0x0400
    uint32_t s_defaultChatType = 0;
    bool s_installed = false;
    const char *const s_filename = "chat/spatial_chat_types.iff";
}

void SpatialChatManager::install()
{
    s_idToNameMap.clear();
    s_nameToIdMap.clear();
    s_idToVolumeMap.clear();
    s_privateIds.clear();
    s_skillsProviding.clear();
    s_defaultChatType = 1;
    s_installed = true;
    load(s_filename);
}

void SpatialChatManager::remove()
{
    s_idToNameMap.clear();
    s_nameToIdMap.clear();
    s_idToVolumeMap.clear();
    s_privateIds.clear();
    s_skillsProviding.clear();
    s_installed = false;
}

bool SpatialChatManager::isInstalled() { return s_installed; }
uint32_t SpatialChatManager::getDefaultChatType() { return s_defaultChatType; }
uint16_t SpatialChatManager::getDefaultVolume() { return s_defaultVolume; }

uint32_t SpatialChatManager::getChatTypeByName(const std::string &name)
{
    std::map<std::string, uint32_t>::const_iterator it = s_nameToIdMap.find(name);
    return it == s_nameToIdMap.end() ? 0 : it->second;
}

bool SpatialChatManager::getChatNameByType(uint32_t type, std::string &name)
{
    std::map<uint32_t, std::string>::const_iterator it = s_idToNameMap.find(type);
    if (it == s_idToNameMap.end())
        return false;
    name = it->second;
    return true;
}

bool SpatialChatManager::isPrivate(uint32_t type) { return s_privateIds.find(type) != s_privateIds.end(); }

uint16_t SpatialChatManager::getVolume(uint32_t type)
{
    std::map<uint32_t, uint16_t>::const_iterator it = s_idToVolumeMap.find(type);
    return it == s_idToVolumeMap.end() ? s_defaultVolume : it->second;
}

const std::vector<std::string> &SpatialChatManager::getSkillsProviding(uint32_t type)
{
    std::map<uint32_t, std::vector<std::string> >::const_iterator it = s_skillsProviding.find(type);
    return it == s_skillsProviding.end() ? s_defaultSkills : it->second;
}

void SpatialChatManager::load(const std::string &filename)
{
    Iff iff;
    if (!IffSource::open(filename, iff, true))
    {
        UtilityDiag::warning("SpatialChatManager No such file: '%s'", filename.c_str());
        return;
    }
    if (!iff.enterForm(TAG_STR("SPCT")))
    {
        UtilityDiag::warning("SpatialChatManager file '%s' had no tag SPCT", filename.c_str());
        return;
    }
    if (!iff.enterForm(TAG_STR("0000")))
    {
        UtilityDiag::warning("SpatialChatManager file '%s' had no tag 0000", filename.c_str());
        return;
    }
    if (!iff.enterChunk(TAG_STR("TYPS")))
    {
        UtilityDiag::warning("SpatialChatManager file '%s' had no tag TYPS", filename.c_str());
        return;
    }

    uint32_t count = 0;
    while (iff.getChunkLengthLeft() > 0)
    {
        const std::string name = GameDataText::toLower(iff.read_string());
        ++count;
        s_idToNameMap.insert(std::make_pair(count, name));
        if (!s_nameToIdMap.insert(std::make_pair(name, count)).second)
            UtilityDiag::warning("SpatialChatManager file '%s' duplicate chat type '%s'", filename.c_str(), name.c_str());
    }
    iff.exitChunk();

    if (!iff.enterForm(TAG_STR("VOLS")))
    {
        UtilityDiag::warning("SpatialChatManager file '%s' had no tag VOLS", filename.c_str());
        return;
    }
    while (iff.enterChunk(TAG_STR("VOLT")))
    {
        const std::string name = GameDataText::toLower(iff.read_string());
        const uint16_t volume = iff.read_uint16();
        if (name.empty())
            s_defaultVolume = volume;
        else
        {
            const uint32_t id = getChatTypeByName(name);
            if (id)
                s_idToVolumeMap.insert(std::make_pair(id, volume));
            else
                UtilityDiag::warning("SpatialChatManager file '%s' invalid chat type '%s' for volume", filename.c_str(), name.c_str());
        }
        iff.exitChunk();
    }
    iff.exitForm();

    if (!iff.enterForm(TAG_STR("PRIV")))
    {
        UtilityDiag::warning("SpatialChatManager file '%s' had no tag PRIV", filename.c_str());
        return;
    }
    while (iff.enterChunk(TAG_STR("PRVT")))
    {
        const std::string name = iff.read_string();
        const uint32_t id = getChatTypeByName(name);
        if (id)
            s_privateIds.insert(id);
        else
            UtilityDiag::warning("SpatialChatManager file '%s' invalid chat type '%s' for private", filename.c_str(), name.c_str());
        iff.exitChunk();
    }
    iff.exitForm();

    if (!iff.enterForm(TAG_STR("SKCS")))
    {
        UtilityDiag::warning("SpatialChatManager file '%s' had no tag SKCS", filename.c_str());
        return;
    }
    while (iff.enterChunk(TAG_STR("SKCT")))
    {
        const std::string typeName = iff.read_string();
        const std::string skillName = iff.read_string();
        const uint32_t id = getChatTypeByName(typeName);
        if (id)
            s_skillsProviding[id].push_back(skillName);
        else
            UtilityDiag::warning("SpatialChatManager file '%s' invalid chat type '%s' for skill", filename.c_str(), typeName.c_str());
        iff.exitChunk();
    }
    iff.exitForm();
}
