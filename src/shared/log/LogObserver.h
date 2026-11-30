// LogObserver.h -- sharedLog LogObserver: abstract sink for LogManager messages, with the "c+!foo:d-*" filter language.
#ifndef SWG_LOG_LOGOBSERVER_H
#define SWG_LOG_LOGOBSERVER_H

#include <string>
#include <vector>

class LogMessage;

class LogObserver
{
public:
    LogObserver();
    virtual ~LogObserver();

    virtual void log(LogMessage const &msg) = 0;         // vtable [1]
    virtual void flush();
    virtual void update();

    void setFilter(std::string const &filter);
    bool isFiltered(LogMessage const &msg) const;

    // reconstruction-only: the parsed filter rules (the vector at +4 in the original)
    std::vector<std::string> const &getFilters() const { return *m_filters; }

private:
    LogObserver(LogObserver const &);
    LogObserver &operator=(LogObserver const &);

    std::vector<std::string> *m_filters;                 // +0x04
};

#endif
