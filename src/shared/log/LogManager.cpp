// LogManager.cpp -- the process-wide log dispatcher; the data layout is in LogManager.h.
#include "LogManager.h"

#include "ConfigSharedLog.h"
#include "DiagnosticsConfig.h"
#include "ExitChain.h"
#include "LogMessage.h"
#include "LogObserver.h"
#include "Report.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <list>
#include <map>
#include <mutex>
#include <string>

namespace
{
    // points at one of these (0x54 bytes in the original)
    struct ManagerState
    {
        std::recursive_mutex lock;                                  // +0x00
        std::list<LogObserver *> observers;                         // +0x18 (owned)
        std::map<std::string, LogObserverCreateFunc> factories;     // +0x1c
        std::string channel;                                        // +0x28
        Unicode::String unicodeAttach;                              // +0x34
        std::string processIdentifier;                              // +0x40
        bool flushOnWrite = true;                                   // +0x4c
        int depth = 0;                                              // +0x50: setArgs / log nesting of the thread holding the lock
    };

    enum { kLineCapacity = 0x4000 };

    ManagerState *g_state = nullptr;
    char g_line[kLineCapacity];
    std::time_t (*g_clock)() = nullptr;

    // GMT time as the decimal number yyyymmddhhmmss (the __allmul chain)
    std::uint64_t packedTimestamp()
    {
        const std::time_t now = g_clock != nullptr ? g_clock() : std::time(nullptr);
        std::tm parts{};
        gmtime_s(&parts, &now);
        const int fields[] = { parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min, parts.tm_sec };
        std::uint64_t packed = static_cast<std::uint64_t>(parts.tm_year + 1900);
        for (const int field : fields)
            packed = packed * 100 + static_cast<std::uint64_t>(static_cast<unsigned>(field));
        return packed;
    }

    // the StderrLogger hooks of the original are empty functions in this build
    void stderrLoggerHook()
    {
    }

    // logTarget values look like "type:spec{filter}"; only those of the given type are set up
    void setupIfType(const char *target, const char *typePrefix)
    {
        if (target != nullptr && std::strncmp(target, typePrefix, std::strlen(typePrefix)) == 0)
            LogManager::setupObserver(std::string(target));
    }
}

void LogManager::install(std::string const &processName, bool flushEachLine)
{
    g_state = new ManagerState;
    g_state->processIdentifier = processName;
    g_state->flushOnWrite = flushEachLine;
    ExitChain::add(&LogManager::remove, "LogManagerNamespace::remove", 0, false);
    if (ConfigSharedLog::getLogStderr())
        stderrLoggerHook();
}

// every observer gets its update
void LogManager::update()
{
    if (g_state == nullptr)
        return;
    if (ConfigSharedLog::getLogStderr())
        stderrLoggerHook();
    for (LogObserver *observer : g_state->observers)
        observer->update();
}

// ExitChain: the observers are owned and deleted front to back, then the state
void LogManager::remove()
{
    if (g_state == nullptr)
        return;
    std::list<LogObserver *> &observers = g_state->observers;
    while (!observers.empty())
    {
        delete observers.front();
        observers.pop_front();
    }
    if (ConfigSharedLog::getLogStderr())
        stderrLoggerHook();
    delete g_state;
    g_state = nullptr;
}

void LogManager::setProcessIdentifier(std::string const &processName)
{
    g_state->processIdentifier = processName;
}

// takes the lock (released by log); the arguments are only taken when nothing is being logged yet, and unlike the
// one-argument form this one does not count a nested call
void LogManager::setArgs(std::string const &channelName, Unicode::String const &attachment)
{
    if (g_state == nullptr)
        return;
    g_state->lock.lock();
    if (g_state->depth != 0)
        return;
    g_state->depth = 1;
    g_state->channel = channelName;
    g_state->unicodeAttach = attachment;
}

// takes the lock (released by log) and counts the call; the outermost call sets the channel and clears the attachment
void LogManager::setArgs(std::string const &channelName)
{
    if (g_state == nullptr)
        return;
    g_state->lock.lock();
    if (++g_state->depth != 1)
        return;
    g_state->channel = channelName;
    g_state->unicodeAttach.clear();
}

