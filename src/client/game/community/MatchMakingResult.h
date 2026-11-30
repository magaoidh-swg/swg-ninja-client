// MatchMakingResult.h -- one displayed match of the match making manager: the matched player's name, when it was found and the two match percentages.
//
#ifndef SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGRESULT_H
#define SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGRESULT_H

#include "Unicode.h"

#include <cstdint>

class MatchMakingResult
{
public:
    MatchMakingResult() : m_playerName(), m_systemTime(0), m_preferenceToProfileMatchPercent(0.0f), m_profileMatchPercent(0.0f) {}

    void setPlayerName(const Unicode::String &playerName) { m_playerName = playerName; }
    void setSystemTime(uint32_t systemTime) { m_systemTime = systemTime; }
    void setPreferenceToProfileMatchPercent(float percent) { m_preferenceToProfileMatchPercent = percent; }
    void setProfileMatchPercent(float percent) { m_profileMatchPercent = percent; }

    const Unicode::String &getPlayerName() const { return m_playerName; }
    uint32_t getSystemTime() const { return m_systemTime; }
    float getPreferenceToProfileMatchPercent() const { return m_preferenceToProfileMatchPercent; }
    float getProfileMatchPercent() const { return m_profileMatchPercent; }

private:
    Unicode::String m_playerName;
    uint32_t m_systemTime;
    float m_preferenceToProfileMatchPercent;
    float m_profileMatchPercent;
};

#endif
