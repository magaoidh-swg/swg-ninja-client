// CuiChatFormatter.cpp -- see CuiChatFormatter.h.
#include "CuiChatFormatter.h"

#include "CuiChatExternals.h"
#include "CuiChatHost.h"
#include "CuiChatText.h"
#include "CuiSpatialChatManager.h"
#include "Fatal.h"
#include "GameLanguageManager.h"
#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "LocalizedStringTable.h"
#include "MoodManagerClient.h"
#include "Random.h"
#include "SpatialChatManager.h"
#include "UnicodeUtils.h"

#include <string>

namespace
{
    bool s_installed = false;
    const LocalizedStringTable *s_abbrevsTable = nullptr;
    const LocalizedStringTable *s_prepositionTable = nullptr;
    Unicode::String s_defaultPreposition;

    const char *const s_abbrevsTableName = "chat_format_abbrevs";    // 's sibling, string
    const char *const s_prepositionsTableName = "chat_prepositions"; // string

    Unicode::String narrow(const char *s) { return Unicode::narrowToWide(s); }

    const Unicode::String s_msgSep = narrow(": ");
    const Unicode::String s_green = narrow("\\#11ff44");
    const Unicode::String s_white = narrow("\\#ffffff");
    const Unicode::String s_yellow = narrow("\\#ffff44");

    // the static locals of the formatters: the locale test against "ja" is made once, on the first call of each function
    bool isJapanese() { return CuiChatHost::get().getUiLocale() == "ja"; }

    const Unicode::unicode_char_t s_breakingPunctuation[] = { '!', '?', '.', 0 };

    Unicode::unicode_char_t upper(Unicode::unicode_char_t c) { return static_cast<Unicode::unicode_char_t>(CuiChatText::crtToUpper(c)); }

    // the language suffix of formatStandard: valid, non-basic languages are announced
    bool languageIsAnnounced(const MessageQueueSpatialChat &chat)
    {
        return GameLanguageManager::isLanguageValid(static_cast<int>(chat.language)) && static_cast<int>(chat.language) != GameLanguageManager::getBasicLanguageId();
    }

