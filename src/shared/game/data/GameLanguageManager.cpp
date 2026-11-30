// GameLanguageManager.cpp -- see GameLanguageManager.h.
#include "GameLanguageManager.h"

#include "DataTable.h"
#include "ExitChain.h"
#include "GameDataLocalization.h"
#include "IffSource.h"
#include "SharedStringIds.h"

#include <map>

namespace
{
    struct LanguageInfo                                     // default constructor; map value at node +0x1c
    {
        LanguageInfo() : id(0), audible(false) {}
        GameDataUnicodeString localizedName;                // +0x00
        std::vector<std::string> alphabet;                  // +0x0c (26 entries, a..z)
        int id;                                             // +0x18  (node +0x34)
        bool audible;                                       // +0x1c  (node +0x38)
        std::string speakSkillModName;
        std::string comprehendSkillModName;
        std::string stringIdName;                           // node +0x54
    };

    std::map<std::string, LanguageInfo> s_gameLanguages;
    bool s_installed = false;
    void removeAtExit() { GameLanguageManager::remove(); }
}

const size_t GameLanguageManager::minimumAbbreviationLength = 5;

static GameDataUnicodeString wideToLower(const GameDataUnicodeString &s)
{
    GameDataUnicodeString r(s);
    for (size_t i = 0; i < r.size(); ++i)
        if (r[i] >= u'A' && r[i] <= u'Z')
            r[i] = static_cast<char16_t>(r[i] + (u'a' - u'A'));
    return r;
}

void GameLanguageManager::install()
{
    s_installed = true;
    ExitChain::add(removeAtExit, "GameLanguageManager::remove");

    Iff iff;
    if (!IffSource::open("datatables/game_language/game_language.iff", iff, true))
        return;
    DataTable table;
    table.load(iff);
    const int rowCount = table.getNumRows();

    s_gameLanguages.clear();

    // 0x18d... column names: a b c d e f g h h j k l m n o p q r s t u v w x y z   (the second "h" is the binary's, see header)
    static const char *const alphabetColumns[26] = {
        "a", "b", "c", "d", "e", "f", "g", "h", "h", "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z"
    };

    int languageId = 1;
    for (int row = 0; row < rowCount; ++row)
    {
        LanguageInfo info;
        info.alphabet.reserve(26);
        for (int i = 0; i < 26; ++i)
            info.alphabet.push_back(table.getStringValue(alphabetColumns[i], row));
        info.stringIdName = GameDataText::toLower(table.getStringValue("stringId", row));          // s_stringId_0187d1e4
        GameDataLocalization::localize("game_language", info.stringIdName, info.localizedName);
        info.id = languageId;
        info.audible = table.getIntValue("audible", row) != 0;
        info.speakSkillModName = GameDataText::toLower(table.getStringValue("speakSkillModName", row));
        info.comprehendSkillModName = GameDataText::toLower(table.getStringValue("comprehendSkillModName", row));
        s_gameLanguages.insert(std::make_pair(info.stringIdName, info));
        ++languageId;
    }
}

void GameLanguageManager::remove()
{
    s_installed = false;
}

bool GameLanguageManager::isInstalled() { return s_installed; }

// No counterpart in this build (is the language map's constructor, not an accessor): reconstruction-only introspection
// accessor over the map keys, used by the tests and by callers that need the language list.
void GameLanguageManager::getLanguages(std::vector<std::string> &languages)
{
    languages.clear();
    languages.reserve(s_gameLanguages.size());
    for (std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.begin(); it != s_gameLanguages.end(); ++it)
        languages.push_back(it->first);
}

bool GameLanguageManager::isLanguageValid(const std::string &languageName)
{
    return s_gameLanguages.find(languageName) != s_gameLanguages.end();
}

bool GameLanguageManager::isLanguageValid(int languageId)
{
    for (std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.begin(); it != s_gameLanguages.end(); ++it)
        if (it->second.id == languageId)
            return true;
    return false;
}

