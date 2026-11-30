// QuestTask.h -- one row of a quest's task table (datatables/questtask/<quest>.iff).
//
#ifndef SWG_SHARED_GAME_PACKAGING_QUESTTASK_H
#define SWG_SHARED_GAME_PACKAGING_QUESTTASK_H

#include "StringId.h"

#include <string>
#include <vector>

class DataTable;
class Quest;

class QuestTask
{
public:
    typedef std::vector<int> TaskIdList;

    QuestTask(const Quest &owner, const DataTable &sourceTable, int row);
    ~QuestTask() {}

    bool isRepeatable() const { return m_allowRepeats; }                           // +0x76
    const TaskIdList &getPrerequisiteTasks() const { return m_prerequisiteTasks; } // +0x08
    const TaskIdList &getExclusionTasks() const { return m_exclusionTasks; }       // +0x0C
    const TaskIdList &getTasksOnComplete() const { return m_tasksOnComplete; }     // +0x54
    const TaskIdList &getTasksOnFail() const { return m_tasksOnFail; }             // +0x58
    const Quest &getQuest() const { return m_owner; }
    const StringId &getJournalEntryTitle() const { return m_journalEntryTitle; }
    const StringId &getJournalEntryDescription() const { return m_journalEntryDescription; }
    const std::string &getAttachScript() const { return m_attachScript; }          // +0x10
    int getId() const { return m_id; }
    const std::string &getTarget() const { return m_target; }                      // +0x5C
    const std::string &getParameter() const { return m_parameter; }                // +0x68
    const std::string &getMusicOnActivate() const { return m_musicOnActivate; }    // +0x78
    const StringId &getSystemMessageOnActivate() const { return m_systemMessageOnActivate; }   // +0x84
    bool isVisible() const { return m_visible; }
    bool showSystemMessages() const { return m_showSystemMessages; }               // +0x75

    // comma separated list of ints, each parsed with the CRT atoi (parsing stops at the comma); "" -> empty list
    static TaskIdList parseTaskIdList(const std::string &list);

private:
    QuestTask(const QuestTask &);
    QuestTask &operator=(const QuestTask &);

    const Quest &m_owner;
    int m_id;
    TaskIdList m_prerequisiteTasks;
    TaskIdList m_exclusionTasks;
    std::string m_attachScript;
    StringId m_journalEntryTitle;
    StringId m_journalEntryDescription;
    TaskIdList m_tasksOnComplete;
    TaskIdList m_tasksOnFail;
    std::string m_target;
    std::string m_parameter;
    bool m_visible;
    bool m_showSystemMessages;
    bool m_allowRepeats;
    std::string m_musicOnActivate;
    StringId m_systemMessageOnActivate;
};

#endif
