// Os.cpp -- non-window Os subset. See Os.h for the list of deliberately omitted functions.
#include "Os.h"
#include "AutomatedDesktop.h"
#include "Clock.h"
#include "ConfigSharedFoundation.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "FloatingPointUnit.h"
#include "FrameStartImprovements.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

namespace
{
    bool        s_installed = false;
    DWORD       s_mainThreadId = 0;
    char        s_programPath[512] = "";
    const char *s_shortName = s_programPath;
    int         s_processorCount = 0;
    char        s_keyboardLayout[KL_NAMELENGTH] = "";
    std::vector<std::string> s_infoLines;
    int         s_updateCount = 0;
    bool        s_frozen = false;
    bool        s_childThreadDied = false;

    struct RtlVersion { ULONG size; ULONG major; ULONG minor; ULONG build; ULONG platform; CHAR csd[128]; };
    typedef LONG (WINAPI *RtlGetVersionFn)(void *);

    std::string format(const char *fmt, ...)
    {
        char buffer[512];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buffer, sizeof(buffer), fmt, args);
        va_end(args);
        buffer[sizeof(buffer) - 1] = '\0';
        return buffer;
    }
}

void Os::install()
{
    ExitChain::add(&Os::remove, "Os::remove", 0, true);
    s_updateCount = 0;
    s_mainThreadId = GetCurrentThreadId();
    setThreadName(s_mainThreadId, "Main");   // "Main"

    if (GetModuleFileNameA(nullptr, s_programPath, sizeof(s_programPath)) == 0)
        Fatal("GetModuleFileName failed");
    const char *slash = std::strrchr(s_programPath, '\\');
    s_shortName = slash ? slash + 1 : s_programPath;

    FloatingPointUnit::install();

    s_infoLines.clear();
    MEMORYSTATUSEX mem;
    std::memset(&mem, 0, sizeof(mem));
    mem.dwLength = sizeof(mem);
    GlobalMemoryStatusEx(&mem);
    s_infoLines.push_back(format("Ram: %dmb\n", static_cast<int>(mem.ullTotalPhys >> 20)));   // "Ram: %dmb\n"

    // DEVIATION: the original calls GlobalMemoryStatus (32-bit, saturates above 4 GB) and GetVersionExA (manifest-dependent: a
    // modern Windows reports 6.2 to an unmanifested 2005 exe); this uses GlobalMemoryStatusEx / RtlGetVersion, so the "Ram:" and
    // "Os1:" numbers are the real ones. The name table below is the original's.
    RtlVersion version;
    std::memset(&version, 0, sizeof(version));
    version.size = sizeof(version);
    if (HMODULE ntdll = GetModuleHandleA("ntdll.dll"))
        if (RtlGetVersionFn fn = reinterpret_cast<RtlGetVersionFn>(reinterpret_cast<void *>(GetProcAddress(ntdll, "RtlGetVersion"))))
            fn(&version);
    s_infoLines.push_back(format("Os1: %d.%d.%d\n", static_cast<int>(version.major), static_cast<int>(version.minor),
                                 static_cast<int>(version.build)));

    const char *name = "Unknown";   // table (Win9x/2000/XP only; anything newer reports Unknown, as the original would)
    if (version.major == 4)
    {
        if (version.minor == 10) name = "Windows 98";
        else if (version.minor == 90) name = "Windows Me";
    }
    else if (version.major == 5)
    {
        if (version.minor == 0) name = "Windows 2000";
        else if (version.minor == 1) name = "Windows XP";
    }
    s_infoLines.push_back(format("Os2: %s %s\n", name, version.csd));

    SYSTEM_INFO si;
    GetSystemInfo(&si);
    s_processorCount = static_cast<int>(si.dwNumberOfProcessors);
    if (ConfigSharedFoundation::getVerboseHardwareLogging())
        FoundationDebug::reportf(FoundationDebug::RF_log, "Processor Count: %i\n", s_processorCount);
    s_infoLines.push_back(format("NumProc: %d\n", s_processorCount));

    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &key) == ERROR_SUCCESS)
    {
        DWORD type = 4, size = 4, mhz = 0;
        if (RegQueryValueExA(key, "~MHz", nullptr, &type, reinterpret_cast<LPBYTE>(&mhz), &size) == ERROR_SUCCESS && size != 0)
        {
            if (ConfigSharedFoundation::getVerboseHardwareLogging())
                FoundationDebug::reportf(FoundationDebug::RF_log, "Processor Speed: %i MHz\n", static_cast<int>(mhz));
        }
        RegCloseKey(key);
    }

    if (!GetKeyboardLayoutNameA(s_keyboardLayout))
        s_keyboardLayout[0] = '\0';

    s_installed = true;

    const int priority = ConfigSharedFoundation::getProcessPriority();
    if (priority == -1)
        setProcessPriority(2);
    else if (priority == 0)
        setProcessPriority(1);
    else if (priority == 1)
        setProcessPriority(0);
}

void Os::remove() { s_installed = false; }
bool Os::isInstalled() { return s_installed; }

// true when not installed, else compares the current thread id with the installing thread's
bool Os::isMainThread()
{
    if (s_installed)
        return GetCurrentThreadId() == s_mainThreadId;
    return true;
}

