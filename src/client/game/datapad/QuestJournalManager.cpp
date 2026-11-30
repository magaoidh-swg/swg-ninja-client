// QuestJournalManager.cpp -- see QuestJournalManager.h.
#include "QuestJournalManager.h"

#include "Crc.h"
#include "CrcString.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "DatapadExternals.h"
#include "Quest.h"
#include "QuestManager.h"
#include "QuestTask.h"
#include "StringId.h"
#include "UtilityDiag.h"

#include <algorithm>
#include <map>
#include <set>

namespace
{
    typedef QuestJournalManager::QuestRecord QuestRecord;

    struct Key
    {
        uint32_t questCrc;
        int taskId;
        Key(uint32_t crc, int id) : questCrc(crc), taskId(id) {}
        bool operator<(const Key &rhs) const { return questCrc < rhs.questCrc || (questCrc == rhs.questCrc && taskId < rhs.taskId); }
    };

    struct CounterEntry
    {
        Unicode::String sourceName;
        int counter;
        int counterMax;
    };
    struct TimerEntry
    {
        Unicode::String sourceName;
        int playedTimeTimerEnd;
        float timeLeft;
    };

    const char *const cs_tableName = "datatables/player/quests.iff";
    const float cs_questTimerAlarmTime = 10.0f;                        // update(): 10.0

    DataTable *s_table = 0;
    std::vector<QuestRecord *> s_quests;
    std::vector<QuestRecord *> s_rootQuests;
    std::map<std::string, std::vector<QuestRecord *> > s_groups;
    std::multimap<Key, CounterEntry> s_counters;
    std::multimap<Key, TimerEntry> s_timers;
    bool s_alarmPlaying = false;
    const std::string s_emptyString;

    // the record caches of the sharedGame Quest / QuestTask objects and their name map
    std::map<uint32_t, QuestRecord *> s_questRecords;                  // keyed by the quest id
    std::map<std::pair<uint32_t, int>, QuestRecord *> s_taskRecords;   // keyed by {quest id, task id}
    std::map<std::string, QuestRecord *> s_recordsByName;

    QuestJournalManager::CountersChangedTransceiver s_countersChanged;
    QuestJournalManager::TimersChangedTransceiver s_timersChanged;

    // a cell is a string id; without a leading '@' one is added, then it is localized
    Unicode::String localizedCell(const DataTable &table, int column, int row)
    {
        std::string text = table.getStringValue(column, row);
        if (!text.empty() && text[0] != '@')
            text = "@" + text;
        return StringId(text).localize();
    }

    void freeRecords()
    {
        for (size_t i = 0; i < s_quests.size(); ++i)
            delete s_quests[i];
        s_quests.clear();
        s_rootQuests.clear();
        s_groups.clear();
    }

    void loadTable()
    {
        const int colCategory = s_table->findColumnNumber("CATEGORY");
        const int colDetailed = s_table->findColumnNumber("JOURNAL_ENTRY_DETAILED");
        const int colSummary = s_table->findColumnNumber("JOURNAL_ENTRY_SUMMARY");
        const int colName = s_table->findColumnNumber("NAME");
        const int colParent = s_table->findColumnNumber("PARENT");
        const int colVisible = s_table->findColumnNumber("IS_VISIBLE");
        const int colOrder = s_table->findColumnNumber("VISUAL_ORDER");

        const int numRows = s_table->getNumRows();
        for (int row = 0; row < numRows; ++row)
        {
            QuestRecord *const q = new QuestRecord;
            q->row = static_cast<uint32_t>(row);
            q->category = localizedCell(*s_table, colCategory, row);
            q->detailed = localizedCell(*s_table, colDetailed, row);
            q->summary = localizedCell(*s_table, colSummary, row);
            q->name = s_table->getStringValue(colName, row);
            q->parent = s_table->getStringValue(colParent, row);
            q->visible = s_table->getIntValue(colVisible, row) != 0;
            q->visualOrder = s_table->getIntValue(colOrder, row);
            q->task = 0;
            s_quests.push_back(q);
            if (q->parent.empty())
                s_rootQuests.push_back(q);
        }

        for (int row = 0; row < numRows; ++row)
        {
            QuestRecord *const q = s_quests[static_cast<size_t>(row)];
            if (!q->parent.empty())
                s_groups[QuestJournalManager::getRootQuestName(q->row)].push_back(q);
        }
    }