    Unicode::String localizedLanguageName(int language)
    {
        std::u16string name;
        GameLanguageManager::getLocalizedLanguageName(language, name);
        return Unicode::String(name.begin(), name.end());
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

const Unicode::String &CuiChatFormatter::getGreen() { return s_green; }
const Unicode::String &CuiChatFormatter::getWhite() { return s_white; }
const Unicode::String &CuiChatFormatter::getYellow() { return s_yellow; }
const Unicode::String &CuiChatFormatter::getMessageSeparator() { return s_msgSep; }
const Unicode::String &CuiChatFormatter::getDefaultPreposition() { return s_defaultPreposition; }
bool CuiChatFormatter::isInstalled() { return s_installed; }

void CuiChatFormatter::install()
{
    s_installed = true;

    s_abbrevsTable = LocalizationManager::getManager().fetchStringTable(s_abbrevsTableName);
    if (!s_abbrevsTable)
        WarningStrictFatal("Unable to locate chat abbrevs table: %s", s_abbrevsTableName);

    s_prepositionTable = LocalizationManager::getManager().fetchStringTable(s_prepositionsTableName);
    if (!s_prepositionTable)
    {
        WarningStrictFatal("Unable to locate chat prepositions table: %s", s_prepositionsTableName);
        s_defaultPreposition = narrow("ERROR_PREPOSITION");
        return;
    }

    // the name "default" is looked up in the table's name map; a missing name yields id 0, which names no string
    const LocalizedString *const locstr = s_prepositionTable->getLocalizedString(std::string("default"));
    if (!locstr)
    {
        WarningStrictFatal("No default preposition");
        return;
    }
    s_defaultPreposition = locstr->getString();
}

void CuiChatFormatter::remove()
{
    if (s_abbrevsTable)
    {
        LocalizationManager::getManager().releaseStringTable(s_abbrevsTable);
        s_abbrevsTable = nullptr;
    }
    if (s_prepositionTable)
    {
        LocalizationManager::getManager().releaseStringTable(s_prepositionTable);
        s_prepositionTable = nullptr;
    }
    s_installed = false;
}

size_t CuiChatFormatter::countOccurances(const Unicode::String &str, Unicode::unicode_char_t c)
{
    size_t num = 0;
    size_t start = 0;
    while (start != Unicode::String::npos && start < str.size())
    {
        const size_t found = str.find(c, start);
        if (found == Unicode::String::npos)
            break;
        ++num;
        start = found + 1;
    }
    return num;
}

unsigned int CuiChatFormatter::countNestedDepth(const Unicode::String &str, Unicode::unicode_char_t open, Unicode::unicode_char_t close)
{
    const unsigned int numOpen = static_cast<unsigned int>(countOccurances(str, open));
    if (open == close)
        return numOpen & 1;
    return numOpen - static_cast<unsigned int>(countOccurances(str, close));
}

void CuiChatFormatter::formatStandard(const MessageQueueSpatialChat &spatialChat, Unicode::String &str, TextPosition position, bool randomMoodPhrase)
{
    CuiChatHost &host = CuiChatHost::get();
    const bool useJapanese = isJapanese();

    const CuiChat::ObjectHandle source = host.getObjectById(spatialChat.sourceId);
    const CuiChat::ObjectHandle target = host.getObjectById(spatialChat.targetId);

    // the ship the player pilots speaking to the player: no "x says to y"
    if (source == host.getPlayerPilotedShip() && target == host.getClientPlayer())
        return;

    Unicode::String phrase = host.getLocalizedName(source);

    const unsigned int chatType = spatialChat.chatType ? spatialChat.chatType : SpatialChatManager::getDefaultChatType();
    const Unicode::String verbPhrase = CuiSpatialChatManager::getChatVerbPhrase(chatType);

    const Unicode::String *preposition = nullptr;
    if (target)
    {
        std::string canonicalChatName;
        if (!SpatialChatManager::getChatNameByType(chatType, canonicalChatName))
        {
            Warning("Can't find chat type for %d", static_cast<int>(chatType));
            return;
        }

        if (!s_prepositionTable)
            preposition = &s_defaultPreposition;
        else
        {
            const LocalizedString *const prepLocStr = s_prepositionTable->getLocalizedString(s_prepositionTable->getIdByName(canonicalChatName));
            if (!prepLocStr)
                preposition = &s_defaultPreposition;
            else
            {
                preposition = &prepLocStr->getString();
                if (preposition->empty())
                    preposition = nullptr;
            }
        }
    }

    const Unicode::String moodPhraseRaw = spatialChat.mood ? MoodManagerClient::getMoodAdverbPhrase(spatialChat.mood, randomMoodPhrase) : Unicode::String();
    const Unicode::String moodPhrase = host.processRaw(moodPhraseRaw, source, target, nullptr);

    if (!moodPhrase.empty() && moodPhrase[0] == ',')
    {
        // moodphrases that start with a comma go after the verb and after the target
        phrase.append(1, ' ');
        if (!useJapanese)
            phrase += verbPhrase;

        if (target)
        {
            if (preposition)
            {
                phrase.append(1, ' ');
                phrase += *preposition;
            }
            phrase.append(1, ' ');
            phrase += host.getLocalizedName(target);
        }

        phrase += moodPhrase;
        if (useJapanese)
            phrase += verbPhrase;
    }
    else if (target && !preposition)
    {
        // targets with a null preposition: the simplified mood phrase goes BEFORE the verb phrase
        if (!moodPhrase.empty() && moodPhrase[0] != ' ')
        {
            phrase.append(1, ' ');
            phrase += moodPhrase;
        }

        if (!useJapanese)
            phrase.append(1, ' ');
        phrase += verbPhrase;
        if (!useJapanese)
            phrase.append(1, ' ');
        phrase += host.getLocalizedName(target);
    }
    else
    {
        if (!useJapanese)
        {
            phrase.append(1, ' ');
            phrase += verbPhrase;
        }

        if (!moodPhrase.empty())
        {
            if (!useJapanese)
                phrase.append(1, ' ');
            phrase += moodPhrase;
        }
        if (useJapanese)
            phrase += verbPhrase;

        if (target)
        {
            if (preposition)
            {
                if (!useJapanese)
                    phrase.append(1, ' ');
                phrase += *preposition;
            }
            if (!useJapanese)
                phrase.append(1, ' ');
            phrase += host.getLocalizedName(target);
        }
    }

    // stick it all together
    if (position == TP_First)
    {
        str.insert(static_cast<size_t>(0), 1, static_cast<Unicode::unicode_char_t>('"'));
        str.append(1, '"');
        str.append(1, ',');
        str.append(1, ' ');
        str += s_green;
        str += phrase;

        if (languageIsAnnounced(spatialChat))
        {
            if (!useJapanese)
            {
                str.append(1, ' ');
                str += host.localize(CuiStringIdsChat::token_in());
                str.append(1, ' ');
            }
            else
                str.append(1, '[');

            str += localizedLanguageName(spatialChat.language);

            if (useJapanese)
                str.append(1, ']');
        }

        str += narrow(".\\#.");
    }
    else
    {
        phrase += narrow(", \\#.\"");
        str = s_green + phrase + str;
        str.append(1, '"');

        if (languageIsAnnounced(spatialChat))
        {
            if (!useJapanese)
            {
                str.append(1, ' ');
                str += s_green;
                str += host.localize(CuiStringIdsChat::token_in());
                str.append(1, ' ');
            }
            else
            {
                str += s_green;
                str.append(1, '[');
            }

            str += localizedLanguageName(spatialChat.language);

            if (useJapanese)
                str.append(1, ']');

            str += narrow(".\\#.");
        }
    }
}

void CuiChatFormatter::formatDiku(const MessageQueueSpatialChat &spatialChat, Unicode::String &str)
{
    formatStandard(spatialChat, str, isJapanese() ? TP_First : TP_Last, false);
}

// username [verb,mood]>target: message
void CuiChatFormatter::formatRaw(const MessageQueueSpatialChat &spatialChat, Unicode::String &str)
{
    CuiChatHost &host = CuiChatHost::get();

    const CuiChat::ObjectHandle source = host.getObjectById(spatialChat.sourceId);
    const CuiChat::ObjectHandle target = host.getObjectById(spatialChat.targetId);

    const Unicode::String verbPhrase = CuiSpatialChatManager::getChatVerbPhrase(spatialChat.chatType);
    const Unicode::String moodPhrase = spatialChat.mood ? MoodManagerClient::getMoodAdverbPhrase(spatialChat.mood, false) : Unicode::String();
    const bool useJapanese = isJapanese();

    Unicode::String prefix(s_green + host.getLocalizedName(source));

    if (!verbPhrase.empty() || !moodPhrase.empty())
    {
        prefix.append(1, ' ');
        prefix += s_yellow;
        prefix.append(1, '[');
        prefix += s_green;

        bool needsComma = false;

        if (!useJapanese && !verbPhrase.empty())
        {
            prefix += verbPhrase;
            needsComma = true;
        }

        if (!moodPhrase.empty())
        {
            if (needsComma)
            {
                prefix += s_yellow;
                prefix.append(1, ',');
                prefix += s_green;
            }
            prefix += moodPhrase;
        }

        if (useJapanese && !verbPhrase.empty())
            prefix += verbPhrase;

        prefix += s_yellow;
        prefix.append(1, ']');
    }

    if (target)
    {
        prefix.append(1, '>');
        prefix += s_green;
        prefix += host.getLocalizedName(target);
    }

    str = prefix + s_white + s_msgSep + str;
}

void CuiChatFormatter::formatProse(const MessageQueueSpatialChat &spatialChat, Unicode::String &str)
{
    CuiChatHost &host = CuiChatHost::get();
    host.getObjectById(spatialChat.sourceId);       // the result is not used

    const bool useJapanese = isJapanese();

    // first break the string into two parts if possible
    size_t first_end = 0;
    size_t second_start = 0;
    const size_t first_start = str.find_first_not_of(Unicode::whitespace);
    if (first_start == Unicode::String::npos)
    {
        str = narrow("empty string in prose formatter.\n");
        return;
    }

    for (size_t pos = 0; pos != Unicode::String::npos;)
    {
        const size_t punc_start = str.find_first_of(s_breakingPunctuation, pos);
        if (punc_start == Unicode::String::npos)
            break;

        const size_t punc_end = str.find_first_not_of(s_breakingPunctuation, punc_start + 1);
        if (punc_end == Unicode::String::npos)
            break;

        // all breaks must be followed with a space
        if (str[punc_end] != ' ')
        {
            pos = punc_end;
            continue;
        }

        // a single '.' followed by a space may end an abbreviation
        if (punc_end - punc_start == 1 && str[punc_end - 1] == '.')
        {
            bool ok = true;

            if (s_abbrevsTable)
            {
                const LocalizedString *const locstr = s_abbrevsTable->getLocalizedString(s_abbrevsTable->getIdByName("default"));
                const size_t numAbbrevs = locstr ? locstr->getNumLines() : 0;

                // the text in front of the '.', lower case
                const Unicode::String lesserString(Unicode::toLower(str.substr(first_start, (punc_end - first_start) - 1)));

                for (size_t i = 0; i < numAbbrevs; ++i)
                {
                    const Unicode::String abbrev(locstr->getStringLine(i));
                    if (abbrev.empty())
                        continue;

                    const size_t abbrevLen = abbrev.size();
                    if (abbrevLen < punc_end - first_start && abbrevLen <= lesserString.size())
                    {
                        // the abbreviation must start after a space
                        if (lesserString.size() < abbrevLen + 1 || lesserString[(lesserString.size() - abbrevLen) - 1] == ' ')
                        {
                            if (abbrev.compare(0, abbrevLen, lesserString, lesserString.size() - abbrevLen, abbrevLen) == 0)
                            {
                                ok = false;
                                break;
                            }
                        }
                    }
                }
            }

            if (!ok)
            {
                pos = punc_end;
                continue;
            }
        }

        // nested enclosures: (), {}, [], ""
        static const Unicode::unicode_char_t enclosing[4][2] = { { '(', ')' }, { '{', '}' }, { '[', ']' }, { '"', '"' } };

        const Unicode::String strSegment(str.substr(first_start, punc_end - first_start));
        bool nested = false;
        for (int i = 0; i < 4; ++i)
        {
            if (countNestedDepth(strSegment, enclosing[i][0], enclosing[i][1]) != 0)
            {
                nested = true;
                break;
            }
        }
        if (nested)
        {
            pos = punc_end;
            continue;
        }

        second_start = str.find_first_not_of(' ', punc_end);
        first_end = punc_end;
        break;
    }

    // add an end period if needed
    {
        const Unicode::unicode_char_t lastChar = str[str.size() - 1];
        bool hasEndPunctuation = false;
        for (int i = 0; s_breakingPunctuation[i] != 0; ++i)
        {
            if (s_breakingPunctuation[i] == lastChar)
            {
                hasEndPunctuation = true;
                break;
            }
        }
        if (!hasEndPunctuation)
            str.append(1, '.');
    }

    // str has been split into two sections
    if (first_end != first_start && first_end != Unicode::String::npos && second_start != Unicode::String::npos)
    {
        Unicode::String first(str.substr(first_start, first_end - first_start));
        first[0] = upper(first[0]);

        Unicode::String second(str.substr(second_start));
        second[0] = upper(second[0]);

        if (Random::random() % 3 == 0)
        {
            formatStandard(spatialChat, first, TP_First, true);

            str = first;
            str.append(2, ' ');
            str.append(s_white);
            str.append(1, '"');
            str += second;
            str.append(1, '"');
            return;
        }

        // put the capitalized sentences together
        str = first;
        str.append(2, ' ');
        str += second;
    }

    // there was no split, one section only
    str = str.substr(first_start);
    str[0] = upper(str[0]);

    TextPosition position = TP_First;
    if (!useJapanese)
        position = (Random::random() % 2 == 0) ? TP_Last : TP_First;
    formatStandard(spatialChat, str, position, true);
}

// ShipName - SpeakerName<StationName> : text
void CuiChatFormatter::formatSpaceComm(const MessageQueueSpatialChat &spatialChat, Unicode::String &str)
{
    CuiChatHost &host = CuiChatHost::get();
    const CuiChat::ObjectHandle source = host.getObjectById(spatialChat.sourceId);
    const unsigned int flags = spatialChat.flags;

    Unicode::String phrase(s_green);
    phrase += host.getLocalizedName(source);
    phrase += ' ';
    phrase += '-';
    phrase += ' ';
    phrase += spatialChat.sourceName;
    phrase += '<';
    if (flags & MessageQueueSpatialChat::F_shipPilot)
        phrase += host.localize(CuiStringIdsChat::spatial_station_pilot());
    if (flags & MessageQueueSpatialChat::F_shipOperations)
        phrase += host.localize(CuiStringIdsChat::spatial_station_operations());
    if (flags & MessageQueueSpatialChat::F_shipGunner)
        phrase += host.localize(CuiStringIdsChat::spatial_station_gunner());
    phrase += '>';
    phrase += ' ';
    phrase += ':';
    phrase += ' ';
    str = phrase + s_white + str;
}
