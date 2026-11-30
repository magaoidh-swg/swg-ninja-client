// MatchMakingManager.cpp -- see MatchMakingManager.h for the Host seams.
#include "MatchMakingManager.h"

#include "CommunityManager.h"
#include "CuiStringIdsCommunity.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Ftol.h"
#include "IffSource.h"
#include "InstallTimer.h"
#include "LocalMachineOptionManager.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>

namespace
{
    using Manager = MatchMakingManager;
    using Categories = Manager::Categories;
    using TypeMap = Manager::TypeNameToBitMap;
    using Ratings = std::pair<float, float>;   // (preference -> profile, profile -> profile), both 0..1

    Manager::Host *s_host = nullptr;
    Manager::RandomSource s_random = nullptr;

    Manager::Host &requireHost()
    {
        if (s_host != nullptr)
            return *s_host;
        std::fputs("MatchMakingManager: no Host installed (MatchMakingManager::setHost)\n", stderr);
        std::abort();
    }

    // _rand unless a test supplied its own source
    int nextRandom()
    {
        if (s_random != nullptr)
            return s_random();
        return std::rand();
    }

    // the two transceivers of the manager
    MessageDispatch::Transceiver<Manager::Messages::MatchFoundResult::Result const &, Manager::Messages::MatchFoundResult> s_resultChannel;
    MessageDispatch::Transceiver<Manager::Messages::MatchFoundResultString::MatchMakingResultString const &, Manager::Messages::MatchFoundResultString>
        s_resultTextChannel;

    std::set<NetworkId> s_announced;                  // matches already shown
    std::map<NetworkId, Ratings> s_pending;           // matches waiting to be shown
    std::vector<NetworkId> s_stale;                   // scratch list of the clean up pass

    // the three countdowns: the announcement interval (20 s) and the clean up interval (4 s) are constants; the search
    // interval is the "MatchMakingUpdateTime" option
    float const cs_announceInterval = 20.0f;
    float const cs_cleanInterval = 4.0f;
    size_t const cs_pendingLimit = 100;
    float s_announceCountdown = cs_announceInterval;
    float s_cleanCountdown = cs_cleanInterval;
    float s_searchInterval = 0.0f;
    float s_searchCountdown = 0.0f;
    float s_sensitivity = 0.0f;
    MatchMakingId s_preference;
    std::string s_preferenceText;
    Categories s_categories;

    void forgetMatches()
    {
        s_announced.clear();
        s_pending.clear();
    }

    // decrements a countdown; true (and the countdown is re-armed) when it ran out (a NaN countdown never runs out)
    bool expired(float &countdown, float elapsed, float rearm)
    {
        countdown = countdown - elapsed;
        if (!(countdown <= 0.0f))
            return false;
        countdown = rearm;
        return true;
    }

    // the localized, lower case, narrow name of a "ui_cmnty" string id that is stored in `column` of the match making table
    std::string tableName(DataTable const &table, char const *column, int row)
    {
        StringId const id("ui_cmnty", table.getStringValue(column, row));
        return Unicode::wideToNarrow(Unicode::toLower(id.localize()));
    }

    void setEveryBit(MatchMakingId &target, TypeMap const &types)
    {
        for (auto const &type : types)
            target.setBit(static_cast<MatchMakingId::Bit>(type.second));
    }

    bool contains(std::string const &haystack, std::string const &needle)
    {
        return std::strstr(haystack.c_str(), needle.c_str()) != nullptr;
    }

