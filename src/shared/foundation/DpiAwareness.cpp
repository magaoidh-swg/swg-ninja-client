// DpiAwareness.cpp -- see DpiAwareness.h.
#include "DpiAwareness.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdarg>
#include <cstdio>

namespace
{
    // DPI_AWARENESS_CONTEXT values (windef.h), PROCESS_PER_MONITOR_DPI_AWARE / MDT_EFFECTIVE_DPI (shellscalingapi.h): spelled out so that the build does not depend on
    // _WIN32_WINNT or the SDK version
    const intptr_t kContextPerMonitorAware = -3;
    const intptr_t kContextPerMonitorAwareV2 = -4;
    const int kProcessPerMonitorDpiAware = 2;
    const int kMdtEffectiveDpi = 0;
    const long kAccessDeniedHresult = static_cast<long>(0x80070005UL);   // E_ACCESSDENIED

    int __stdcall realGetClientRect(void *window, void *rect) { return GetClientRect(static_cast<HWND>(window), static_cast<RECT *>(rect)); }
    int __stdcall realClientToScreen(void *window, void *point) { return ClientToScreen(static_cast<HWND>(window), static_cast<POINT *>(point)); }
    long __stdcall realGetWindowLong(void *window, int index) { return GetWindowLongA(static_cast<HWND>(window), index); }
    int __stdcall realSetWindowPos(void *window, void *insertAfter, int x, int y, int width, int height, unsigned flags)
    {
        return SetWindowPos(static_cast<HWND>(window), static_cast<HWND>(insertAfter), x, y, width, height, flags);
    }
    unsigned long __stdcall realGetLastError() { return GetLastError(); }
    int __stdcall realAdjustWindowRectEx(void *rect, unsigned long style, int menu, unsigned long exStyle)
    {
        return AdjustWindowRectEx(static_cast<RECT *>(rect), style, menu, exStyle);
    }

    template <class Function> void resolve(HMODULE module, const char *name, Function &function)
    {
        function = module ? reinterpret_cast<Function>(reinterpret_cast<void *>(GetProcAddress(module, name))) : nullptr;
    }

