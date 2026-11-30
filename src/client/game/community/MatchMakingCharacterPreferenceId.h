// MatchMakingCharacterPreferenceId.h -- the search criteria of the community "Search" page: the match making bits the found players must have, a faction, a species
// and the profession / title name.  Sent to the server by WhoManager::requestWhoMatch as the parameter string of the "requestCharacterMatch" command.
//
#ifndef SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGCHARACTERPREFERENCEID_H
#define SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGCHARACTERPREFERENCEID_H

#include "MatchMakingId.h"

#include <string>

class MatchMakingCharacterPreferenceId
{
public:
    MatchMakingCharacterPreferenceId();

    void setSearchAttribute(const MatchMakingId &searchAttribute) { m_searchAttribute = searchAttribute; }
    MatchMakingId &getSearchAttribute() { return m_searchAttribute; }
    const MatchMakingId &getSearchAttribute() const { return m_searchAttribute; }
    bool isSearchAttributeEqual(const MatchMakingId &id) const { return m_searchAttribute == id; }
    bool isSearchAttributeNotEqual(const MatchMakingId &id) const { return m_searchAttribute != id; }

    void setFaction(int faction) { m_faction = faction; }
    int getFaction() const { return m_faction; }
    void setSpecies(int species) { m_species = species; }
    int getSpecies() const { return m_species; }
    void setProfession(const std::string &profession) { m_profession = profession; }
    const std::string &getProfession() const { return m_profession; }
    const std::string &getTitle() const { return m_title; }

    MatchMakingCharacterPreferenceId &operator=(const MatchMakingCharacterPreferenceId &rhs);

    // the parameter string of the "requestCharacterMatch" command: the MatchMakingId int string (MatchMakingId::packIntString), then
    // " %d %d " with the faction and the species, the profession name, a blank and the title; an empty name is written as two double quotes
    void packString(std::string &value) const;

private:
    MatchMakingId m_searchAttribute;     // +0x00
    int m_faction;                       // +0x10
    int m_species;                       // +0x14
    std::string m_profession;            // +0x18
    std::string m_title;                 // +0x24
};

#endif
