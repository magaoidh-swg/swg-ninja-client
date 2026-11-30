// DebugFlags.h -- sharedDebug DebugFlags: the registry of named boolean debug switches ("SharedDebug/Profiler" "enabled" ...).
#ifndef SWG_DIAGNOSTICS_DEBUGFLAGS_H
#define SWG_DIAGNOSTICS_DEBUGFLAGS_H

#include <cstddef>
#include <cstdint>

class ConfigFile;

class DebugFlags
{
public:
    typedef void (*ReportRoutine1)();
    typedef void (*ReportRoutine2)(void *context);

    struct Flag
    {
        bool          *variable;         // +0x00
        const char    *section;          // +0x04
        const char    *name;             // +0x08
        int            reportPriority;   // +0x0c
        ReportRoutine1 reportRoutine1;   // +0x10
        ReportRoutine2 reportRoutine2;   // +0x14
        void          *context;          // +0x18
    };

    static void registerFlag(bool &variable, const char *section, const char *name);
    static void registerFlag(bool &variable, const char *section, const char *name, ReportRoutine1 reportRoutine, int reportPriority = 0);
    static void registerFlag(bool &variable, const char *section, const char *name, ReportRoutine2 reportRoutine, void *context, int reportPriority = 0);
    static void unregisterFlag(bool &variable);

    static bool       *findFlag(const char *section, const char *name);
    static int         getNumberOfFlags();                                // the original keeps one record of 0x1c bytes per flag
    static const char *getFlagSection(int index);
    static const char *getFlagName(int index);

    // not in the original
    static void setConfigFile(const ConfigFile *config);                  // nullptr == "ConfigFile not installed"
    static int  getNumberOfReportRoutines();                              // size of the by-priority vector
    static const Flag *getFlagByName(int index);                          // entry of the by-name vector
    static const Flag *getFlagByPriority(int index);                      // entry of the by-priority vector
    static void reset();                                                  // empties both vectors (test isolation)

private:
    static void config(bool &variable, const char *section, const char *name);
    static void insert(const Flag &flag);
    static const Flag *getFlag(const char *section, const char *name);
};

static_assert(sizeof(DebugFlags::Flag) == 0x1c || sizeof(void *) != 4, "Flag is 0x1c bytes on x86");

#endif