    // the quick match search, in the original's order: an exact category, an exact type (the first category that knows the type decides; a stored -1
    // ends this stage), a partial category name, then for every category its first partially matching type
    void resolveQuickMatch(std::string const &wanted, MatchMakingId &result)
    {
        Categories::const_iterator const exact = s_categories.find(wanted);
        if (exact != s_categories.end())
        {
            setEveryBit(result, exact->second);
            return;
        }

        for (auto const &category : s_categories)
        {
            TypeMap::const_iterator const type = category.second.find(wanted);
            if (type == category.second.end())
                continue;
            if (type->second == -1)
                break;
            result.setBit(static_cast<MatchMakingId::Bit>(type->second));
            return;
        }

        for (auto const &category : s_categories)
        {
            if (!contains(category.first, wanted))
                continue;
            setEveryBit(result, category.second);
            return;
        }

        for (auto const &category : s_categories)
        {
            for (auto const &type : category.second)
            {
                if (!contains(type.first, wanted))
                    continue;
                result.setBit(static_cast<MatchMakingId::Bit>(type.second));
                break;
            }
        }
    }

    // the six PlayerObject bit queries; false without a player object
    bool localPlayerHasBit(MatchMakingId::Bit bit)
    {
        MatchMakingId personal;
        if (!requireHost().getConstPlayerMatchMakingId(personal))
            return false;
        return personal.isBitSet(bit);
    }

    // the announcement of a match: the name / percent prose on the string channel, then the full result record
    void announce(NetworkId const &who, Ratings const &ratings)
    {
        Manager::Host &host = requireHost();
        Unicode::String name;
        if (!host.getClientObjectName(who, name))
            return;

        CuiStringVariablesData prose;
        X87::Rounder const toNearest;
        prose.digit_i = SharedMath::ftolLow32(toNearest(static_cast<double>(ratings.first) * 100.0));   // fmul 100.0f, __ftol
        prose.targetName = name;
        s_resultTextChannel.emitMessage(host.process(CuiStringIdsCommunity::match_found_prose(), prose));

        MatchMakingResult record;
        record.setPlayerName(name);
        record.setSystemTime(host.getSystemSeconds());
        record.setPreferenceToProfileMatchPercent(ratings.first);
        record.setProfileMatchPercent(ratings.second);
        s_resultChannel.emitMessage(record);
    }
}

void MatchMakingManager::setHost(Host *h) { s_host = h; }
MatchMakingManager::Host *MatchMakingManager::getHost() { return s_host; }
void MatchMakingManager::setRandomSource(RandomSource source) { s_random = source; }

// the three options, then the category / type table (one bit per row)
void MatchMakingManager::install()
{
    InstallTimer const timer("MatchMakingManager::install");

    CurrentUserOptionManager::registerOption(s_sensitivity, "ClientGame", "MatchMakingSensitivity");
    CurrentUserOptionManager::registerOption(s_searchInterval, "ClientGame", "MatchMakingUpdateTime");
    CurrentUserOptionManager::registerOption(s_preferenceText, "ClientGame", "MatchMakingPersonalPreferenceId");

    char const tablePath[] = "datatables/matchmaking/matchmaking.iff";
    Iff source;
    if (IffSource::open(tablePath, source, true))
    {
        DataTable table;
        table.load(source);

        int const rows = table.getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            std::string const categoryName = tableName(table, "category", row);
            std::string const typeName = tableName(table, "type", row);

            // a known type keeps its first row; a new category starts with this one type
            Categories::iterator const known = s_categories.find(categoryName);
            if (known == s_categories.end())
            {
                TypeMap fresh;
                fresh.insert(TypeMap::value_type(typeName, row));
                s_categories.insert(Categories::value_type(categoryName, fresh));
            }
            else if (known->second.find(typeName) == known->second.end())
            {
                known->second.insert(TypeMap::value_type(typeName, row));
            }
        }
    }

    ExitChain::add(&MatchMakingManager::remove, "MatchMakingManager::remove", 0, false);
}

void MatchMakingManager::remove()
{
    forgetMatches();
    s_stale.clear();
}

