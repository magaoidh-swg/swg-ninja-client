// CuiMissionFormat.cpp -- CuiMissionManager::formatXxx: the text formatters of the mission screens (see CuiMissionManager.h).
#include "CuiMissionManager.h"

#include "CuiMissionHost.h"
#include "CuiStringIdsMission.h"
#include "CuiStringIdsOverlays.h"
#include "MissionLocationMath.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <cstdio>

namespace
{
    Unicode::String widen(const char *s) { return Unicode::narrowToWide(std::string(s)); }
}

void CuiMissionManager::formatLocationString(Unicode::String &locationStr, const Location &location)
{
    CuiMissionHost &host = CuiMissionHost::get();
    const std::string waypointPlanet = location.getSceneId();                                  // std::string
    const StringId sid("planet_n", waypointPlanet);
    if (waypointPlanet.empty())
    {
        locationStr = CuiStringIdsMission::unknown_planet().localize();                        // ECX
        return;
    }

    const std::string currentPlanet = host.getSceneId();                                       // Game::getSceneId, compared with std::string ==
    if (currentPlanet != waypointPlanet)
    {
        const StringId region = host.getRegionAtPoint(waypointPlanet, location.getCoordinates());
        locationStr.clear();
        if (region.isValid())
        {
            locationStr = region.localize();
            locationStr += widen(", ");
        }
        locationStr += sid.localize();
        return;
    }

    Vector playerPosition;
    if (!host.getPlayerPosition(playerPosition))
        return;                                                                                 // the original dereferences a null player here
    const int distance = MissionLocationMath::distanceBetween(playerPosition, location.getCoordinates());
    char buffer[256];
    std::snprintf(buffer, sizeof(buffer), "%d", distance);                                      // _itoa(value, buffer, 10)
    locationStr = widen(buffer);
    locationStr += widen("m to the ");
    locationStr += widen(MissionLocationMath::cardinalDirection(playerPosition, location.getCoordinates()));
}

void CuiMissionManager::formatTime(Unicode::String &str, const struct tm &localTime)
{
    const char *const atime = std::asctime(&localTime);
    if (!atime)
        return;
    const std::string strtime(atime);

    size_t endpos = 0;
    std::string strDay;
    Unicode::getFirstToken(strtime, 0, endpos, strDay, " \n\r\t");
    std::string strMonth;
    Unicode::getFirstToken(strtime, endpos, endpos, strMonth, " \n\r\t");

    str += Unicode::narrowToWide(strMonth);
    str.push_back(static_cast<Unicode::String::value_type>(' '));

    Unicode::String tmp;
    if (UIUtils::FormatLong(tmp, localTime.tm_mday))
        str += tmp;
    str.push_back(static_cast<Unicode::String::value_type>(','));
    str.push_back(static_cast<Unicode::String::value_type>(' '));

    if (UIUtils::FormatLong(tmp, localTime.tm_hour % 12))
        str += tmp;

    // tm_hour < 13 (0xd): " AM", otherwise " PM"
    str += widen(localTime.tm_hour < 13 ? " AM" : " PM");
}

void CuiMissionManager::formatTimeSpan(Unicode::String &str, int hours)
{
    const int days = hours / 24;
    const int hoursRemaining = hours % 24;

    Unicode::String tmp;
    if (days != 0)
    {
        UIUtils::FormatLong(tmp, days);
        str += tmp;
        str.push_back(static_cast<Unicode::String::value_type>(' '));
        CuiStringIdsAvatarUi::token_days().localize(tmp);                                       // ECX
        str += tmp;
        if (hoursRemaining != 0)
        {
            str.push_back(static_cast<Unicode::String::value_type>(','));
            str.push_back(static_cast<Unicode::String::value_type>(' '));
        }
    }
    if (hoursRemaining != 0)
    {
        UIUtils::FormatLong(tmp, hoursRemaining);
        str += tmp;
        str.push_back(static_cast<Unicode::String::value_type>(' '));
        CuiStringIdsAvatarUi::token_hours().localize(tmp);                                      // ECX
        str += tmp;
    }
}

void CuiMissionManager::formatMoney(Unicode::String &str, int amount)
{
    Unicode::String tmp;
    UIUtils::FormatLong(str, amount);
    str.push_back(static_cast<Unicode::String::value_type>(' '));
    CuiStringIdsAvatarUi::token_currency().localize(tmp);                                       // ECX
    str += tmp;
}

void CuiMissionManager::formatProfessionRank(Unicode::String &str, int rank, const std::string &professionName)
{
    UIUtils::FormatLong(str, rank);
    str.push_back(static_cast<Unicode::String::value_type>(' '));
    str += Unicode::narrowToWide(professionName);
}

void CuiMissionManager::formatSuccessRate(Unicode::String &str, int rate)
{
    UIUtils::FormatLong(str, rate);
    str.push_back(static_cast<Unicode::String::value_type>('%'));
    str.push_back(static_cast<Unicode::String::value_type>(' '));
    Unicode::String tmp;
    CuiStringIdsMission::success_rate().localize(tmp);                                          // ECX
    str += tmp;
}

void CuiMissionManager::formatDifficulty(Unicode::String &str, int difficulty)
{
    const Unicode::String tmp;                                                                  // the original appends this (never filled) string
    UIUtils::FormatLong(str, difficulty);
    str += tmp;
}
