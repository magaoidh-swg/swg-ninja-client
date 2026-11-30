// DpiAwareness.h -- a per monitor DPI aware client ([ClientImprovements] dpiAware, default 1).
//
//
// What the client does with it (SwgClient ClientMain.cpp):
//   * apply(): right after swgemu.cfg and the command line's -s are read, before Os::installWindow (SetupSharedFoundation::install) creates the first window:
//     SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2), falling back to (PER_MONITOR_AWARE), shcore's SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE) and
//     SetProcessDPIAware (system aware).  With the key off nothing is called: the process stays as Windows started it.
//   * handleWindowMessage(): Os::windowProc hands it WM_GETDPISCALEDSIZE / WM_DPICHANGED (Os::setDpiMessageHookFunction, set only while a per monitor awareness is
//     active).  A window moved to a monitor of another scale keeps its client area in physical pixels (the back buffer of a windowed device): the UI is not rescaled
//     and the device needs no reset.
//   * the graphics plugin (recon_s207_r.dll, Direct3d9Device.cpp positionWindow) lays the windowed frame out for the DPI of the monitor the window goes to
//     (adjustWindowRectForDpi), in a per monitor aware process with [ClientImprovements] dpiAware read through the exe's ConfigFile::getKeyBool export.
//   * describeWindow: the "Display: ..." log line (queries only): awareness, the window's DPI, the client area in physical pixels per back buffer pixel.
// Every operating system function is looked up at run time (user32 / shcore), so the exe still starts on a Windows without them.  This file uses nothing but Win32 and
// the CRT: the plugin links it too (through swg_shared_foundation_core), and its state there is the plugin's own.
#ifndef SWG_SHARED_FOUNDATION_DPIAWARENESS_H
#define SWG_SHARED_FOUNDATION_DPIAWARENESS_H

#include <cstdint>
#include <string>

namespace DpiAwareness
{
    // DPI_AWARENESS (GetAwarenessFromDpiAwarenessContext); A_unknown when Windows cannot tell (before Windows 10 1607 only unaware / system aware are known)
    enum Awareness { A_unknown = -1, A_unaware = 0, A_systemAware = 1, A_perMonitorAware = 2 };
    const char *getAwarenessName(int awareness);

    // the message numbers (winuser.h, Windows 8.1 / Windows 10 1703)
    const unsigned cms_wmDpiChanged = 0x02e0;
    const unsigned cms_wmGetDpiScaledSize = 0x02e4;
    const unsigned cms_defaultDpi = 96;

    struct Rect { int32_t left, top, right, bottom; };   // == RECT

    // ---- the operating system calls (test seam).  Every pointer may be null: the function does not exist on this Windows (the defaults resolve user32 at the first use;
    // the two shcore functions are thunks that load shcore.dll from the system directory at their first call and answer E_NOTIMPL without it) ----
    struct Api
    {
        int           (__stdcall *setProcessDpiAwarenessContext)(void *context);                  // user32, Windows 10 1607 (the v2 context from 1703)
        long          (__stdcall *setProcessDpiAwareness)(int value);                             // shcore, Windows 8.1
        int           (__stdcall *setProcessDPIAware)();                                          // user32, Vista
        int           (__stdcall *isProcessDPIAware)();                                           // user32, Vista
        void         *(__stdcall *getThreadDpiAwarenessContext)();                                // user32, Windows 10 1607
        void         *(__stdcall *getWindowDpiAwarenessContext)(void *window);                    // user32, Windows 10 1607
        int           (__stdcall *getAwarenessFromDpiAwarenessContext)(void *context);            // user32, Windows 10 1607
        unsigned      (__stdcall *getDpiForWindow)(void *window);                                 // user32, Windows 10 1607
        long          (__stdcall *getDpiForMonitor)(void *monitor, int type, unsigned *x, unsigned *y);   // shcore, Windows 8.1
        int           (__stdcall *adjustWindowRectExForDpi)(void *rect, unsigned long style, int menu, unsigned long exStyle, unsigned dpi);   // user32, Windows 10 1607
        int           (__stdcall *logicalToPhysicalPointForPerMonitorDPI)(void *window, void *point);   // user32, Windows 8.1
        unsigned long (__stdcall *getLastError)();
        int           (__stdcall *adjustWindowRectEx)(void *rect, unsigned long style, int menu, unsigned long exStyle);   // the system DPI's frame (per monitor v1)
        int           (__stdcall *getClientRect)(void *window, void *rect);
        int           (__stdcall *clientToScreen)(void *window, void *point);
        long          (__stdcall *getWindowLong)(void *window, int index);
        int           (__stdcall *setWindowPos)(void *window, void *insertAfter, int x, int y, int width, int height, unsigned flags);
    };
    const Api &getDefaultApi();
    void setApi(const Api *api);                       // nullptr restores the default

