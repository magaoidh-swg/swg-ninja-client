// QuestManager.h -- the registry of all quests listed in misc/quest_crc_string_table.iff.
//
#ifndef SWG_SHARED_GAME_PACKAGING_QUESTMANAGER_H
#define SWG_SHARED_GAME_PACKAGING_QUESTMANAGER_H

#include "Quest.h"

#include <cstdint>
#include <string>

class QuestManager
{
public:
    static void install();
    static void reloadQuests();
    static void remove();                                                         // private in the original; the exit chain calls it
    static bool isInstalled();

    static const Quest *getQuest(uint32_t questCrc);
    static const Quest *getQuest(const std::string &questName);
    static const Quest *getQuest(const CrcString &fileName);
    static std::string getQuestName(uint32_t questCrc);

    static int getNumberOfQuests();                                               // diagnostic (size of the crc map)

private:
    static void loadQuests(bool reload);
    static void unloadQuests();
};

#endif
