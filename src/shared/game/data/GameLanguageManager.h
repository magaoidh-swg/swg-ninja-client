// GameLanguageManager.h -- in-game languages (basic, wookiee, ...), datatables/game_language/game_language.iff.
//
#ifndef SWG_SHARED_GAME_DATA_GAMELANGUAGEMANAGER_H
#define SWG_SHARED_GAME_DATA_GAMELANGUAGEMANAGER_H

#include "GameDataText.h"
#include <cstdint>
#include <string>
#include <vector>

class GameLanguageManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static void getLanguages(std::vector<std::string> &languages);                          // not in the original
    static bool isLanguageValid(const std::string &languageName);
    static bool isLanguageValid(int languageId);
    static bool isLanguageAbbreviationValid(const GameDataUnicodeString &abbreviation, uint32_t &language);
    static void getLanguageSpeakSkillModName(int languageId, std::string &skillModName);
    static void getLanguageComprehendSkillModName(int languageId, std::string &skillModName);
    static int getLanguageId(const std::string &language);
    static bool isLanguageAudible(int languageId);
    static void convertToLanguage(const GameDataUnicodeString &source, int languageId, GameDataUnicodeString &destination);
    static void getLanguageName(int languageId, std::string &name);
    static int getBasicLanguageId();
    static void getLocalizedLanguageName(int languageId, GameDataUnicodeString &out);
    static void getLocalizedLanguageName(const std::string &language, GameDataUnicodeString &out);
    static int getStartingLanguage(int species);

    static const size_t minimumAbbreviationLength;
    static const size_t alphabetSize = 26;
};

#endif
