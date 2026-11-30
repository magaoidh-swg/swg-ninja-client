// QuestJournalManager.h -- the client's quest journal: the quest table (datatables/player/quests.iff), the quest counters and timers the server sends.
//
#ifndef SWG_CLIENT_GAME_DATAPAD_QUESTJOURNALMANAGER_H
#define SWG_CLIENT_GAME_DATAPAD_QUESTJOURNALMANAGER_H

#include "Transceiver.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class Quest;
class QuestTask;

class QuestJournalManager
{
public:
    struct Messages
    {
        struct CountersChanged
        {
            typedef bool Payload;
        };
        struct TimersChanged
        {
            typedef bool Payload;
        };
    };

    struct QuestRecord
    {
        uint32_t row;
        std::string name;
        std::string parent;
        Unicode::String summary;
        Unicode::String detailed;
        Unicode::String category;
        bool visible;
        int visualOrder;
        bool active;
        int task;
        QuestRecord() : row(0), name(), parent(), summary(), detailed(), category(), visible(false), visualOrder(0), active(false), task(0) {}
    };

    struct CounterData
    {
        Unicode::String sourceName;
        int counter;
        int counterMax;
        CounterData(const Unicode::String &source, int c, int cMax) : sourceName(source), counter(c), counterMax(cMax) {}
    };

    struct TimerData
    {
        Unicode::String sourceName;
        int playedTimeTimerEnd;
        float timeLeft;
        TimerData(const Unicode::String &source, int t, float left) : sourceName(source), playedTimeTimerEnd(t), timeLeft(left) {}
    };

    typedef MessageDispatch::Transceiver<const Messages::CountersChanged::Payload &, Messages::CountersChanged> CountersChangedTransceiver;
    typedef MessageDispatch::Transceiver<const Messages::TimersChanged::Payload &, Messages::TimersChanged> TimersChangedTransceiver;

    static void install();
    static void remove();
    static bool isInstalled();

    static void setCounter(const std::string &questName, int taskId, const Unicode::String &sourceName, int counter, int counterMax);
    static std::vector<CounterData> getCounters(uint32_t questCrc, int taskId);
    static void setTimer(const std::string &questName, int taskId, const Unicode::String &sourceName, int playedTimeTimerEnd);
    static std::vector<TimerData> getTimers(uint32_t questCrc, int taskId);
    static void clearTimerData();
    static void update(float deltaTime);

    static const std::vector<QuestRecord *> &getQuests();
    static const std::vector<QuestRecord *> &getRootQuests();
    static const std::string &getRootQuestName(uint32_t row);
    static const std::vector<QuestRecord *> *getGroup(const std::string &rootName);                          // lookup
    static bool hasActiveQuestInGroup(const std::string &rootName);
    static std::vector<QuestRecord *> getGroupQuests(const std::string &rootName, bool excludeCompleted);   // the table quests of the group, then the task records

    // the queries over the sharedGame Quest / QuestTask objects
    static std::vector<Unicode::String> getCategories(bool excludeCompleted);
    static std::vector<QuestRecord *> getQuestsOfCategory(const Unicode::String &category, bool excludeCompleted);
    static Unicode::String getQuestDescription(const std::string &questName);
    static QuestRecord *getQuestRecord(const Quest &quest);
    static QuestRecord *getTaskRecord(const QuestTask &task);
    static size_t getCachedQuestRecordCount();
    static size_t getCachedTaskRecordCount();

    static CountersChangedTransceiver &getCountersChangedTransceiver();
    static TimersChangedTransceiver &getTimersChangedTransceiver();
    static bool isAlarmPlaying();
};

#endif
