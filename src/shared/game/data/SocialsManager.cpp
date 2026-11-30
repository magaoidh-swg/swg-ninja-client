// SocialsManager.cpp -- see SocialsManager.h.
#include "SocialsManager.h"

#include "CrcString.h"
#include "DataTable.h"
#include "GameDataText.h"
#include "IffSource.h"
#include "UtilityDiag.h"

namespace
{
    std::map<uint32_t, std::string> s_idToNameMap;
    std::map<std::string, uint32_t> s_nameToIdMap;
    std::map<uint32_t, std::string> s_crcToNameMap;
    bool s_installed = false;
    const char *const s_filename = "datatables/chat/social_types.iff";
}

void SocialsManager::install()
{
    load(s_filename);
    s_installed = true;
}

void SocialsManager::remove()
{
    s_idToNameMap.clear();
    s_nameToIdMap.clear();
    s_crcToNameMap.clear();
    s_installed = false;
}

bool SocialsManager::isInstalled() { return s_installed; }

uint32_t SocialsManager::getSocialTypeByName(const std::string &name)
{
    if (!s_installed)
        install();
    std::map<std::string, uint32_t>::const_iterator it = s_nameToIdMap.find(name);
    return it == s_nameToIdMap.end() ? 0 : it->second;
}

bool SocialsManager::getSocialNameByType(uint32_t type, std::string &name)
{
    if (!s_installed)
        install();
    std::map<uint32_t, std::string>::const_iterator it = s_idToNameMap.find(type);
    if (it == s_idToNameMap.end())
        return false;
    name = it->second;
    return true;
}

bool SocialsManager::getSocialNameByCrc(uint32_t crc, std::string &name)
{
    if (!s_installed)
        install();
    std::map<uint32_t, std::string>::const_iterator it = s_crcToNameMap.find(crc);
    if (it == s_crcToNameMap.end())
        return false;
    name = it->second;
    return true;
}

void SocialsManager::getCanonicalSocials(StringIntMap &out)
{
    out = s_nameToIdMap;
}

void SocialsManager::load(const std::string &filename)
{
    Iff iff;
    if (!IffSource::open(filename, iff, true))
    {
        UtilityDiag::warning("Data file %s not available.", filename.c_str());
        return;
    }
    DataTable table;
    table.load(iff);

    const int rows = table.getNumRows();
    uint32_t count = 0;
    for (int row = 0; row < rows; ++row)
    {
        const std::string name = GameDataText::toLower(table.getStringValue(0, row));
        ++count;
        s_idToNameMap.insert(std::make_pair(count, name));
        s_crcToNameMap.insert(std::make_pair(CrcString::rawCrc(name.c_str()), name));
        if (!s_nameToIdMap.insert(std::make_pair(name, count)).second)
            UtilityDiag::warning("SocialsManager file '%s' duplicate social type '%s'", filename.c_str(), name.c_str());
    }
}
