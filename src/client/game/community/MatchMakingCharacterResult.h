// MatchMakingCharacterResult.h -- one player the server found for a "requestCharacterMatch" search: the match making bits of the player, the name, the guild
// abbreviation, the species, the skill title, the city and the planet.  The community "Search" page shows them (WhoManager::buildResultStrings).
//
#ifndef SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGCHARACTERRESULT_H
#define SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGCHARACTERRESULT_H

#include "MatchMakingId.h"
#include "Unicode.h"

#include <string>

class MatchMakingCharacterResult
{
public:
    MatchMakingCharacterResult() : m_matchMakingId(), m_name(), m_city(), m_planet(), m_species(0), m_guildAbbrev(), m_title() {}

    const MatchMakingId &getMatchMakingId() const { return m_matchMakingId; }
    const Unicode::String &getName() const { return m_name; }
    const std::string &getCity() const { return m_city; }
    const std::string &getPlanet() const { return m_planet; }
    int getSpecies() const { return m_species; }
    const std::string &getGuildAbbrev() const { return m_guildAbbrev; }
    const std::string &getTitle() const { return m_title; }

    void setMatchMakingId(const MatchMakingId &id) { m_matchMakingId = id; }
    void setName(const Unicode::String &name) { m_name = name; }
    void setCity(const std::string &city) { m_city = city; }
    void setPlanet(const std::string &planet) { m_planet = planet; }
    void setSpecies(int species) { m_species = species; }
    void setGuildAbbrev(const std::string &guildAbbrev) { m_guildAbbrev = guildAbbrev; }
    void setTitle(const std::string &title) { m_title = title; }

private:
    MatchMakingId m_matchMakingId;     // +0x00
    Unicode::String m_name;            // +0x10
    std::string m_city;                // +0x1c
    std::string m_planet;              // +0x28
    int m_species;                     // +0x34
    std::string m_guildAbbrev;         // +0x38
    std::string m_title;               // +0x44
};

#endif
