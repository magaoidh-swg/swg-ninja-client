// MoodManagerClient.cpp -- see MoodManagerClient.h.
#include "MoodManagerClient.h"

#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "LocalizedStringTable.h"
#include "MoodManager.h"
#include "Random.h"
#include "UnicodeUtils.h"
#include "UtilityDiag.h"

#include <algorithm>
#include <map>
#include <vector>

namespace
{
    namespace Lines
    {
        const size_t NAME = 0;
        const size_t EMOTE = 1;
        const size_t ADVERB_START = 2;
    }

    const std::string s_moodTableName = "mood_types";
    const std::string s_idleAnimation = "neutral";
    const Unicode::String s_moodCommand = Unicode::narrowToWide("mood");
    const Unicode::String s_moodListCommand = Unicode::narrowToWide("moods");

    typedef std::map<uint32_t, Unicode::String> MoodIdNameMap;
    typedef std::map<Unicode::String, uint32_t> MoodNameIdMap;
    typedef std::map<uint32_t, std::string> MoodIdAnimationMap;
    typedef std::vector<Unicode::String> StringVector;
    typedef std::map<uint32_t, StringVector> MoodIdAdverbMap;

    MoodIdNameMap s_moodIdNameMap;
    MoodNameIdMap s_moodNameIdMap;
    MoodIdAnimationMap s_moodIdAnimationMap;
    MoodIdAdverbMap s_moodIdAdverbMap;
    bool s_installed = false;
    LocalizedStringTable *s_moodsTable = 0;

    void clearMaps()
    {
        s_moodIdNameMap.clear();
        s_moodNameIdMap.clear();
        s_moodIdAnimationMap.clear();
        s_moodIdAdverbMap.clear();
    }
}

void MoodManagerClient::install()
{
    clearMaps();

    s_moodsTable = LocalizationManager::getManager().fetchStringTable(s_moodTableName);
    if (!s_moodsTable)
    {
        UtilityDiag::warning("Unable to locate moods table: %s", s_moodTableName.c_str());
    }
    else
    {
        const LocalizedStringTable::NameMap_t &nameMap = s_moodsTable->getNameMap();
        for (LocalizedStringTable::NameMap_t::const_iterator it = nameMap.begin(); it != nameMap.end(); ++it)
        {
            const std::string &name = it->first;
            if (name == "none")
                continue;

            const uint32_t stringId = static_cast<uint32_t>(it->second);
            const uint32_t moodType = MoodManager::getMoodByCanonicalName(name);
            if (moodType == 0)
            {
                UtilityDiag::warning("MoodManagerClient '%s' specifies invalid mood type '%s'", s_moodTableName.c_str(), name.c_str());
                continue;
            }

            const LocalizedString *const locStr = s_moodsTable->getLocalizedString(stringId);
            if (!locStr)
                continue;

            const Unicode::String command = Unicode::narrowToWide(name);
            const Unicode::String animation = locStr->getStringLine(Lines::EMOTE);
            const Unicode::String lowerCommand = Unicode::toLower(command);

            s_moodIdNameMap.insert(std::make_pair(moodType, command));
            s_moodNameIdMap.insert(std::make_pair(lowerCommand, moodType));
            s_moodIdAnimationMap.insert(std::make_pair(moodType, Unicode::wideToNarrow(animation)));

            StringVector phrases;
            const size_t numLines = locStr->getNumLines();
            for (size_t i = Lines::ADVERB_START; i < numLines; ++i)
                phrases.push_back(locStr->getStringLine(i));
            s_moodIdAdverbMap.insert(std::make_pair(moodType, phrases));
        }
    }

    s_installed = true;
}

void MoodManagerClient::remove()
{
    clearMaps();
    if (s_moodsTable)
        LocalizationManager::getManager().releaseStringTable(s_moodsTable);
    s_installed = false;
}

bool MoodManagerClient::isInstalled()
{
    return s_installed;
}

const Unicode::String &MoodManagerClient::getMoodCommand()
{
    return s_moodCommand;
}

const Unicode::String &MoodManagerClient::getMoodListCommand()
{
    return s_moodListCommand;
}

const LocalizedStringTable *MoodManagerClient::getMoodsTable()
{
    return s_moodsTable;
}

uint32_t MoodManagerClient::getMoodByName(const Unicode::String &name)
{
    const MoodNameIdMap::const_iterator it = s_moodNameIdMap.find(Unicode::toLower(name));
    return it != s_moodNameIdMap.end() ? it->second : 0;
}

uint32_t MoodManagerClient::getMoodByAbbrevNoCase(const Unicode::String &abbrev)
{
    const Unicode::String lowerAbbrev = Unicode::toLower(abbrev);
    for (MoodNameIdMap::const_iterator it = s_moodNameIdMap.begin(); it != s_moodNameIdMap.end(); ++it)
    {
        // AbbrevFinder: t.first.compare(0, abbrev.length(), abbrev) == 0
        if (it->first.compare(0, lowerAbbrev.length(), lowerAbbrev) == 0)
            return it->second;
    }
    return 0;
}

bool MoodManagerClient::getMoodName(uint32_t mood, Unicode::String &name)
{
    const MoodIdNameMap::const_iterator it = s_moodIdNameMap.find(mood);
    if (it == s_moodIdNameMap.end())
        return false;
    name = it->second;
    return true;
}

bool MoodManagerClient::getMoodEmoteAnimation(uint32_t mood, std::string &emoteName)
{
    if (mood == 0)
    {
        emoteName = s_idleAnimation;
        return true;
    }

    const MoodIdAnimationMap::const_iterator it = s_moodIdAnimationMap.find(mood);
    if (it == s_moodIdAnimationMap.end())
    {
        UtilityDiag::warning("mood not found: %d", static_cast<int>(mood));
        return false;
    }

    emoteName = it->second;
    return !emoteName.empty() && emoteName[0] != '~';
}

Unicode::String MoodManagerClient::getMoodAdverbPhrase(uint32_t mood, bool random)
{
    const MoodIdAdverbMap::const_iterator it = s_moodIdAdverbMap.find(mood);
    if (it == s_moodIdAdverbMap.end())
        return Unicode::narrowToWide("ERROR ADVERB PHRASE NOT FOUND");

    const StringVector &phrases = it->second;
    if (phrases.empty())
        return Unicode::narrowToWide("ERROR ADVERB PHRASE IS EMPTY");

    int index = 0;
    if (random)
        index = Random::random() % static_cast<int>(phrases.size());
    return phrases[static_cast<size_t>(index)];
}