    bool isActive(uint32_t row) { return DatapadExternals::hooks().questIsActive(row); }
    bool isCompleted(uint32_t row) { return DatapadExternals::hooks().questIsCompleted(row); }

    void freeCachedRecords()
    {
        for (std::map<uint32_t, QuestRecord *>::iterator i = s_questRecords.begin(); i != s_questRecords.end(); ++i)
            delete i->second;
        for (std::map<std::pair<uint32_t, int>, QuestRecord *>::iterator i = s_taskRecords.begin(); i != s_taskRecords.end(); ++i)
            delete i->second;
        s_questRecords.clear();
        s_taskRecords.clear();
        s_recordsByName.clear();
    }

    // the selection pass shared: the qualifying root records were flagged (an active one got 1000000 added to its visualOrder); an exchange selection
    // sort on ascending visualOrder, and the 1000000 of an active one is taken back once its position is final
    void sortFlaggedRecords(std::vector<QuestRecord *> &list)
    {
        const size_t n = list.size();
        for (size_t i = 0; i < n; ++i)
        {
            for (size_t j = i + 1; j < n; ++j)
            {
                if (list[j]->visualOrder < list[i]->visualOrder)
                    std::swap(list[i], list[j]);
            }
            if (isActive(list[i]->row))
                list[i]->visualOrder -= 1000000;
        }
    }

    void stopAlarm()
    {
        DatapadExternals::hooks().stopQuestAlarmSound();
        s_alarmPlaying = false;
    }
}

void QuestJournalManager::install()
{
    s_counters.clear();
    s_timers.clear();
    if (s_table)
    {
        UtilityDiag::warning("QuestJournalManager installed twice");
        return;
    }
    s_table = DataTableManager::getTable(cs_tableName, true);
    if (s_table)
        loadTable();
}

void QuestJournalManager::remove()
{
    freeRecords();
    freeCachedRecords();          // the Quest and task record caches
    s_counters.clear();
    s_timers.clear();
    s_table = 0;
}

bool QuestJournalManager::isInstalled()
{
    return s_table != 0;
}

void QuestJournalManager::setCounter(const std::string &questName, int taskId, const Unicode::String &sourceName, int counter, int counterMax)
{
    const Key key(Crc::calculate(questName.c_str()), taskId);
    typedef std::multimap<Key, CounterEntry>::iterator Iter;
    std::pair<Iter, Iter> range = s_counters.equal_range(key);
    bool found = false;
    for (Iter i = range.first; i != range.second && !found; ++i)
    {
        if (i->second.sourceName == sourceName)
        {
            i->second.counter = counter;
            i->second.counterMax = counterMax;
            found = true;
        }
    }
    if (!found)
    {
        CounterEntry e;
        e.sourceName = sourceName;
        e.counter = counter;
        e.counterMax = counterMax;
        s_counters.insert(std::make_pair(key, e));
    }
    s_countersChanged.emitMessage(true);
}

std::vector<QuestJournalManager::CounterData> QuestJournalManager::getCounters(uint32_t questCrc, int taskId)
{
    std::vector<CounterData> result;
    typedef std::multimap<Key, CounterEntry>::const_iterator Iter;
    std::pair<Iter, Iter> range = s_counters.equal_range(Key(questCrc, taskId));
    for (Iter i = range.first; i != range.second; ++i)
        result.push_back(CounterData(i->second.sourceName, i->second.counter, i->second.counterMax));
    return result;
}

