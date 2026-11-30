// CommandParserHistory.cpp -- see CommandParserHistory.h.
#include "CommandParserHistory.h"

CommandParserHistory::CommandParserHistory() : m_index(-1), m_history(new HistoryList_t), m_maxSize(0x32)
{
}

CommandParserHistory::~CommandParserHistory()
{
    delete m_history;
    m_history = nullptr;
}

// the index only advances when an older entry exists
bool CommandParserHistory::back(Unicode::String &result)
{
    if (static_cast<size_t>(m_index + 1) >= m_history->size())
        return false;
    ++m_index;
    result = (*m_history)[static_cast<size_t>(m_index)];
    return true;
}

// the index is lowered first; reaching -1 returns false
bool CommandParserHistory::forward(Unicode::String &result)
{
    if (m_index - 1 < -1)
        return false;
    --m_index;
    if (m_index < 0)
        return false;
    result = (*m_history)[static_cast<size_t>(m_index)];
    return true;
}

void CommandParserHistory::push(const Unicode::String &cmd)
{
    if (!m_history->empty() && m_history->front() == cmd)
    {
        m_index = -1;
        return;
    }
    m_history->push_front(cmd);
    if (m_maxSize < m_history->size())
        m_history->pop_back();
    m_index = -1;
}

bool CommandParserHistory::front(Unicode::String &cmd)
{
    if (m_history->empty())
        return false;
    cmd = (*m_history)[0];
    return true;
}

bool CommandParserHistory::getHistoryCommandByAbbrev(const Unicode::String &abbrev, Unicode::String &cmd) const
{
    const size_t len = abbrev.size();
    for (HistoryList_t::const_iterator it = m_history->begin(); it != m_history->end(); ++it)
    {
        if (it->compare(0, len, abbrev) == 0)
        {
            cmd = *it;
            return true;
        }
    }
    return false;
}
