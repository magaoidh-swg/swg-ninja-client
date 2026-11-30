// Quest.h -- data of one quest: journal texts, prerequisite/exclusion quest crcs, repeat flag, category and its task list.
//
#ifndef SWG_SHARED_GAME_PACKAGING_QUEST_H
#define SWG_SHARED_GAME_PACKAGING_QUEST_H

#include "CrcStrings.h"
#include "QuestTask.h"
#include "StringId.h"

#include <cstdint>
#include <vector>

class Quest
{
public:
    explicit Quest(const CrcString &name);
    ~Quest();

    bool isRepeatable() const { return m_allowRepeats; }                           // +0x54
    const std::vector<uint32_t> &getPrerequisiteQuests() const { return m_prerequisiteQuests; }       // +0x48
    const std::vector<uint32_t> &getExclusionQuests() const { return m_exclusionQuests; }             // +0x4C
    int getNumberOfTasks() const { return static_cast<int>(m_tasks.size()); }
    const QuestTask *getTask(int taskId) const;
    const CrcString &getName() const { return m_name; }
    const StringId &getJournalEntryTitle() const { return m_journalEntryTitle; }
    const StringId &getJournalEntryDescription() const { return m_journalEntryDescription; }
    uint32_t getId() const { return m_name.getCrc(); }
    const StringId &getCategory() const { return m_category; }
    bool getCompleteQuestWhenTasksComplete() const { return m_completeQuestWhenTasksComplete; }   // +0x74

    // "a,b,c" -> crcs. Each segment that is followed by a comma is hashed with rawCrc(bytes, length) where length = (comma index - segment
    // start - 1), i.e. WITHOUT the last character of the segment (an off-by-one of the original); the final segment is hashed in full (rawCrc of the
    // remaining NUL terminated text). A trailing comma adds nothing after the last (shortened) segment.
    static void parseQuestCrcList(const std::string &list, std::vector<uint32_t> &out);

private:
    Quest(const Quest &);
    Quest &operator=(const Quest &);

    PersistentCrcString m_name;
    StringId m_journalEntryTitle;
    StringId m_journalEntryDescription;
    std::vector<uint32_t> m_prerequisiteQuests;
    std::vector<uint32_t> m_exclusionQuests;
    std::vector<QuestTask *> m_tasks;
    bool m_allowRepeats;
    StringId m_category;
    bool m_completeQuestWhenTasksComplete;
};

#endif