// formats and dispatches only for the outermost setArgs and only when someone observes; always undoes its setArgs
void LogManager::log(char const *pattern, ...)
{
    if (g_state == nullptr)
        return;

    if (!g_state->observers.empty() && g_state->depth == 1)
    {
        g_state->depth = 2;

        va_list arguments;
        va_start(arguments, pattern);
        _vsnprintf(g_line, kLineCapacity, pattern, arguments);
        va_end(arguments);
        g_line[kLineCapacity - 1] = '\0';
        if (std::strlen(g_line) == kLineCapacity - 1)
            g_line[kLineCapacity - 2] = '+';   // marks a truncated line

        const LogMessage message(packedTimestamp(), g_state->processIdentifier, g_state->channel, std::string(g_line), g_state->unicodeAttach);
        observeLogMessage(message);
        --g_state->depth;
    }

    --g_state->depth;
    g_state->lock.unlock();
}

// each observer that does not filter the message logs it
void LogManager::observeLogMessage(LogMessage const &message)
{
    for (LogObserver *observer : g_state->observers)
        if (!observer->isFiltered(message))
            observer->log(message);
}

void LogManager::addObserver(LogObserver *added)   // appended; ownership passes to the manager
{
    g_state->observers.push_back(added);
}

// the first matching entry is deleted and unlinked
void LogManager::removeObserver(LogObserver const *removed)
{
    std::list<LogObserver *> &observers = g_state->observers;
    const std::list<LogObserver *>::iterator found = std::find(observers.begin(), observers.end(), removed);
    if (found == observers.end())
        return;
    delete *found;
    observers.erase(found);
}

// remembers the factory, then sets up every configured target of that type: first the logTarget values ConfigSharedLog
// collected, then the keys logTarget0 .. logTarget19 of [SharedLog] (each with all of its values)
void LogManager::registerObserverType(std::string const &typeName, LogObserverCreateFunc factory)
{
    g_state->factories[typeName] = factory;

    char typePrefix[256];
    std::snprintf(typePrefix, sizeof(typePrefix), "%s:", typeName.c_str());

    const int collected = ConfigSharedLog::getNumberOfLogTargets();
    for (int which = 0; which < collected; ++which)
        setupIfType(ConfigSharedLog::getLogTarget(which), typePrefix);

    for (int number = 0; number < 20; ++number)
    {
        char key[16];
        std::snprintf(key, sizeof(key), "logTarget%d", number);
        std::string value;
        for (int index = 0; DiagnosticsConfig::getKeyString(ConfigSharedLog::getConfigFile(), "SharedLog", key, index, value); ++index)
            setupIfType(value.c_str(), typePrefix);
    }
}

// "type:spec" or "type:spec{filter}" (a trailing '}' is dropped from the filter)
bool LogManager::setupObserver(std::string const &description)
{
    Report::setFlags(Report::RF_log);
    Report::printf("Log observer setup: %s\n", description.c_str());

    const std::size_t colon = description.find(":");
    if (colon == std::string::npos)
        return false;

    const std::string type = description.substr(0, colon);
    std::string spec;
    std::string filter;
    const std::size_t brace = description.find("{");
    if (brace == std::string::npos)
        spec = description.substr(colon + 1);
    else
    {
        spec = description.substr(colon + 1, brace - colon - 1);
        filter = description.substr(brace + 1);
        if (!filter.empty() && filter.back() == '}')
            filter.pop_back();
    }

    const std::map<std::string, LogObserverCreateFunc>::const_iterator factory = g_state->factories.find(type);
    if (factory == g_state->factories.end())
        return false;
    LogObserver *const observer = factory->second(spec);
    if (observer == nullptr)
        return false;
    if (!filter.empty())
        observer->setFilter(filter);
    addObserver(observer);
    return true;
}

bool LogManager::getFlushOnWrite()
{
    return g_state->flushOnWrite;
}

bool LogManager::isInstalled()
{
    return g_state != nullptr;
}

int LogManager::getNumberOfObservers()
{
    return g_state != nullptr ? static_cast<int>(g_state->observers.size()) : 0;
}

void LogManager::setTimeSource(time_t (*clock)())
{
    g_clock = clock;
}
