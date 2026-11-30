// CommandParserHistory.h -- bounded most-recent-first history of entered command lines (sharedCommandParser).
//
#ifndef SWG_SHARED_COMMANDPARSER_COMMANDPARSERHISTORY_H
#define SWG_SHARED_COMMANDPARSER_COMMANDPARSERHISTORY_H

#include "Unicode.h"

#include <cstddef>
#include <deque>

class CommandParserHistory
{
public:
    typedef std::deque<Unicode::String> HistoryList_t;

    CommandParserHistory();
    ~CommandParserHistory();

    // Moves one entry back in time (towards older commands); false when there is no older entry.
    bool back(Unicode::String &result);
    // Moves one entry forward (towards newer commands); stepping off the newest entry resets the index to -1 and returns false.
    bool forward(Unicode::String &result);

    size_t getMaxSize() const { return m_maxSize; }
    void   setMaxSize(size_t newSize) { m_maxSize = newSize; }
    void   resetIndex() { m_index = -1; }

    // Pushes at the front; an entry identical to the newest one is not stored (only the index is reset).
    void push(const Unicode::String &cmd);
    bool front(Unicode::String &cmd);
    const HistoryList_t &getHistoryList() const { return *m_history; }
    // First entry (newest first) that starts with `abbrev` (case-sensitive).
    bool getHistoryCommandByAbbrev(const Unicode::String &abbrev, Unicode::String &cmd) const;

private:
    CommandParserHistory(const CommandParserHistory &);
    CommandParserHistory &operator=(const CommandParserHistory &);

    int            m_index;      // +0
    HistoryList_t *m_history;    // +4
    size_t         m_maxSize;    // +8
};

#endif
