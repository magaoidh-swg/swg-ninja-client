// MatchMakingCharacterPreferenceId.cpp -- see MatchMakingCharacterPreferenceId.h.
#include "MatchMakingCharacterPreferenceId.h"

#include <cstdio>

MatchMakingCharacterPreferenceId::MatchMakingCharacterPreferenceId()
: m_searchAttribute(),
  m_faction(1),
  m_species(-1),
  m_profession(),
  m_title()
{
}

MatchMakingCharacterPreferenceId &MatchMakingCharacterPreferenceId::operator=(const MatchMakingCharacterPreferenceId &rhs)
{
    if (this != &rhs)
    {
        m_searchAttribute = rhs.m_searchAttribute;
        m_faction = rhs.m_faction;
        m_species = rhs.m_species;
        m_profession = rhs.m_profession;
        m_title = rhs.m_title;
    }
    return *this;
}

void MatchMakingCharacterPreferenceId::packString(std::string &value) const
{
    m_searchAttribute.packIntString(value);                                                    // replaces the string

    char text[259];
    std::sprintf(text, " %d %d ", m_faction, m_species);
    value += text;

    value += m_profession.empty() ? std::string("\"\"") : m_profession;
    value += " ";
    value += m_title.empty() ? std::string("\"\"") : m_title;
}