uint32_t Os::getThreadId() { return GetCurrentThreadId(); }
uint32_t Os::getProcessId() { return GetCurrentProcessId(); }
void Os::sleep(unsigned milliseconds) { Sleep(milliseconds); }

// RaiseException(0x406D1388, 0, 4, {0x1000, name, threadId, 0}) -- the MSVC "SetThreadName" idiom
void Os::setThreadName(uint32_t threadId, const char *name)
{
    ULONG_PTR info[4] = { 0x1000, reinterpret_cast<ULONG_PTR>(name), static_cast<ULONG_PTR>(threadId), 0 };
    __try
    {
        RaiseException(0x406D1388, 0, 4, info);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

const char *Os::getProgramName() { return s_programPath; }
const char *Os::getShortProgramName() { return s_shortName; }
int Os::getNumberOfProcessors() { return s_processorCount; }
const std::vector<std::string> &Os::getHardwareInfoLines() { return s_infoLines; }
const char *Os::getKeyboardLayoutName() { return s_keyboardLayout; }

// SetPriorityClass(GetCurrentProcess, 0x80 HIGH / 0x20 NORMAL / 0x40 IDLE)
void Os::setProcessPriority(int mode)
{
    if (mode == 0)
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    else if (mode == 1)
        SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
    else if (mode == 2)
        SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
}

void Os::checkChildThreadDied()
{
    if (s_childThreadDied)
        Fatal("child thread died");
}
void Os::setChildThreadDied(bool died) { s_childThreadDied = died; }

bool Os_pumpMessages();            // OsWindow.cpp: the message-pump loop
bool Os_isMessagePumpEnabled();    // OsWindow.cpp

// FloatingPointUnit::update (re-applies the control word), ++updateCount, clear the frozen flag, then (pump flag set)
// drain the thread's message queue through TranslateMessage / DispatchMessage -- returning false at once when WM_QUIT is read -- and finally
// Clock::update(). Returns true.
// New code (no counterpart in the original): FrameStartImprovements::frameBegin / afterPump -- the x87 control word shadow is read again after
// FloatingPointUnit::update and after the pump (fastFpuControl), the statistics of SWG_W34_04_STATS; nothing happens when neither is on.  The pump itself:
// Os_pumpMessages (fastMessagePump: OsWindow.cpp pumpMessagesFast).
bool Os::update()
{
    FloatingPointUnit::update();
    FrameStartImprovements::frameBegin();
    ++s_updateCount;
    s_frozen = false;
    if (Os_isMessagePumpEnabled())
    {
        const bool more = Os_pumpMessages();
        FrameStartImprovements::afterPump();
        if (!more)
            return false;
    }
    Clock::update();
    return true;
}

int Os::getNumberOfUpdates() { return s_updateCount; }
bool Os::isFrameTimeFrozen() { return s_frozen; }
void Os::setFrameTimeFrozen(bool frozen) { s_frozen = frozen; }

bool Os::writeFile(const char *fileName, const void *data, int length)
{
    HANDLE file = CreateFileA(fileName, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        Warning("Os::writeFile unable to create file [%s] for writing.", fileName);
        return false;
    }
    DWORD written = 0;
    if (!WriteFile(file, data, static_cast<DWORD>(length), &written, nullptr) || written != static_cast<DWORD>(length))
    {
        Warning("Os::writeFile error  writing file [%s].  Wrote %d, attempted to write %d.", fileName,
                static_cast<int>(written), length);
        CloseHandle(file);
        return false;
    }
    if (!CloseHandle(file))
    {
        Warning("Os::writeFile error closing file [%s].", fileName);
        return false;
    }
    return true;
}

// creates every missing directory of `path`, shallowest first. Always returns true (errors from
// CreateDirectoryA, e.g. "already exists", are ignored). A path ending in ':' (drive) stops the walk.
bool Os::createDirectories(const char *path)
{
    std::string current(path);
    std::vector<std::string> stack;
    while (!current.empty())
    {
        if (current.back() == '\\' || current.back() == '/')
            current.erase(current.size() - 1);
        if (current.empty() || current.back() == ':')
            break;
        stack.push_back(current);
        const size_t slash = current.find_last_of("\\/");
        if (slash == std::string::npos)
            break;
        current.erase(slash);
    }
    while (!stack.empty())
    {
        CreateDirectoryA(stack.back().c_str(), nullptr);
        stack.pop_back();
    }
    return true;
}

// _fullpath, then every '\\' becomes '/'
bool Os::getAbsolutePath(const char *relative, char *absolute, size_t absoluteSize)
{
    if (!_fullpath(absolute, relative, absoluteSize))
        return false;
    for (char *p = absolute; *p; ++p)
        if (*p == '\\')
            *p = '/';
    return true;
}

bool Os::getUserName(char *buffer, uint32_t *bufferSize)
{
    DWORD size = *bufferSize;
    buffer[0] = '\0';
    return GetUserNameA(buffer, &size) != 0;
}

// prefixes "http://" when the string does not already start with it, then ShellExecute(open); success iff > 32
bool Os::openURL(const char *url)
{
    if (AutomatedDesktop::isHeadless())
    {
        std::fprintf(stderr, "Os::openURL suppressed during automated test\n");
        return false;
    }
    std::string target = url;
    if (target.compare(0, 7, "http://") != 0)
        target = "http://" + target;
    HINSTANCE result = ShellExecuteA(nullptr, "open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
}