void QuestJournalManager::setTimer(const std::string &questName, int taskId, const Unicode::String &sourceName, int playedTimeTimerEnd)
{
    const Key key(Crc::calculate(questName.c_str()), taskId);
    if (!DatapadExternals::hooks().questPlayerAvailable())
        return;

    int timeLeft = playedTimeTimerEnd - DatapadExternals::hooks().questPlayedTime();
    if (timeLeft < 1)
        timeLeft = 0;
    const float timeLeftF = static_cast<float>(timeLeft);

    typedef std::multimap<Key, TimerEntry>::iterator Iter;
    std::pair<Iter, Iter> range = s_timers.equal_range(key);
    bool found = false;
    for (Iter i = range.first; i != range.second && !found; ++i)
    {
        if (i->second.sourceName == sourceName)
        {
            i->second.playedTimeTimerEnd = playedTimeTimerEnd;
            i->second.timeLeft = timeLeftF;
            found = true;
        }
    }
    if (!found)
    {
        TimerEntry e;
        e.sourceName = sourceName;
        e.playedTimeTimerEnd = playedTimeTimerEnd;
        e.timeLeft = timeLeftF;
        s_timers.insert(std::make_pair(key, e));
    }
    s_timersChanged.emitMessage(true);
}

std::vector<QuestJournalManager::TimerData> QuestJournalManager::getTimers(uint32_t questCrc, int taskId)
{
    std::vector<TimerData> result;
    typedef std::multimap<Key, TimerEntry>::const_iterator Iter;
    std::pair<Iter, Iter> range = s_timers.equal_range(Key(questCrc, taskId));
    for (Iter i = range.first; i != range.second; ++i)
        result.push_back(TimerData(i->second.sourceName, i->second.playedTimeTimerEnd, i->second.timeLeft));
    return result;
}

void QuestJournalManager::clearTimerData()
{
    s_timers.clear();
    stopAlarm();
}

void QuestJournalManager::update(float)
{
    if (!DatapadExternals::hooks().questPlayerAvailable())
    {
        stopAlarm();
        return;
    }

    bool alarmShouldPlay = false;
    std::vector<std::multimap<Key, TimerEntry>::iterator> toErase;
    for (std::multimap<Key, TimerEntry>::iterator i = s_timers.begin(); i != s_timers.end(); ++i)
    {
        TimerEntry &td = i->second;
        td.timeLeft = static_cast<float>(td.playedTimeTimerEnd - DatapadExternals::hooks().questPlayedTime());
        const bool active = DatapadExternals::hooks().questHasActiveTask(i->first.questCrc, i->first.taskId);
        bool erase = false;
        if (!active)
            erase = true;
        else if (td.timeLeft > 0.0f && td.timeLeft <= cs_questTimerAlarmTime)
            alarmShouldPlay = true;
        if (td.timeLeft <= 0.0f || erase)
            toErase.push_back(i);
    }
    for (size_t k = 0; k < toErase.size(); ++k)
        s_timers.erase(toErase[k]);

    if (alarmShouldPlay)
    {
        if (s_alarmPlaying)
            return;
        Unicode::String message;
        message = StringId("shared", "quest_10_seconds_left").localize();
        DatapadExternals::hooks().sendFakeSystemMessage(message);
        DatapadExternals::hooks().startQuestAlarmSound();
        s_alarmPlaying = true;
        return;
    }
    stopAlarm();
}

const std::vector<QuestJournalManager::QuestRecord *> &QuestJournalManager::getQuests() { return s_quests; }
const std::vector<QuestJournalManager::QuestRecord *> &QuestJournalManager::getRootQuests() { return s_rootQuests; }

const std::string &QuestJournalManager::getRootQuestName(uint32_t row)
{
    const QuestRecord *q = s_quests[row];
    while (!q->parent.empty())
    {
        const int index = s_table->searchColumnString(s_table->findColumnNumber("NAME"), q->parent);
        if (index < 0)
        {
            UtilityDiag::warning("QuestJournalManager: quest '%s' has invalid parent '%s'", q->name.c_str(), q->parent.c_str());
            return s_emptyString;
        }
        q = s_quests[static_cast<size_t>(index)];
    }
    return q->name;
}

