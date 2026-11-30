// WhoManager.cpp -- see WhoManager.h.
#include "WhoManager.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "CuiSkillManager.h"
#include "CuiStringIdsWho.h"
#include "MatchMakingId.h"
#include "NetworkId.h"
#include "Species.h"
#include "SwgCuiCommunityHost.h"
#include "UnicodeUtils.h"

#include <map>

namespace
{
    Unicode::String color(ClientTextManager::TextType type) { return ClientTextManager::getColorCode(type); }

    void append(Unicode::String &line, const Unicode::String &text) { line.append(text); }
}

const StringId &WhoManager::who_friend() { static const StringId s_id("ui_who", "who_friend"); return s_id; }
const StringId &WhoManager::roleplay() { static const StringId s_id("ui_who", "roleplay"); return s_id; }
const StringId &WhoManager::empty() { static const StringId s_id("ui_who", "empty"); return s_id; }

void WhoManager::requestWhoMatch(const MatchMakingCharacterPreferenceId &preferenceId)
{
    std::string packed;
    preferenceId.packString(packed);
    // ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate("requestCharacterMatch"), NetworkId::cms_invalid, narrowToWide(packed), false, 0)
    SwgCuiCommunityHost::get().enqueueCommand(std::string("requestCharacterMatch"), Unicode::narrowToWide(packed));
}

void WhoManager::formatCharacterMatch(const MatchMakingCharacterResult &result, Unicode::String &line)
{
    // the colour code that switches back to white between the parts of the line (PackedRgb::solidWhite)
    const Unicode::String white = ClientTextManager::getColorCode(PackedRgb::solidWhite);

    line.clear();
    const MatchMakingId &id = result.getMatchMakingId();

    if (id.isBitSet(MatchMakingId::B_friend))                                                              // bit 6
    {
        append(line, color(ClientTextManager::TT_who_tags));
        append(line, who_friend().localize());
        line.push_back(static_cast<Unicode::unicode_char_t>(' '));
    }
    if (id.isBitSet(MatchMakingId::B_awayFromKeyBoard))                                                    // bit 7
    {
        append(line, color(ClientTextManager::TT_who_tags));
        append(line, CuiStringIdsOverlayWho::away_from_keyboard().localize());
        line.push_back(static_cast<Unicode::unicode_char_t>(' '));
    }

    append(line, color(ClientTextManager::TT_who_player_name));
    if (!result.getName().empty())
        append(line, result.getName());

    if (!result.getGuildAbbrev().empty())
    {
        append(line, white);
        append(line, Unicode::narrowToWide(" <"));
        append(line, color(ClientTextManager::TT_who_guild));
        append(line, Unicode::narrowToWide(result.getGuildAbbrev()));
        append(line, white);
        append(line, Unicode::narrowToWide(">"));
    }

    const Unicode::String &speciesName = Species::getLocalizedName(result.getSpecies());
    if (!speciesName.empty())
    {
        append(line, white);
        append(line, Unicode::narrowToWide(" the "));
        append(line, color(ClientTextManager::TT_who_species));
        append(line, speciesName);
    }

    if (!result.getTitle().empty())
    {
        Unicode::String localizedTitle;
        if (CuiSkillManager::localizeSkillTitle(result.getTitle(), localizedTitle))
        {
            line.push_back(static_cast<Unicode::unicode_char_t>(' '));
            append(line, color(ClientTextManager::TT_who_title));
            append(line, localizedTitle);
        }
    }

    if (!result.getCity().empty())
    {
        append(line, white);
        append(line, Unicode::narrowToWide(" in "));
        append(line, color(ClientTextManager::TT_who_region));
        append(line, StringId::decodeString(Unicode::narrowToWide(result.getCity())));
    }

    if (!result.getPlanet().empty())
    {
        append(line, white);
        append(line, Unicode::narrowToWide(" on "));
        append(line, color(ClientTextManager::TT_who_planet));
        append(line, StringId("planet_n", result.getPlanet()).localize());
    }

    if (id.isBitSet(MatchMakingId::B_lookingForGroup))                                                     // bit 0
    {
        line.push_back(static_cast<Unicode::unicode_char_t>(' '));
        append(line, color(ClientTextManager::TT_who_tags));
        append(line, CuiStringIdsOverlayWho::looking_for_group().localize());
    }
    if (id.isBitSet(MatchMakingId::B_helper))                                                              // bit 1
    {
        line.push_back(static_cast<Unicode::unicode_char_t>(' '));
        append(line, color(ClientTextManager::TT_who_tags));
        append(line, CuiStringIdsOverlayWho::helper().localize());
    }
    if (id.isBitSet(MatchMakingId::B_rolePlay))                                                            // bit 2
    {
        line.push_back(static_cast<Unicode::unicode_char_t>(' '));
        append(line, color(ClientTextManager::TT_who_tags));
        append(line, roleplay().localize());
    }
}

void WhoManager::buildResultStrings(const std::vector<MatchMakingCharacterResult> &results, std::vector<Unicode::String> &lines)
{
    // the four groups, each sorted (and de-duplicated) by the lower cased name: a friend who is not away, a friend who is away, a player who is not away
    // a player who is away
    typedef std::map<Unicode::String, MatchMakingCharacterResult> Group;
    Group friendActive;
    Group friendAway;
    Group otherActive;
    Group otherAway;
    Unicode::String ownLine;

    Unicode::String ownName;
    const bool hasOwnName = SwgCuiCommunityHost::get().getPlayerName(ownName);

    int index = 0;
    for (std::vector<MatchMakingCharacterResult>::const_iterator i = results.begin(); i != results.end(); ++i)
    {
        const MatchMakingCharacterResult &result = *i;
        if (hasOwnName && result.getName() == ownName)
        {
            formatCharacterMatch(result, ownLine);
        }
        else
        {
            const MatchMakingId &id = result.getMatchMakingId();
            const bool isFriend = id.isBitSet(MatchMakingId::B_friend);
            const bool isAway = id.isBitSet(MatchMakingId::B_awayFromKeyBoard);
            Group &group = isFriend ? (isAway ? friendAway : friendActive) : (isAway ? otherAway : otherActive);
            group.insert(std::make_pair(Unicode::toLower(result.getName()), result));
        }

        ++index;
        if (index >= s_maximumResults)
            break;
    }

    lines.clear();
    Unicode::String line;
    Group *const order[4] = { &otherAway, &otherActive, &friendAway, &friendActive };
    for (int g = 0; g < 4; ++g)
    {
        for (Group::const_iterator i = order[g]->begin(); i != order[g]->end(); ++i)
        {
            formatCharacterMatch(i->second, line);
            lines.push_back(line);
        }
    }
    lines.push_back(ownLine);                                                                              // an empty line when the player is not in the list
}
