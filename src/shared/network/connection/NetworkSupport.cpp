// NetworkSupport.cpp -- see NetworkSupport.h.
#include "NetworkSupport.h"

#include "Log.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

namespace SharedNetworkSupport
{
    namespace
    {
        LogSink s_sink = 0;

        struct FlagEntry
        {
            bool *flag;
            std::string section;
            std::string name;
        };
        std::vector<FlagEntry> &flags()
        {
            static std::vector<FlagEntry> s_flags;
            return s_flags;
        }

        void defaultSink(const char *channel, const char *text)
        {
            ::Log::write("[%s] %s", channel, text);
        }
    }

    void unimplementedOnce(const char *what)
    {
        static std::vector<std::string> *const s_reportedPtr = new std::vector<std::string>;   // intentionally leaked (used during exit)
        std::vector<std::string> &s_reported = *s_reportedPtr;
        for (size_t i = 0; i < s_reported.size(); ++i)
            if (s_reported[i] == what)
                return;
        s_reported.push_back(what);
        logf("UNIMPLEMENTED", "%s", what);
    }

    namespace
    {
        LogManagerUpdateHook s_logManagerUpdateHook = 0;

        std::vector<LazyConfigValueBase *> &lazyValues()
        {
            static std::vector<LazyConfigValueBase *> *const s_values = new std::vector<LazyConfigValueBase *>;   // intentionally leaked
            return *s_values;
        }
    }

    void setLogManagerUpdateHook(LogManagerUpdateHook hook) { s_logManagerUpdateHook = hook; }
    void logManagerUpdate()
    {
        if (s_logManagerUpdateHook)
            s_logManagerUpdateHook();
    }

    LazyConfigValueBase::LazyConfigValueBase() { lazyValues().push_back(this); }
    LazyConfigValueBase::~LazyConfigValueBase()
    {
        std::vector<LazyConfigValueBase *> &v = lazyValues();
        for (std::vector<LazyConfigValueBase *>::iterator i = v.begin(); i != v.end(); ++i)
            if (*i == this)
            {
                v.erase(i);
                break;
            }
    }
    void LazyConfigValueBase::resetAll()
    {
        std::vector<LazyConfigValueBase *> &v = lazyValues();
        for (size_t i = 0; i < v.size(); ++i)
            v[i]->reset();
    }

    void setLogSink(LogSink sink)
    {
        s_sink = sink;
    }

    void logf(const std::string &channel, const char *format, ...)
    {
        char buffer[2048];
        va_list ap;
        va_start(ap, format);
        _vsnprintf(buffer, sizeof(buffer) - 1, format, ap);
        va_end(ap);
        buffer[sizeof(buffer) - 1] = '\0';
        (s_sink ? s_sink : defaultSink)(channel.c_str(), buffer);
    }

    void registerDebugFlag(bool *flag, const char *section, const char *name)
    {
        FlagEntry e;
        e.flag = flag;
        e.section = section;
        e.name = name;
        flags().push_back(e);
    }

    void unregisterDebugFlag(bool *flag)
    {
        std::vector<FlagEntry> &f = flags();
        for (std::vector<FlagEntry>::iterator i = f.begin(); i != f.end(); ++i)
            if (i->flag == flag)
            {
                f.erase(i);
                return;
            }
    }

    bool *findDebugFlag(const char *section, const char *name)
    {
        std::vector<FlagEntry> &f = flags();
        for (std::vector<FlagEntry>::iterator i = f.begin(); i != f.end(); ++i)
            if (i->section == section && i->name == name)
                return i->flag;
        return 0;
    }
}
