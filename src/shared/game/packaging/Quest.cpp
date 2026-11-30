// Quest.cpp -- see Quest.h.
#include "Quest.h"

#include "CrcString.h"
#include "DataTable.h"
#include "IffSource.h"

namespace
{
    const std::string s_summaryTablePrefix("datatables/questlist/");
    const std::string s_taskTablePrefix("datatables/questtask/");
    const char *const s_iffExtension = ".iff";
}

void Quest::parseQuestCrcList(const std::string &list, std::vector<uint32_t> &out)
{
    size_t pos = 0;
    if (!list.empty())
    {
        size_t comma = list.find(',');
        while (comma != std::string::npos)
        {
            // length = comma - pos - 1 (the original drops the last character of every segment that is followed by a comma); a negative length would
            // make the original loop ~2^32 times, it is treated as empty here
            const long length = static_cast<long>(comma) - static_cast<long>(pos) - 1;
            out.push_back(CrcString::rawCrc(reinterpret_cast<const unsigned char *>(list.data()) + pos, length > 0 ? static_cast<int>(length) : 0));
            pos = comma + 1;
            if (list.size() <= pos)
                break;
            comma = list.find(',', pos);
        }
    }
    if (pos < list.size())
        out.push_back(CrcString::rawCrc(list.c_str() + pos));
}

Quest::Quest(const CrcString &name)
    : m_name(name), m_journalEntryTitle(), m_journalEntryDescription(), m_prerequisiteQuests(), m_exclusionQuests(), m_tasks(), m_allowRepeats(false),
      m_category(), m_completeQuestWhenTasksComplete(false)
{
    Iff summaryIff;
    if (!IffSource::open(s_summaryTablePrefix + m_name.getString() + s_iffExtension, summaryIff, true))
        return;

    DataTable summary;
    summary.load(summaryIff);
    m_journalEntryTitle = StringId(summary.getStringValue("JOURNAL_ENTRY_TITLE", 0));
    m_journalEntryDescription = StringId(summary.getStringValue("JOURNAL_ENTRY_DESCRIPTION", 0));
    parseQuestCrcList(summary.getStringValue("PREREQUISITE_QUESTS", 0), m_prerequisiteQuests);
    parseQuestCrcList(summary.getStringValue("EXCLUSION_QUESTS", 0), m_exclusionQuests);
    m_allowRepeats = summary.getIntValue("ALLOW_REPEATS", 0) != 0;
    m_category = StringId(summary.getStringValue("CATEGORY", 0));
    if (summary.doesColumnExist("COMPLETE_WHEN_TASKS_COMPLETE"))
        m_completeQuestWhenTasksComplete = summary.getIntValue("COMPLETE_WHEN_TASKS_COMPLETE", 0) != 0;

    Iff taskIff;
    IffSource::open(s_taskTablePrefix + m_name.getString() + s_iffExtension, taskIff, false);        // Iff(name, optional = false)
    DataTable tasks;
    tasks.load(taskIff);
    const int rowCount = tasks.getNumRows();
    for (int row = 0; row < rowCount; ++row)
        m_tasks.push_back(new QuestTask(*this, tasks, row));
}

Quest::~Quest()
{
    for (size_t i = 0; i < m_tasks.size(); ++i)
        delete m_tasks[i];
}

const QuestTask *Quest::getTask(int taskId) const
{
    if (taskId >= 0 && taskId < getNumberOfTasks())
        return m_tasks[static_cast<size_t>(taskId)];
    return nullptr;
}
