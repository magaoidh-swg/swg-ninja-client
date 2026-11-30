// MoodManager.h -- chat mood id <-> canonical name table (chat/mood_types.iff).
//
#ifndef SWG_SHARED_GAME_DATA_MOODMANAGER_H
#define SWG_SHARED_GAME_DATA_MOODMANAGER_H

#include <cstdint>
#include <map>
#include <string>

class MoodManager
{
public:
    typedef std::map<std::string, uint32_t> StringIntMap;

    static void install();
    static void remove();
    static bool isInstalled();
    static uint32_t getMoodByCanonicalName(const std::string &name);
    static bool getCanonicalName(uint32_t id, std::string &name);
    static void getCanonicalMoods(StringIntMap &out);
    static void load(const std::string &filename);
};

#endif