bool GameLanguageManager::isLanguageAbbreviationValid(const GameDataUnicodeString &abbreviation, uint32_t &language)
{
    for (std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.begin(); it != s_gameLanguages.end(); ++it)
    {
        const std::string lower = GameDataText::wideToNarrow(wideToLower(abbreviation));
        const std::string &name = it->second.stringIdName;
        if ((lower.size() >= minimumAbbreviationLength || lower.size() == name.size()) && lower.size() <= name.size())
        {
            bool match = true;
            for (size_t i = 0; i < lower.size(); ++i)
            {
                if (lower[i] != name[i])
                {
                    match = false;
                    break;
                }
            }
            if (match)
            {
                language = static_cast<uint32_t>(it->second.id);
                return true;
            }
        }
    }
    return false;
}

void GameLanguageManager::getLanguageSpeakSkillModName(int languageId, std::string &skillModName)
{
    skillModName.clear();
    std::string name;
    getLanguageName(languageId, name);
    std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.find(name);
    if (it != s_gameLanguages.end())
        skillModName = it->second.speakSkillModName;
}

void GameLanguageManager::getLanguageComprehendSkillModName(int languageId, std::string &skillModName)
{
    skillModName.clear();
    std::string name;
    getLanguageName(languageId, name);
    std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.find(name);
    if (it != s_gameLanguages.end())
        skillModName = it->second.comprehendSkillModName;
}

int GameLanguageManager::getLanguageId(const std::string &language)
{
    std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.find(language);
    return it == s_gameLanguages.end() ? 0 : it->second.id;
}

bool GameLanguageManager::isLanguageAudible(int languageId)
{
    bool result = false;
    if (languageId > 0)
    {
        for (std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.begin(); it != s_gameLanguages.end(); ++it)
            if (it->second.id == languageId)
                result = it->second.audible;
    }
    return result;
}

void GameLanguageManager::convertToLanguage(const GameDataUnicodeString &source, int languageId, GameDataUnicodeString &destination)
{
    if (languageId < 1)
    {
        destination = source;
        return;
    }
    std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.begin();
    while (it != s_gameLanguages.end() && it->second.id != languageId)
        ++it;
    if (it == s_gameLanguages.end())
        return;                                             // destination untouched, as in the binary

    destination.clear();
    GameDataUnicodeString result;
    const std::string narrow = GameDataText::wideToNarrow(source);
    for (size_t i = 0; i < narrow.size(); ++i)
    {
        const char character = narrow[i];                   // plain (signed) char, compared with 'a' exactly like the binary
        int adjusted = static_cast<int>(character);
        if (character < 'a')
            adjusted += 32;
        adjusted -= 'a';
        if (it->second.alphabet.size() == 26 && adjusted > -1 && adjusted < 26 && !it->second.alphabet[static_cast<size_t>(adjusted)].empty())
        {
            const std::string &letter = it->second.alphabet[static_cast<size_t>(adjusted)];
            if (character >= 'a')
                result += GameDataText::narrowToWide(letter);
            else
                result += GameDataText::narrowToWide(GameDataText::toUpper(letter));
        }
        else
            result.push_back(static_cast<char16_t>(static_cast<unsigned char>(character)));
    }
    destination = result;
}

void GameLanguageManager::getLanguageName(int languageId, std::string &name)
{
    name.clear();
    for (std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.begin(); it != s_gameLanguages.end(); ++it)
    {
        if (it->second.id == languageId)
        {
            name = it->first;
            return;
        }
    }
}

int GameLanguageManager::getBasicLanguageId() { return getLanguageId("basic"); }

void GameLanguageManager::getLocalizedLanguageName(int languageId, GameDataUnicodeString &out)
{
    std::string name;
    getLanguageName(languageId, name);
    getLocalizedLanguageName(name, out);
}

void GameLanguageManager::getLocalizedLanguageName(const std::string &language, GameDataUnicodeString &out)
{
    out.clear();
    if (language.empty())
    {
        GameDataLocalization::localize(SharedStringIds::basic.table, SharedStringIds::basic.name, out);
        return;
    }
    std::map<std::string, LanguageInfo>::const_iterator it = s_gameLanguages.find(language);
    if (it != s_gameLanguages.end())
        out = it->second.localizedName;
}

int GameLanguageManager::getStartingLanguage(int species)
{
    int result = getBasicLanguageId();
    if (species == 4)                                       // SharedCreatureObjectTemplate::SP_wookiee
        result = getLanguageId("shyriiwook");
    return result;
}
