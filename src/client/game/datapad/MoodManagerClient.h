// MoodManagerClient.h -- client side mood table: mood id <-> chat command name, emote animation and adverb phrases (string table "mood_types").
//
#ifndef SWG_CLIENT_GAME_DATAPAD_MOODMANAGERCLIENT_H
#define SWG_CLIENT_GAME_DATAPAD_MOODMANAGERCLIENT_H

#include "Unicode.h"

#include <cstdint>
#include <string>

class LocalizedStringTable;

class MoodManagerClient
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static const Unicode::String &getMoodCommand();                                     // "mood"
    static const Unicode::String &getMoodListCommand();                                 // "moods"
    static const LocalizedStringTable *getMoodsTable();

    static uint32_t getMoodByName(const Unicode::String &name);
    static uint32_t getMoodByAbbrevNoCase(const Unicode::String &abbrev);
    static bool getMoodName(uint32_t mood, Unicode::String &name);
    static bool getMoodEmoteAnimation(uint32_t mood, std::string &emoteName);
    static Unicode::String getMoodAdverbPhrase(uint32_t mood, bool random);
};

#endif
