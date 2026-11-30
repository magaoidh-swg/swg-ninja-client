// LogManager.h -- sharedLog LogManager: static dispatcher that formats log lines and hands them to the registered observers.
#ifndef SWG_LOG_LOGMANAGER_H
#define SWG_LOG_LOGMANAGER_H

#include "Unicode.h"

#include <ctime>
#include <string>

class LogMessage;
class LogObserver;

typedef LogObserver *(*LogObserverCreateFunc)(std::string const &);

class LogManager
{
public:
    static void install(std::string const &procId, bool flushOnWrite = true);
    static void update();
    static void setProcessIdentifier(std::string const &procId);

    // note: setArgs() and log() always come as a pair, and must do so to avoid deadlocks
    static void setArgs(std::string const &channel, Unicode::String const &unicodeAttach);
    static void setArgs(std::string const &channel);
    static void log(char const *format, ...);

    static void observeLogMessage(LogMessage const &message);
    static void addObserver(LogObserver *observer);                             // the manager takes ownership
    static void removeObserver(LogObserver const *observer);
    static void registerObserverType(std::string const &typeName, LogObserverCreateFunc factory);
    static bool setupObserver(std::string const &description);
    static bool getFlushOnWrite();

    // reconstruction-only
    static bool isInstalled();
    static int  getNumberOfObservers();
    static void remove();                                                       // LogManagerNamespace::remove (run by the exit chain)
    static void setTimeSource(time_t (*now)());                                 // replaces time(NULL) (tests); nullptr -> the real clock
};

#endif
