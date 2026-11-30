// LogObserver.cpp -- see LogObserver.h.
#include "LogObserver.h"

#include "LogMessage.h"

LogObserver::LogObserver() : m_filters(new std::vector<std::string>()) {}

LogObserver::~LogObserver()
{
    delete m_filters;
}

// empty
void LogObserver::flush() {}
void LogObserver::update() {}

void LogObserver::setFilter(std::string const &filter)
{
    m_filters->clear();

    size_t curPos = 0;
    while (curPos < filter.length())
    {
        size_t endPos = filter.find(":", curPos);
        if (endPos == std::string::npos)
            endPos = filter.length() + 1;
        m_filters->push_back(filter.substr(curPos, endPos - curPos));
        curPos = endPos + 1;
    }
}

bool LogObserver::isFiltered(LogMessage const &msg) const
{
    bool filtered = false;

    for (std::vector<std::string>::const_iterator i = m_filters->begin(); i != m_filters->end(); ++i)
    {
        std::string const &filter = *i;
        std::string const *source = nullptr;

        // source specifier: c (channel), d (data), p (process id)
        if (filter[0] == 'c')
            source = &msg.getChannel();
        else if (filter[0] == 'd')
            source = &msg.getText();
        else if (filter[0] == 'p')
            source = &msg.getProcId();
        else
            continue;

        // action: + keep, - drop
        bool action = false;
        if (filter[1] == '+')
            action = false;
        else if (filter[1] == '-')
            action = true;
        else
            continue;

        // optional negation of the comparison
        size_t filterPos = 2;
        bool negateCompare = false;
        if (filter[2] == '!')
        {
            ++filterPos;
            negateCompare = true;
        }

        // '*' or a substring to look for.  The STLport find inlined at returns npos for an EMPTY source before it
        // looks at the needle (cmp eax(begin), edx(end); je), so an empty pattern ("c+") never matches an empty channel / text
        // process id -- unlike std::string::find(""), which returns 0.
        bool match;
        if (filter[filterPos] == '*')
            match = true;
        else
            match = !source->empty() && (source->find(filter.c_str() + filterPos) != std::string::npos);

        if (negateCompare)
            match = !match;

        if (match)
            filtered = action;
    }

    return filtered;
}