// three independent countdowns -- the search for new matches (only with a positive update time), the clean up of announced matches whose
// object left the client, and the announcement of one random pending match
void MatchMakingManager::alter(float deltaTime)
{
    if (s_searchInterval > 0.0f && expired(s_searchCountdown, deltaTime, s_searchInterval))
    {
        if (void *const self = requireHost().getPlayer())
            findMatches(self);
    }

    if (expired(s_cleanCountdown, deltaTime, cs_cleanInterval))
    {
        for (NetworkId const &id : s_announced)
            if (!requireHost().objectExists(id))
                s_stale.push_back(id);
        for (NetworkId const &id : s_stale)
            s_announced.erase(id);
        s_stale.clear();
    }

    if (!expired(s_announceCountdown, deltaTime, cs_announceInterval) || s_pending.empty())
        return;

    // rand() % count steps from the first pending entry
    auto chosen = s_pending.begin();
    for (int steps = nextRandom() % static_cast<int>(s_pending.size()); steps > 0; --steps)
        ++chosen;

    NetworkId const who = chosen->first;
    announce(who, chosen->second);

    // shown (or gone): either way it moves from the pending map to the announced set
    s_announced.insert(who);
    s_pending.erase(chosen);
}

void MatchMakingManager::findMatches(void *playerObject)
{
    Host &host = requireHost();

    // the player must be a creature with a PlayerObject (otherwise the original's per-object test fails for every object)
    CreatureInfo self;
    if (!host.getCreatureInfo(playerObject, self))
        return;

    int const count = host.getNumberOfTangibleObjects();
    for (int index = 0; index < count; ++index)
    {
        void *const candidate = host.getTangibleObject(index);
        if (candidate == playerObject)
            continue;

        CreatureInfo other;
        if (!host.getCreatureInfo(candidate, other))
            continue;

        // getMatchPercent leaves its quotient in st(0); `fst` keeps a float copy and `fcomp` tests the unrounded value against the
        // sensitivity (a 53 bit 1/3 is below a sensitivity of 1.0f / 3.0f, the float copy is not)
        double const preferenceRatio = s_preference.getMatchRatio(other.personalId);
        if (!(static_cast<double>(s_sensitivity) <= preferenceRatio))
            continue;
        if (CommunityManager::isIgnored(other.localizedName))
            continue;

        bool const alreadyKnown = s_pending.count(other.id) != 0 || s_announced.count(other.id) != 0;
        if (alreadyKnown || s_pending.size() >= cs_pendingLimit)
            continue;

        Ratings const ratings(static_cast<float>(preferenceRatio), self.personalId.getMatchPercent(other.personalId));
        s_pending.insert(std::make_pair(other.id, ratings));
    }
}

// a negative or unchanged time is ignored; a new one also restarts the countdown
void MatchMakingManager::setUpdateTime(float seconds)
{
    if (!(seconds >= 0.0f) || seconds == s_searchInterval)
        return;
    s_searchInterval = seconds;
    s_searchCountdown = seconds;
}

float MatchMakingManager::getUpdateTime() { return s_searchInterval; }

// clamped to 0 .. 1
void MatchMakingManager::setSensitivity(float percent)
{
    float clamped = percent;
    if (percent < 0.0f)
        clamped = 0.0f;
    else if (percent > 1.0f)
        clamped = 1.0f;
    s_sensitivity = clamped;
}

float MatchMakingManager::getSensitivity() { return s_sensitivity; }

bool MatchMakingManager::isAnonymous() { return localPlayerHasBit(MatchMakingId::B_anonymous); }
bool MatchMakingManager::isRolePlay() { return localPlayerHasBit(MatchMakingId::B_rolePlay); }
bool MatchMakingManager::isHelper() { return localPlayerHasBit(MatchMakingId::B_helper); }
bool MatchMakingManager::isLookingForGroup() { return localPlayerHasBit(MatchMakingId::B_lookingForGroup); }
bool MatchMakingManager::isAwayFromKeyBoard() { return localPlayerHasBit(MatchMakingId::B_awayFromKeyBoard); }
bool MatchMakingManager::isDisplayingFactionRank() { return localPlayerHasBit(MatchMakingId::B_displayingFactionRank); }