const std::vector<QuestJournalManager::QuestRecord *> *QuestJournalManager::getGroup(const std::string &rootName)
{
    const std::map<std::string, std::vector<QuestRecord *> >::const_iterator i = s_groups.find(rootName);
    return i == s_groups.end() ? 0 : &i->second;
}

bool QuestJournalManager::hasActiveQuestInGroup(const std::string &rootName)
{
    const std::vector<QuestRecord *> *const group = getGroup(rootName);
    if (!group)
        return false;
    for (size_t i = 0; i < group->size(); ++i)
        if ((*group)[i]->visible && isActive((*group)[i]->row))
            return true;
    return false;
}

std::vector<QuestJournalManager::QuestRecord *> QuestJournalManager::getGroupQuests(const std::string &rootName, bool excludeCompleted)
{
    std::vector<QuestRecord *> list;
    const std::vector<QuestRecord *> *const group = getGroup(rootName);
    if (group)
    {
        for (size_t i = 0; i < group->size(); ++i)
        {
            QuestRecord *const q = (*group)[i];
            if (q->visible && (isActive(q->row) || (!excludeCompleted && isCompleted(q->row))))
            {
                if (!isActive(q->row))
                {
                    q->active = false;
                }
                else
                {
                    q->active = true;
                    q->visualOrder += 1000000;
                }
                list.push_back(q);
            }
        }

        sortFlaggedRecords(list);
    }

    // the second half: the task records of the sharedGame Quest of that name (the tasks the player has completed or is on)
    const Quest *const quest = QuestManager::getQuest(rootName);
    if (quest)
    {
        const uint32_t questId = quest->getId();
        if (DatapadExternals::hooks().questIsInProgress(questId))
        {
            const int numberOfTasks = quest->getNumberOfTasks();
            for (int taskId = 0; taskId < numberOfTasks; ++taskId)
            {
                const QuestTask *const task = quest->getTask(taskId);
                bool add = false;
                if (!excludeCompleted)
                    add = DatapadExternals::hooks().questTaskIsComplete(questId, taskId);
                if (!add)
                    add = DatapadExternals::hooks().questHasActiveTask(questId, taskId);
                if (add && task)
                    list.push_back(getTaskRecord(*task));
            }
        }
    }
    return list;
}

std::vector<Unicode::String> QuestJournalManager::getCategories(bool excludeCompleted)
{
    std::set<Unicode::String> categories;
    for (size_t i = 0; i < s_rootQuests.size(); ++i)
    {
        const QuestRecord *const q = s_rootQuests[i];
        if (q->visible && (isActive(q->row) || hasActiveQuestInGroup(q->name) || (!excludeCompleted && isCompleted(q->row))))
            categories.insert(q->category);                                       // +0x34
    }

    std::vector<const Quest *> quests;
    DatapadExternals::hooks().getPlayerQuests(excludeCompleted, quests);          // all quests, or only the ones in progress
    for (size_t i = 0; i < quests.size(); ++i)
        categories.insert(quests[i]->getCategory().localize());

    return std::vector<Unicode::String>(categories.begin(), categories.end());
}

std::vector<QuestJournalManager::QuestRecord *> QuestJournalManager::getQuestsOfCategory(const Unicode::String &category, bool excludeCompleted)
{
    std::vector<QuestRecord *> list;
    for (size_t i = 0; i < s_rootQuests.size(); ++i)
    {
        QuestRecord *const q = s_rootQuests[i];
        if (q->visible && q->category == category && (isActive(q->row) || hasActiveQuestInGroup(q->name) || (!excludeCompleted && isCompleted(q->row))))
        {
            if (!isActive(q->row))
            {
                q->active = false;
            }
            else
            {
                q->active = true;
                q->visualOrder += 1000000;
            }
            list.push_back(q);
        }
    }
    sortFlaggedRecords(list);

    std::vector<const Quest *> quests;
    DatapadExternals::hooks().getPlayerQuests(excludeCompleted, quests);
    for (size_t i = 0; i < quests.size(); ++i)
    {
        if (quests[i]->getCategory().localize() == category)
            list.push_back(getQuestRecord(*quests[i]));
    }
    return list;
}