    // ---- start-up ----
    struct Result
    {
        bool requested = false;        // [ClientImprovements] enabled && dpiAware
        bool applied = false;          // a call made the process DPI aware
        bool alreadySet = false;       // Windows refused: the awareness was set before (the exe's compatibility settings "Override high DPI scaling", a manifest)
        int before = A_unknown;        // the main thread's awareness before / after
        int after = A_unknown;
        const char *how = "";          // the call that worked (or why none was made)
        unsigned long error = 0;       // GetLastError / HRESULT of the last refused call
    };
    // requested=false: no call at all (the original's behaviour; the awareness is only read for the log line).  requested=true: the chain above until one call works.
    Result apply(bool requested);
    // "per monitor aware (v2) by SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2), was unaware" / "dpiAware=0: no call, the process stays unaware (v1.0)" ...
    std::string describe(const Result &result);
    // apply() made (or found) a per monitor awareness: the window messages below are handled (ClientMain sets the Os hook then)
    bool isActive();

    int getThreadAwareness();                          // the calling thread's awareness (IsProcessDPIAware before Windows 10 1607)
    bool isPerMonitorAware();                          // getThreadAwareness() == A_perMonitorAware
    int getWindowAwareness(void *window);              // GetWindowDpiAwarenessContext; A_unknown when not available
    unsigned getWindowDpi(void *window);               // GetDpiForWindow (96 for an unaware window); 0 when not available

    // the effective DPI of a monitor (GetDpiForMonitor, MDT_EFFECTIVE_DPI) when this thread is per monitor aware; 0 otherwise (an unaware thread is told 96, which says
    // nothing about the monitor)
    unsigned getMonitorDpi(void *monitor);
    // AdjustWindowRectExForDpi(rect, style, FALSE, exStyle, dpi).  false (rect unchanged) when the function does not exist or dpi == 0.
    bool adjustWindowRectForDpi(Rect &rect, unsigned long style, unsigned long exStyle, unsigned dpi);
    // the window rectangle (at 0, 0) whose client area is width x height at `dpi`: the size a window must have to keep its client area in physical pixels
    bool windowRectForClient(int clientWidth, int clientHeight, unsigned long style, unsigned long exStyle, unsigned dpi, Rect &window);

    // ---- the window messages of a per monitor aware window ----
    // What the client area must stay: 1 = width x height (a windowed device: its back buffer), 0 = leave the window alone (a full screen device), -1 = not known (the
    // client area the window has before the DPI change is kept)
    typedef int (*ClientSizeFunction)(int &width, int &height);
    void setClientSizeFunction(ClientSizeFunction function);
    typedef void (*ReportFunction)(const char *text);
    void setReportFunction(ReportFunction function);   // one line per handled WM_DPICHANGED (ClientMain: the client log)
    // Os::windowProc's hook (Os::setDpiMessageHookFunction).  WM_GETDPISCALEDSIZE (wParam: the new DPI, lParam: SIZE *): the window size that keeps the client area
    // (*result = TRUE).  WM_DPICHANGED (LOWORD(wParam): the new DPI, lParam: the suggested RECT *): SetWindowPos to the suggested top left corner with that size
    // (*result = 0).  Returns false for a message it leaves to DefWindowProc.
    bool handleWindowMessage(void *window, unsigned message, uintptr_t wParam, intptr_t lParam, intptr_t *result);

    struct Statistics
    {
        int scaledSizeQueries = 0;     // WM_GETDPISCALEDSIZE answered
        int dpiChanges = 0;            // WM_DPICHANGED handled
        int windowsMoved = 0;          // ... with a SetWindowPos
        unsigned lastDpi = 0;
        Rect lastWindow = { 0, 0, 0, 0 };
    };
    const Statistics &getStatistics();

    // ---- the log ----
    // "process per monitor aware, window per monitor aware, window DPI 144 (150 %); client area 1280x720 at (1280, 720) = 1280x720 physical pixels for the 1280x720 back
    // buffer: 1.000 x 1.000 physical pixels per back buffer pixel (sharp)".  Queries only (LogicalToPhysicalPointForPerMonitorDPI gives an unaware window's physical size).
    std::string describeWindow(void *window, int backBufferWidth, int backBufferHeight);
    // the physical size of the window's client area (false when Windows cannot convert: before Windows 8.1)
    bool getPhysicalClientSize(void *window, int &width, int &height);

    void resetForTesting();                            // the state of a process that has not called apply (the default Api, no functions, no statistics)
}

#endif