// the option string follows the id, and every known match is forgotten
void MatchMakingManager::setPreferenceId(MatchMakingId const &preference)
{
    s_preference = preference;
    s_preference.packIntString(s_preferenceText);
    forgetMatches();
}

MatchMakingId const &MatchMakingManager::getPreferenceId() { return s_preference; }

void MatchMakingManager::loadUserSettings()
{
    s_preference.unPackIntString(s_preferenceText);
}

// resolves the query to bits, then lists every (not ignored) player whose profile matches them; the whole answer goes out as one string
void MatchMakingManager::findQuickMatch(Unicode::String const &quickMatchString)
{
    Host &host = requireHost();

    MatchMakingId wanted;
    resolveQuickMatch(Unicode::wideToNarrow(Unicode::toLower(quickMatchString)), wanted);

    Unicode::String answer;
    {
        CuiStringVariablesData title;
        title.sourceName = quickMatchString;
        answer += host.process(CuiStringIdsCommunity::quick_match_title(), title);
        answer += static_cast<Unicode::unicode_char_t>('\n');
    }

    if (wanted.getSetBitCount() < 1)
    {
        answer += CuiStringIdsCommunity::quick_match_bad_parameters().localize();
        s_resultTextChannel.emitMessage(answer);
        return;
    }

    int hits = 0;
    MatchMakingId ownProfile;
    if (host.getConstPlayerMatchMakingId(ownProfile))
    {
        int const count = host.getNumberOfTangibleObjects();
        for (int index = 0; index < count; ++index)
        {
            CreatureInfo other;
            if (!host.getCreatureInfo(host.getTangibleObject(index), other))
                continue;
            if (CommunityManager::isIgnored(other.localizedName))
                continue;
            if (!(wanted.getMatchPercent(other.personalId) > 0.0f))
                continue;
            answer += other.localizedName;
            answer += static_cast<Unicode::unicode_char_t>('\n');
            ++hits;
        }
    }

    if (hits > 1)
    {
        CuiStringVariablesData many;
        many.digit_i = hits;
        answer += host.process(CuiStringIdsCommunity::quick_match_many(), many);
    }
    else if (hits == 1)
    {
        answer += CuiStringIdsCommunity::quick_match_one().localize();
    }
    else
    {
        answer += CuiStringIdsCommunity::quick_match_none().localize();
    }

    s_resultTextChannel.emitMessage(answer);
}

MatchMakingManager::Categories const &MatchMakingManager::getCategoriesForTest() { return s_categories; }
size_t MatchMakingManager::getQueuedMatchCountForTest() { return s_pending.size(); }
size_t MatchMakingManager::getDisplayedMatchCountForTest() { return s_announced.size(); }
std::string MatchMakingManager::getPreferenceIdIntStringForTest() { return s_preferenceText; }

std::string MatchMakingManager::getTimersForTest()
{
    float const snapshot[5] = { s_announceCountdown, s_cleanCountdown, s_searchInterval, s_searchCountdown, s_sensitivity };
    uint32_t raw[5];
    std::memcpy(raw, snapshot, sizeof(raw));
    char text[120];
    std::snprintf(text, sizeof(text), "disp=%08x clean=%08x upd=%08x timer=%08x sens=%08x", raw[0], raw[1], raw[2], raw[3], raw[4]);
    return text;
}

void MatchMakingManager::resetForTest()
{
    forgetMatches();
    s_stale.clear();
    s_announceCountdown = cs_announceInterval;
    s_cleanCountdown = cs_cleanInterval;
    s_searchInterval = 0.0f;
    s_searchCountdown = 0.0f;
    s_sensitivity = 0.0f;
    s_preference.reset();
    s_preferenceText.clear();
    s_categories.clear();
}
