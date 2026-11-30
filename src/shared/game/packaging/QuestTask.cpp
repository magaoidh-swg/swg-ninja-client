// QuestTask.cpp -- see QuestTask.h.
#include "QuestTask.h"

#include "DataTable.h"
#include "Quest.h"

namespace
{
    // The statically linked CRT atoi, "C" locale: skip isspace (9..13, 32), one optional sign, then digits with
    // 32-bit wrap-around accumulation; the sign is applied last.
    int crtAtoi(const char *s)
    {
        while (*s == ' ' || (*s >= 9 && *s <= 13))
            ++s;
        const unsigned char sign = static_cast<unsigned char>(*s);
        if (sign == '-' || sign == '+')
            ++s;
        unsigned int total = 0;
        while (*s >= '0' && *s <= '9')
        {
            total = total * 10u + static_cast<unsigned int>(*s - '0');
            ++s;
        }
        return sign == '-' ? static_cast<int>(0u - total) : static_cast<int>(total);
    }
}

QuestTask::TaskIdList QuestTask::parseTaskIdList(const std::string &list)
{
    TaskIdList result;
    size_t pos = 0;
    if (!list.empty())
    {
        // every segment up to a comma is parsed with atoi on the text starting at the segment (atoi stops at the comma)
        size_t comma = list.find(',');
        while (comma != std::string::npos)
        {
            result.push_back(crtAtoi(list.c_str() + pos));
            pos = comma + 1;
            if (list.size() <= pos)
                break;
            comma = list.find(',', pos);
        }
    }
    if (pos < list.size())
        result.push_back(crtAtoi(list.c_str() + pos));
    return result;
}

QuestTask::QuestTask(const Quest &owner, const DataTable &table, int row)
    : m_owner(owner), m_id(row), m_prerequisiteTasks(), m_exclusionTasks(), m_attachScript(), m_journalEntryTitle(), m_journalEntryDescription(),
      m_tasksOnComplete(), m_tasksOnFail(), m_target(), m_parameter(), m_visible(false), m_showSystemMessages(false), m_allowRepeats(false),
      m_musicOnActivate(), m_systemMessageOnActivate()
{
    m_prerequisiteTasks = parseTaskIdList(table.getStringValue("PREREQUISITE_TASKS", row));
    m_exclusionTasks = parseTaskIdList(table.getStringValue("EXCLUSION_TASKS", row));
    m_attachScript = table.getStringValue("ATTACH_SCRIPT", row);
    m_journalEntryTitle = StringId(table.getStringValue("JOURNAL_ENTRY_TITLE", row));
    m_journalEntryDescription = StringId(table.getStringValue("JOURNAL_ENTRY_DESCRIPTION", row));
    m_tasksOnComplete = parseTaskIdList(table.getStringValue("TASKS_ON_COMPLETE", row));
    m_tasksOnFail = parseTaskIdList(table.getStringValue("TASKS_ON_FAIL", row));
    m_target = table.getStringValue("TARGET", row);
    m_parameter = table.getStringValue("PARAMETER", row);
    m_visible = table.getIntValue("IS_VISIBLE", row) != 0;
    m_showSystemMessages = table.getIntValue("SHOW_SYSTEM_MESSAGES", row) != 0;
    m_allowRepeats = table.getIntValue("ALLOW_REPEATS", row) != 0;
    if (table.doesColumnExist("MUSIC_ON_ACTIVATE"))
        m_musicOnActivate = table.getStringValue("MUSIC_ON_ACTIVATE", row);
    if (table.doesColumnExist("SYSTEM_MESSAGE_ON_ACTIVATE"))
        m_systemMessageOnActivate = StringId(table.getStringValue("SYSTEM_MESSAGE_ON_ACTIVATE", row));
}
