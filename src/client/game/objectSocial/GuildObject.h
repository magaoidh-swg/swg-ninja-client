// GuildObject.h -- the universe object that carries the guild abbreviations ("<guildId>:<abbreviation>" strings) and lets the client map a guild id to its
// abbreviation.
//
#ifndef SWG_CLIENT_GAME_OBJECTSOCIAL_GUILDOBJECT_H
#define SWG_CLIENT_GAME_OBJECTSOCIAL_GUILDOBJECT_H

#include "AutoDeltaSet.h"
#include "UniverseObject.h"

#include <set>
#include <string>

class GuildObject : public UniverseObject
{
public:
    explicit GuildObject(const SharedObjectTemplate *newTemplate);
    virtual ~GuildObject();

    static const char *getGuildAbbrev(int guildId);
    static const Unicode::String &getGuildAbbrevUnicode(int guildId);

    const std::set<std::string> &getAbbrevs() const { return m_abbrevs.get(); }

    void guildOnChanged();

private:
    GuildObject(const GuildObject &);
    GuildObject &operator=(const GuildObject &);

    Archive::AutoDeltaSet<std::string, GuildObject> m_abbrevs;       // +0x288
};

#endif
