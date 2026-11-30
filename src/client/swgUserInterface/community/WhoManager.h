// WhoManager.h -- the search side of the community window: the "requestCharacterMatch" command and the text lines of the found players.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_WHOMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_WHOMANAGER_H

#include "MatchMakingCharacterPreferenceId.h"
#include "MatchMakingCharacterResult.h"
#include "StringId.h"
#include "Unicode.h"

#include <vector>

namespace WhoManager
{
    // the first line of the page is the player's own entry, the lines of the four groups follow in this order: not a friend and AFK, neither, a friend and AFK, a friend
    // (each sorted by the lower case name); the maximum number of results that are looked at is 32
    static const int s_maximumResults = 0x20;

    void requestWhoMatch(const MatchMakingCharacterPreferenceId &preferenceId);
    void buildResultStrings(const std::vector<MatchMakingCharacterResult> &results, std::vector<Unicode::String> &lines);
    void formatCharacterMatch(const MatchMakingCharacterResult &result, Unicode::String &line);

    // the "ui_who" ids of the lines that the object text package (CuiStringIdsWho) does not hold: "who_friend", "roleplay" and "empty"
    // the line of an empty result list
    const StringId &who_friend();
    const StringId &roleplay();
    const StringId &empty();
}

#endif