    // shcore.dll (Windows 8.1) is loaded, from the system directory only, the first time one of its two functions is needed: a process that never asks (the key off, the
    // plugin in an unaware test host) never loads it
    const long kNotImplementedHresult = static_cast<long>(0x80004001UL);   // E_NOTIMPL
    HMODULE shcoreModule()
    {
        static HMODULE const s_shcore = LoadLibraryExA("shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return s_shcore;
    }
    long __stdcall lazySetProcessDpiAwareness(int value)
    {
        typedef long (__stdcall *Function)(int);
        static Function s_function = nullptr;
        static bool s_resolved = false;
        if (!s_resolved)
        {
            resolve(shcoreModule(), "SetProcessDpiAwareness", s_function);
            s_resolved = true;
        }
        return s_function ? s_function(value) : kNotImplementedHresult;
    }
    long __stdcall lazyGetDpiForMonitor(void *monitor, int type, unsigned *x, unsigned *y)
    {
        typedef long (__stdcall *Function)(void *, int, unsigned *, unsigned *);
        static Function s_function = nullptr;
        static bool s_resolved = false;
        if (!s_resolved)
        {
            resolve(shcoreModule(), "GetDpiForMonitor", s_function);
            s_resolved = true;
        }
        return s_function ? s_function(monitor, type, x, y) : kNotImplementedHresult;
    }

    DpiAwareness::Api makeDefaultApi()
    {
        DpiAwareness::Api api = {};
        HMODULE const user32 = GetModuleHandleA("user32.dll");
        resolve(user32, "SetProcessDpiAwarenessContext", api.setProcessDpiAwarenessContext);
        api.setProcessDpiAwareness = &lazySetProcessDpiAwareness;
        resolve(user32, "SetProcessDPIAware", api.setProcessDPIAware);
        resolve(user32, "IsProcessDPIAware", api.isProcessDPIAware);
        resolve(user32, "GetThreadDpiAwarenessContext", api.getThreadDpiAwarenessContext);
        resolve(user32, "GetWindowDpiAwarenessContext", api.getWindowDpiAwarenessContext);
        resolve(user32, "GetAwarenessFromDpiAwarenessContext", api.getAwarenessFromDpiAwarenessContext);
        resolve(user32, "GetDpiForWindow", api.getDpiForWindow);
        api.getDpiForMonitor = &lazyGetDpiForMonitor;
        resolve(user32, "AdjustWindowRectExForDpi", api.adjustWindowRectExForDpi);
        resolve(user32, "LogicalToPhysicalPointForPerMonitorDPI", api.logicalToPhysicalPointForPerMonitorDPI);
        api.getLastError = &realGetLastError;
        api.adjustWindowRectEx = &realAdjustWindowRectEx;
        api.getClientRect = &realGetClientRect;
        api.clientToScreen = &realClientToScreen;
        api.getWindowLong = &realGetWindowLong;
        api.setWindowPos = &realSetWindowPos;
        return api;
    }

    const DpiAwareness::Api *s_api = nullptr;
    bool s_active = false;
    DpiAwareness::ClientSizeFunction s_clientSize = nullptr;
    DpiAwareness::ReportFunction s_report = nullptr;
    DpiAwareness::Statistics s_statistics;
    // the client area before the DPI change, remembered at WM_GETDPISCALEDSIZE (the window still has its old frame then) for the WM_DPICHANGED that follows
    bool s_rememberedValid = false;
    int s_rememberedWidth = 0;
    int s_rememberedHeight = 0;

    const DpiAwareness::Api &api()
    {
        if (!s_api)
            s_api = &DpiAwareness::getDefaultApi();
        return *s_api;
    }

    void report(const char *format, ...)
    {
        if (!s_report)
            return;
        char text[512];
        va_list arguments;
        va_start(arguments, format);
        _vsnprintf(text, sizeof(text) - 1, format, arguments);
        va_end(arguments);
        text[sizeof(text) - 1] = 0;
        s_report(text);
    }

    // the client area the window must keep: the function's answer, else the size remembered at WM_GETDPISCALEDSIZE, else the client area it has now.  0: leave it.
    int desiredClientSize(void *window, int &width, int &height)
    {
        if (s_clientSize)
        {
            const int answer = s_clientSize(width, height);
            if (answer == 0)
                return 0;
            if (answer > 0 && width > 0 && height > 0)
                return 1;
        }
        if (s_rememberedValid)
        {
            width = s_rememberedWidth;
            height = s_rememberedHeight;
            return 1;
        }
        RECT client = {};
        if (!api().getClientRect || !api().getClientRect(window, &client))
            return 0;
        width = client.right - client.left;
        height = client.bottom - client.top;
        return width > 0 && height > 0 ? 1 : 0;
    }

    void styleOf(void *window, unsigned long &style, unsigned long &exStyle)
    {
        style = api().getWindowLong ? static_cast<unsigned long>(api().getWindowLong(window, GWL_STYLE)) : 0ul;
        exStyle = api().getWindowLong ? static_cast<unsigned long>(api().getWindowLong(window, GWL_EXSTYLE)) : 0ul;
    }
}

const DpiAwareness::Api &DpiAwareness::getDefaultApi()
{
    static const Api s_default = makeDefaultApi();
    return s_default;
}

void DpiAwareness::setApi(const Api *replacement) { s_api = replacement; }

const char *DpiAwareness::getAwarenessName(int awareness)
{
    switch (awareness)
    {
    case A_unaware: return "unaware";
    case A_systemAware: return "system aware";
    case A_perMonitorAware: return "per monitor aware";
    default: return "unknown";
    }
}

int DpiAwareness::getThreadAwareness()
{
    const Api &a = api();
    if (a.getThreadDpiAwarenessContext && a.getAwarenessFromDpiAwarenessContext)
        return a.getAwarenessFromDpiAwarenessContext(a.getThreadDpiAwarenessContext());
    if (a.isProcessDPIAware)
        return a.isProcessDPIAware() ? A_systemAware : A_unaware;
    return A_unknown;
}

bool DpiAwareness::isPerMonitorAware() { return getThreadAwareness() == A_perMonitorAware; }

int DpiAwareness::getWindowAwareness(void *window)
{
    const Api &a = api();
    if (window && a.getWindowDpiAwarenessContext && a.getAwarenessFromDpiAwarenessContext)
        return a.getAwarenessFromDpiAwarenessContext(a.getWindowDpiAwarenessContext(window));
    return A_unknown;
}

unsigned DpiAwareness::getWindowDpi(void *window)
{
    return window && api().getDpiForWindow ? api().getDpiForWindow(window) : 0u;
}

DpiAwareness::Result DpiAwareness::apply(bool requested)
{
    const Api &a = api();
    Result result;
    result.requested = requested;
    result.before = getThreadAwareness();
    if (!requested)
    {
        result.after = result.before;
        result.how = "not requested";
        s_active = false;
        return result;
    }
    // 1. Windows 10 1703: per monitor v2 (the frame, menus and system dialogs follow the monitor's scale; WM_GETDPISCALEDSIZE); 1607 knows only v1
    if (a.setProcessDpiAwarenessContext)
    {
        if (a.setProcessDpiAwarenessContext(reinterpret_cast<void *>(kContextPerMonitorAwareV2)))
        {
            result.applied = true;
            result.how = "SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)";
        }
        else
        {
            result.error = a.getLastError ? a.getLastError() : 0ul;
            if (result.error == ERROR_ACCESS_DENIED)
                result.alreadySet = true;
            else if (a.setProcessDpiAwarenessContext(reinterpret_cast<void *>(kContextPerMonitorAware)))
            {
                result.applied = true;
                result.how = "SetProcessDpiAwarenessContext(PER_MONITOR_AWARE)";
            }
            else
            {
                result.error = a.getLastError ? a.getLastError() : 0ul;
                result.alreadySet = result.error == ERROR_ACCESS_DENIED;
            }
        }
    }
    // 2. Windows 8.1: per monitor (v1)
    if (!result.applied && !result.alreadySet && a.setProcessDpiAwareness)
    {
        const long hr = a.setProcessDpiAwareness(kProcessPerMonitorDpiAware);
        if (hr >= 0)
        {
            result.applied = true;
            result.how = "SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE)";
        }
        else
        {
            result.error = static_cast<unsigned long>(hr);
            result.alreadySet = hr == kAccessDeniedHresult;
        }
    }
    // 3. Vista .. 8: system aware (sharp on the monitors at the system's scale)
    if (!result.applied && !result.alreadySet && a.setProcessDPIAware)
    {
        if (a.setProcessDPIAware())
        {
            result.applied = true;
            result.how = "SetProcessDPIAware (system DPI aware)";
        }
        else
            result.error = a.getLastError ? a.getLastError() : 0ul;
    }
    if (result.alreadySet)
        result.how = "refused: the awareness was set before (the exe's compatibility settings or a manifest)";
    else if (!result.applied)
        result.how = "no DPI awareness function worked";
    result.after = getThreadAwareness();
    s_active = result.after == A_perMonitorAware;
    return result;
}

bool DpiAwareness::isActive() { return s_active; }

std::string DpiAwareness::describe(const Result &result)
{
    char text[512];
    if (!result.requested)
        _snprintf(text, sizeof(text) - 1, "dpiAware off: no call, the process stays %s as Windows started it (the v1.0 path; on a scaled display Windows stretches the window)",
                  getAwarenessName(result.after));
    else
    {
        const char *const consequence = result.after == A_perMonitorAware ? "the window keeps its client area in physical pixels on every monitor"
                                        : (result.after == A_systemAware ? "sharp on the monitors at the system's scale, stretched by Windows on the others"
                                                                         : "Windows stretches the window on a scaled display");
        if (result.applied)
            _snprintf(text, sizeof(text) - 1, "dpiAware on: %s by %s (was %s); %s", getAwarenessName(result.after), result.how, getAwarenessName(result.before), consequence);
        else
            _snprintf(text, sizeof(text) - 1, "dpiAware on: %s, %s (error 0x%08lx; was %s); %s", getAwarenessName(result.after), result.how, result.error,
                      getAwarenessName(result.before), consequence);
    }
    text[sizeof(text) - 1] = 0;
    return std::string(text);
}

unsigned DpiAwareness::getMonitorDpi(void *monitor)
{
    const Api &a = api();
    if (!monitor || !a.getDpiForMonitor || !isPerMonitorAware())
        return 0u;
    unsigned x = 0, y = 0;
    if (a.getDpiForMonitor(monitor, kMdtEffectiveDpi, &x, &y) < 0)
        return 0u;
    return x;
}

bool DpiAwareness::adjustWindowRectForDpi(Rect &rect, unsigned long style, unsigned long exStyle, unsigned dpi)
{
    const Api &a = api();
    if (!a.adjustWindowRectExForDpi || dpi == 0)
        return false;
    RECT r = { rect.left, rect.top, rect.right, rect.bottom };
    if (!a.adjustWindowRectExForDpi(&r, style, FALSE, exStyle, dpi))
        return false;
    rect.left = r.left;
    rect.top = r.top;
    rect.right = r.right;
    rect.bottom = r.bottom;
    return true;
}

bool DpiAwareness::windowRectForClient(int clientWidth, int clientHeight, unsigned long style, unsigned long exStyle, unsigned dpi, Rect &window)
{
    Rect rect = { 0, 0, clientWidth, clientHeight };
    if (!adjustWindowRectForDpi(rect, style, exStyle, dpi))
        return false;
    window = rect;
    return true;
}

void DpiAwareness::setClientSizeFunction(ClientSizeFunction function) { s_clientSize = function; }
void DpiAwareness::setReportFunction(ReportFunction function) { s_report = function; }
const DpiAwareness::Statistics &DpiAwareness::getStatistics() { return s_statistics; }

bool DpiAwareness::handleWindowMessage(void *window, unsigned message, uintptr_t wParam, intptr_t lParam, intptr_t *result)
{
    if (message == cms_wmGetDpiScaledSize)
    {
        // sent to a per monitor v2 window before WM_DPICHANGED, while it still has its old frame: the size it must get at the new DPI to keep its client area
        int width = 0, height = 0;
        if (desiredClientSize(window, width, height) <= 0 || !lParam)
            return false;                                                  // a full screen device's window: Windows scales its suggestion, WM_DPICHANGED keeps it
        unsigned long style = 0, exStyle = 0;
        styleOf(window, style, exStyle);
        Rect rect;
        if (!windowRectForClient(width, height, style, exStyle, static_cast<unsigned>(wParam), rect))
            return false;
        SIZE *const size = reinterpret_cast<SIZE *>(lParam);
        size->cx = rect.right - rect.left;
        size->cy = rect.bottom - rect.top;
        s_rememberedValid = true;
        s_rememberedWidth = width;
        s_rememberedHeight = height;
        ++s_statistics.scaledSizeQueries;
        if (result)
            *result = TRUE;
        return true;
    }
    if (message == cms_wmDpiChanged)
    {
        const unsigned dpi = static_cast<unsigned>(wParam & 0xffffu);
        const RECT *const suggested = reinterpret_cast<const RECT *>(lParam);
        ++s_statistics.dpiChanges;
        s_statistics.lastDpi = dpi;
        if (result)
            *result = 0;
        int width = 0, height = 0;
        const int wanted = desiredClientSize(window, width, height);
        s_rememberedValid = false;
        if (wanted <= 0 || !suggested)
        {
            report("WM_DPICHANGED to %u DPI (%u %%): a full screen window, left as it is", dpi, (dpi * 100u + 48u) / 96u);
            return true;
        }
        unsigned long style = 0, exStyle = 0;
        styleOf(window, style, exStyle);
        Rect rect;
        if (!windowRectForClient(width, height, style, exStyle, dpi, rect))
        {
            // no AdjustWindowRectExForDpi (Windows 8.1 .. 10 1511, per monitor v1): the frame does not scale there, it keeps the system DPI's metrics
            RECT frame = { 0, 0, width, height };
            if (!api().adjustWindowRectEx || !api().adjustWindowRectEx(&frame, style, FALSE, exStyle))
                return true;
            rect.left = frame.left;
            rect.top = frame.top;
            rect.right = frame.right;
            rect.bottom = frame.bottom;
        }
        const int windowWidth = rect.right - rect.left, windowHeight = rect.bottom - rect.top;
        if (api().setWindowPos)
            api().setWindowPos(window, nullptr, suggested->left, suggested->top, windowWidth, windowHeight, SWP_NOZORDER | SWP_NOACTIVATE);
        ++s_statistics.windowsMoved;
        s_statistics.lastWindow.left = suggested->left;
        s_statistics.lastWindow.top = suggested->top;
        s_statistics.lastWindow.right = suggested->left + windowWidth;
        s_statistics.lastWindow.bottom = suggested->top + windowHeight;
        report("WM_DPICHANGED to %u DPI (%u %%): the window keeps its %dx%d client area: %dx%d at (%ld, %ld) (Windows suggested %ldx%ld)", dpi, (dpi * 100u + 48u) / 96u,
               width, height, windowWidth, windowHeight, static_cast<long>(suggested->left), static_cast<long>(suggested->top),
               static_cast<long>(suggested->right - suggested->left), static_cast<long>(suggested->bottom - suggested->top));
        return true;
    }
    return false;
}

bool DpiAwareness::getPhysicalClientSize(void *window, int &width, int &height)
{
    const Api &a = api();
    RECT client = {};
    if (!window || !a.getClientRect || !a.getClientRect(window, &client) || !a.clientToScreen)
        return false;
    POINT topLeft = { 0, 0 };
    POINT bottomRight = { client.right, client.bottom };
    a.clientToScreen(window, &topLeft);
    a.clientToScreen(window, &bottomRight);
    if (isPerMonitorAware())
    {
        // this thread's coordinates are physical already
        width = bottomRight.x - topLeft.x;
        height = bottomRight.y - topLeft.y;
        return true;
    }
    if (!a.logicalToPhysicalPointForPerMonitorDPI || !a.logicalToPhysicalPointForPerMonitorDPI(window, &topLeft) ||
        !a.logicalToPhysicalPointForPerMonitorDPI(window, &bottomRight))
        return false;
    width = bottomRight.x - topLeft.x;
    height = bottomRight.y - topLeft.y;
    return true;
}

std::string DpiAwareness::describeWindow(void *window, int backBufferWidth, int backBufferHeight)
{
    const Api &a = api();
    RECT client = {};
    if (!window || !a.getClientRect || !a.getClientRect(window, &client))
        return "no window";
    POINT origin = { 0, 0 };
    if (a.clientToScreen)
        a.clientToScreen(window, &origin);
    const int width = client.right - client.left, height = client.bottom - client.top;
    const unsigned dpi = getWindowDpi(window);
    char text[640];
    int physicalWidth = 0, physicalHeight = 0;
    if (getPhysicalClientSize(window, physicalWidth, physicalHeight) && backBufferWidth > 0 && backBufferHeight > 0)
    {
        const double scaleX = static_cast<double>(physicalWidth) / backBufferWidth, scaleY = static_cast<double>(physicalHeight) / backBufferHeight;
        const bool sharp = physicalWidth == backBufferWidth && physicalHeight == backBufferHeight;
        const int windowAwareness = getWindowAwareness(window);
        char dpiText[96];
        if (windowAwareness == A_unaware)
            _snprintf(dpiText, sizeof(dpiText) - 1, "%u (what Windows tells an unaware window)", dpi);
        else
            _snprintf(dpiText, sizeof(dpiText) - 1, "%u (%u %%)", dpi, (dpi * 100u + 48u) / 96u);
        dpiText[sizeof(dpiText) - 1] = 0;
        _snprintf(text, sizeof(text) - 1,
                  "process %s, window %s, window DPI %s; client area %dx%d at (%ld, %ld) = %dx%d physical pixels for the %dx%d back buffer: %.3f x %.3f physical pixels "
                  "per back buffer pixel (%s)",
                  getAwarenessName(getThreadAwareness()), getAwarenessName(windowAwareness), dpiText, width, height, static_cast<long>(origin.x),
                  static_cast<long>(origin.y), physicalWidth, physicalHeight, backBufferWidth, backBufferHeight, scaleX, scaleY,
                  sharp ? "sharp: one back buffer pixel per screen pixel" : "stretched by Windows");
    }
    else
        _snprintf(text, sizeof(text) - 1, "process %s, window %s, window DPI %u; client area %dx%d at (%ld, %ld), the back buffer %dx%d (the physical size is not known)",
                  getAwarenessName(getThreadAwareness()), getAwarenessName(getWindowAwareness(window)), dpi, width, height, static_cast<long>(origin.x),
                  static_cast<long>(origin.y), backBufferWidth, backBufferHeight);
    text[sizeof(text) - 1] = 0;
    return std::string(text);
}

void DpiAwareness::resetForTesting()
{
    s_api = nullptr;
    s_active = false;
    s_clientSize = nullptr;
    s_report = nullptr;
    s_statistics = Statistics();
    s_rememberedValid = false;
    s_rememberedWidth = s_rememberedHeight = 0;
}