Unicode::String QuestJournalManager::getQuestDescription(const std::string &questName)
{
    if (s_table)
    {
        const int row = s_table->searchColumnString(s_table->findColumnNumber("NAME"), questName);
        if (row >= 0)
            return localizedCell(*s_table, s_table->findColumnNumber("JOURNAL_ENTRY_DETAILED"), row);
    }
    const std::map<std::string, QuestRecord *>::const_iterator i = s_recordsByName.find(questName);
    if (i == s_recordsByName.end())
        return Unicode::String();
    return i->second->detailed;                                                   // +0x28
}

QuestJournalManager::QuestRecord *QuestJournalManager::getQuestRecord(const Quest &quest)
{
    QuestRecord *record = 0;
    const uint32_t questId = quest.getId();
    const std::map<uint32_t, QuestRecord *>::const_iterator found = s_questRecords.find(questId);
    if (found == s_questRecords.end())
    {
        record = new QuestRecord;
        record->row = questId;
        record->name = quest.getName().getString();                               // CrcString slot +4
        record->summary = quest.getJournalEntryTitle().localize();
        record->detailed = quest.getJournalEntryDescription().localize();
        record->category = quest.getCategory().localize();
        record->visible = true;
        record->visualOrder = 0;
        record->task = -1;                                                        // +0x4c = 0xffffffff
        s_questRecords.insert(std::make_pair(questId, record));
        s_recordsByName.insert(std::make_pair(record->name, record));
    }
    else
    {
        record = found->second;
    }
    record->active = DatapadExternals::hooks().questIsInProgress(questId);
    return record;
}

QuestJournalManager::QuestRecord *QuestJournalManager::getTaskRecord(const QuestTask &task)
{
    QuestRecord *record = 0;
    const Quest &quest = task.getQuest();
    const uint32_t questId = quest.getId();
    const int taskId = task.getId();
    const std::pair<uint32_t, int> key(questId, taskId);
    const std::map<std::pair<uint32_t, int>, QuestRecord *>::const_iterator found = s_taskRecords.find(key);
    if (found == s_taskRecords.end())
    {
        record = new QuestRecord;
        record->row = static_cast<uint32_t>(taskId);
        record->name = quest.getName().getString();
        record->name += ':';
        record->name += static_cast<char>(taskId + '0');                          // one character: the task id as a digit (an id above 9 gives the following ASCII characters)
        record->summary = task.getJournalEntryTitle().localize();
        record->detailed = task.getJournalEntryDescription().localize();
        record->visible = task.isVisible();
        record->visualOrder = 0;
        record->category = quest.getCategory().localize();
        record->task = taskId;
        s_taskRecords.insert(std::make_pair(key, record));
        s_recordsByName.insert(std::make_pair(record->name, record));
    }
    else
    {
        record = found->second;
    }
    record->active = DatapadExternals::hooks().questHasActiveTask(questId, taskId);   // Game::getPlayerObject, questId, taskId
    return record;
}

size_t QuestJournalManager::getCachedQuestRecordCount() { return s_questRecords.size(); }
size_t QuestJournalManager::getCachedTaskRecordCount() { return s_taskRecords.size(); }

QuestJournalManager::CountersChangedTransceiver &QuestJournalManager::getCountersChangedTransceiver() { return s_countersChanged; }
QuestJournalManager::TimersChangedTransceiver &QuestJournalManager::getTimersChangedTransceiver() { return s_timersChanged; }
bool QuestJournalManager::isAlarmPlaying() { return s_alarmPlaying; }
