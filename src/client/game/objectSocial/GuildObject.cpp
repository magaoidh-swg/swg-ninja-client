// GuildObject.cpp -- see GuildObject.h.
#include "GuildObject.h"

#include "UnicodeUtils.h"

#include <cstdlib>
#include <map>

namespace
{
    // map<int, const char *> and map<int, Unicode::String>: process wide, shared by every GuildObject
    std::map<int, const char *> &abbrevMap() { static std::map<int, const char *> m; return m; }
    std::map<int, Unicode::String> &abbrevUnicodeMap() { static std::map<int, Unicode::String> m; return m; }
    const char kEmpty[] = "";
}

GuildObject::GuildObject(const SharedObjectTemplate *newTemplate)
    : UniverseObject(newTemplate),
      m_abbrevs()
{
    addSharedVariable(m_abbrevs);                                   // +0x288
    m_abbrevs.setOnChanged(this, &GuildObject::guildOnChanged);     // +0x2b0 = {this, guildOnChanged}
}

// both maps are cleared (the original walks and frees the nodes, resets the headers and the counts)
GuildObject::~GuildObject()
{
    abbrevMap().clear();
    abbrevUnicodeMap().clear();
}

void GuildObject::guildOnChanged()
{
    abbrevMap().clear();
    abbrevUnicodeMap().clear();

    const std::set<std::string> &abbrevs = m_abbrevs.get();
    for (std::set<std::string>::const_iterator i = abbrevs.begin(); i != abbrevs.end(); ++i)
    {
        // the scan runs over the C string (stops at the first NUL or ':'), so a NUL before the colon ends it like the end of the string
        const char *const text = i->c_str();
        size_t pos = 0;
        while (text[pos] != '\0' && text[pos] != ':')
            ++pos;
        if (text[pos] == ':')
            ++pos;

        const char *const abbrev = text + pos;
        const int id = std::atoi(text);

        abbrevMap().insert(std::make_pair(id, abbrev));
        abbrevUnicodeMap().insert(std::make_pair(id, Unicode::narrowToWide(abbrev)));
    }
}

const char *GuildObject::getGuildAbbrev(int guildId)
{
    const std::map<int, const char *>::const_iterator i = abbrevMap().find(guildId);
    if (i != abbrevMap().end())
        return i->second;
    return kEmpty;
}

const Unicode::String &GuildObject::getGuildAbbrevUnicode(int guildId)
{
    const std::map<int, Unicode::String>::const_iterator i = abbrevUnicodeMap().find(guildId);
    if (i != abbrevUnicodeMap().end())
        return i->second;
    static const Unicode::String empty;
    return empty;
}
