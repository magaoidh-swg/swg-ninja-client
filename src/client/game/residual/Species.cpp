// Species.cpp -- see Species.h.
#include "Species.h"

#include "UnicodeUtils.h"

#include <map>

namespace
{
    struct SpeciesEntry
    {
        int id;
        const char *name;
    };

    // 227 statements of (generated, see SpeciesTable.inc)
    const SpeciesEntry s_table[] = {
#include "SpeciesTable.inc"
    };

    bool s_installed = false;
    std::map<int, std::string> s_typeStrings;
    std::map<int, StringId> s_typeStringIds;
    std::map<int, Unicode::String> s_typeUnicodeStrings;
    const std::string s_stringTableName("species");
}

void Species::install()
{
    s_installed = true;

    for (size_t i = 0; i < sizeof(s_table) / sizeof(s_table[0]); ++i)
        s_typeStrings[s_table[i].id] = Unicode::toLower(std::string(s_table[i].name));

    for (std::map<int, std::string>::const_iterator it = s_typeStrings.begin(); it != s_typeStrings.end(); ++it)
        s_typeStringIds.insert(std::make_pair(it->first, StringId(s_stringTableName, Unicode::toLower(it->second))));
}

const StringId &Species::getStringId(int const species)
{
    if (!s_installed)
        install();

    std::map<int, StringId>::const_iterator const it = s_typeStringIds.find(species);
    if (it != s_typeStringIds.end())
        return it->second;

    return StringId::cms_invalid;
}

const Unicode::String &Species::getLocalizedName(int const species)
{
    if (!s_installed)
        install();

    std::map<int, Unicode::String>::iterator const it = s_typeUnicodeStrings.find(species);
    if (it != s_typeUnicodeStrings.end())
        return it->second;

    StringId const &stringId = getStringId(species);
    if (stringId.isValid())
        return s_typeUnicodeStrings[species] = stringId.localize();      // StringId::localize
    return s_typeUnicodeStrings[species];
}

bool Species::isInstalled()
{
    return s_installed;
}

int Species::getNumberOfSpecies()
{
    if (!s_installed)
        install();
    return static_cast<int>(s_typeStrings.size());
}

bool Species::getName(int const species, std::string &name)
{
    if (!s_installed)
        install();
    std::map<int, std::string>::const_iterator const it = s_typeStrings.find(species);
    if (it == s_typeStrings.end())
        return false;
    name = it->second;
    return true;
}

void Species::resetForTest()
{
    s_installed = false;
    s_typeStrings.clear();
    s_typeStringIds.clear();
    s_typeUnicodeStrings.clear();
}
