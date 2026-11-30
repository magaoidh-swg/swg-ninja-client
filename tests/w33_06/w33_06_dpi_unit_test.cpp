// w33_06_dpi_unit_test.cpp -- DpiAwareness (src/shared/foundation/DpiAwareness.h) in this process, which stays DPI unaware.
//
// Checks:
//   * apply() through a recording Api: requested=false makes no call at all (the v1.0 path); requested=true walks the chain SetProcessDpiAwarenessContext(V2) ->
//     (V1) -> SetProcessDpiAwareness (shcore) -> SetProcessDPIAware and stops at the first that works; ERROR_ACCESS_DENIED / E_ACCESSDENIED (the exe's compatibility
//     settings set the awareness already) stops the chain; isActive only for a per monitor result; describe();
//   * the frame under a mocked DPI, with the REAL AdjustWindowRectExForDpi: at 96 DPI it is exactly the v1.0 AdjustWindowRect of this unaware process (windowed,
//     borderless and full screen styles; the window procedure's frame of the original client); at 120 .. 288 DPI the frame grows and the client area inside stays the
//     requested size; getMonitorDpi answers 0 in an unaware thread (so the plugin's improved frame is never taken in an unaware test host);
//   * handleWindowMessage (WM_GETDPISCALEDSIZE / WM_DPICHANGED) through the recording Api: a monitor change 96 -> 144 -> 192 -> 120 -> 96 keeps the windowed device's
//     1280x720 client area at every step, at the suggested top left corner, with the frame of the new DPI; a full screen device's window is left alone; without a
//     size source the client area the window had before the change is kept; other messages are not handled;
//   * the log line's physical size under a mocked 150 % LogicalToPhysicalPointForPerMonitorDPI (unaware: 1920x1080 for 1280x720) and identity (sharp).
#include "DpiAwareness.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int s_checks = 0;
    int s_failures = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    std::string format(const char *fmt, ...)
    {
        char text[512];
        va_list arguments;
        va_start(arguments, fmt);
        _vsnprintf(text, sizeof(text) - 1, fmt, arguments);
        va_end(arguments);
        text[sizeof(text) - 1] = 0;
        return text;
    }

    // ---- the recording Api ------------------------------------------------------------------------------------------------------------------------------------------
    std::vector<std::string> g_calls;
    bool g_v2Works = true, g_v1Works = true, g_shcoreWorks = true, g_systemWorks = true;
    unsigned long g_contextError = ERROR_INVALID_PARAMETER;
    long g_shcoreResult = 0;
    int g_awareness = DpiAwareness::A_unaware;         // what the thread context reports
    unsigned long g_lastError = 0;

    int __stdcall mockSetContext(void *context)
    {
        const intptr_t value = reinterpret_cast<intptr_t>(context);
        g_calls.push_back(format("SetProcessDpiAwarenessContext(%d)", static_cast<int>(value)));
        if ((value == -4 && g_v2Works) || (value == -3 && g_v1Works))
        {
            g_awareness = DpiAwareness::A_perMonitorAware;
            return TRUE;
        }
        g_lastError = g_contextError;
        return FALSE;
    }
    long __stdcall mockSetAwareness(int value)
    {
        g_calls.push_back(format("SetProcessDpiAwareness(%d)", value));
        if (g_shcoreWorks)
        {
            g_awareness = DpiAwareness::A_perMonitorAware;
            return 0;
        }
        return g_shcoreResult;
    }
    int __stdcall mockSetDpiAware()
    {
        g_calls.push_back("SetProcessDPIAware");
        if (g_systemWorks)
        {
            g_awareness = DpiAwareness::A_systemAware;
            return TRUE;
        }
        g_lastError = ERROR_INVALID_FUNCTION;
        return FALSE;
    }
    int __stdcall mockIsDpiAware() { return g_awareness != DpiAwareness::A_unaware; }
    void *__stdcall mockGetThreadContext() { return reinterpret_cast<void *>(static_cast<intptr_t>(0x10 + g_awareness)); }
    void *__stdcall mockGetWindowContext(void *) { return reinterpret_cast<void *>(static_cast<intptr_t>(0x10 + g_awareness)); }
    int __stdcall mockAwarenessFromContext(void *context) { return static_cast<int>(reinterpret_cast<intptr_t>(context)) - 0x10; }
    unsigned long __stdcall mockGetLastError() { return g_lastError; }

    // a window: style, client size, a frame per DPI computed by the REAL AdjustWindowRectExForDpi (or the scripted one)
    unsigned long g_style = 0x06c80000ul;              // the windowed device's style of positionWindow (WS_CAPTION | WS_SYSMENU | WS_CLIPSIBLINGS | WS_CLIPCHILDREN)
    unsigned long g_exStyle = 0;
    RECT g_client = { 0, 0, 1280, 720 };
    double g_physicalScale = 1.0;                      // LogicalToPhysicalPointForPerMonitorDPI
    POINT g_origin = { 300, 200 };
    struct WindowPos { int x, y, w, h; unsigned flags; };
    std::vector<WindowPos> g_moves;

    int __stdcall mockGetClientRect(void *, void *rect) { *static_cast<RECT *>(rect) = g_client; return TRUE; }
    int __stdcall mockClientToScreen(void *, void *point)
    {
        POINT *p = static_cast<POINT *>(point);
        p->x += g_origin.x;
        p->y += g_origin.y;
        return TRUE;
    }
    long __stdcall mockGetWindowLong(void *, int index) { return static_cast<long>(index == GWL_STYLE ? g_style : g_exStyle); }
    int __stdcall mockSetWindowPos(void *, void *, int x, int y, int w, int h, unsigned flags)
    {
        g_moves.push_back({ x, y, w, h, flags });
        return TRUE;
    }
    int __stdcall mockLogicalToPhysical(void *, void *point)
    {
        POINT *p = static_cast<POINT *>(point);
        p->x = static_cast<LONG>(p->x * g_physicalScale + 0.5);
        p->y = static_cast<LONG>(p->y * g_physicalScale + 0.5);
        return TRUE;
    }
    unsigned __stdcall mockGetDpiForWindow(void *) { return 96u; }

    DpiAwareness::Api makeMockApi()
    {
        const DpiAwareness::Api &real = DpiAwareness::getDefaultApi();
        DpiAwareness::Api api = {};
        api.setProcessDpiAwarenessContext = &mockSetContext;
        api.setProcessDpiAwareness = &mockSetAwareness;
        api.setProcessDPIAware = &mockSetDpiAware;
        api.isProcessDPIAware = &mockIsDpiAware;
        api.getThreadDpiAwarenessContext = &mockGetThreadContext;
        api.getWindowDpiAwarenessContext = &mockGetWindowContext;
        api.getAwarenessFromDpiAwarenessContext = &mockAwarenessFromContext;
        api.getDpiForWindow = &mockGetDpiForWindow;
        api.getDpiForMonitor = nullptr;
        api.adjustWindowRectExForDpi = real.adjustWindowRectExForDpi;   // the REAL frame of every DPI (Windows 10 1607 and later)
        api.adjustWindowRectEx = real.adjustWindowRectEx;
        api.logicalToPhysicalPointForPerMonitorDPI = &mockLogicalToPhysical;
        api.getLastError = &mockGetLastError;
        api.getClientRect = &mockGetClientRect;
        api.clientToScreen = &mockClientToScreen;
        api.getWindowLong = &mockGetWindowLong;
        api.setWindowPos = &mockSetWindowPos;
        return api;
    }

    void resetMock()
    {
        g_calls.clear();
        g_v2Works = g_v1Works = g_shcoreWorks = g_systemWorks = true;
        g_contextError = ERROR_INVALID_PARAMETER;
        g_shcoreResult = 0;
        g_awareness = DpiAwareness::A_unaware;
        g_lastError = 0;
        g_moves.clear();
        g_client = { 0, 0, 1280, 720 };
        g_style = 0x06c80000ul;
        g_exStyle = 0;
        g_physicalScale = 1.0;
    }

    std::string joined(const std::vector<std::string> &calls)
    {
        std::string text;
        for (size_t i = 0; i < calls.size(); ++i)
            text += (i ? ", " : "") + calls[i];
        return text.empty() ? "<none>" : text;
    }

    // ---- apply ------------------------------------------------------------------------------------------------------------------------------------------------------
    void testApply(const DpiAwareness::Api &api)
    {
        struct Case
        {
            const char *name;
            bool requested, v2, v1, shcore, system, hasContext, hasShcore;
            unsigned long contextError;
            long shcoreResult;
            const char *calls;
            bool applied, alreadySet;
            int after;
        };
        const Case cases[] = {
            { "key off: no call", false, true, true, true, true, true, true, 0, 0, "<none>", false, false, DpiAwareness::A_unaware },
            { "Windows 10 1703+: v2", true, true, true, true, true, true, true, 0, 0, "SetProcessDpiAwarenessContext(-4)", true, false, DpiAwareness::A_perMonitorAware },
            { "Windows 10 1607: v1", true, false, true, true, true, true, true, ERROR_INVALID_PARAMETER, 0,
              "SetProcessDpiAwarenessContext(-4), SetProcessDpiAwarenessContext(-3)", true, false, DpiAwareness::A_perMonitorAware },
            { "Windows 8.1: shcore", true, false, false, true, true, false, true, 0, 0, "SetProcessDpiAwareness(2)", true, false, DpiAwareness::A_perMonitorAware },
            { "Windows Vista .. 8: system aware", true, false, false, false, true, false, false, 0, 0, "SetProcessDPIAware", true, false, DpiAwareness::A_systemAware },
            { "shcore refuses with E_NOTIMPL: system aware", true, false, false, false, true, false, true, 0, static_cast<long>(0x80004001UL),
              "SetProcessDpiAwareness(2), SetProcessDPIAware", true, false, DpiAwareness::A_systemAware },
            { "compatibility settings set it: ERROR_ACCESS_DENIED stops the chain", true, false, false, true, true, true, true, ERROR_ACCESS_DENIED, 0,
              "SetProcessDpiAwarenessContext(-4)", false, true, DpiAwareness::A_unaware },
            { "shcore E_ACCESSDENIED stops the chain", true, false, false, false, true, false, true, 0, static_cast<long>(0x80070005UL), "SetProcessDpiAwareness(2)", false, true,
              DpiAwareness::A_unaware },
            { "nothing works", true, false, false, false, false, true, true, ERROR_INVALID_PARAMETER, static_cast<long>(0x80070057UL),
              "SetProcessDpiAwarenessContext(-4), SetProcessDpiAwarenessContext(-3), SetProcessDpiAwareness(2), SetProcessDPIAware", false, false, DpiAwareness::A_unaware },
        };
        for (const Case &c : cases)
        {
            resetMock();
            DpiAwareness::Api local = api;
            if (!c.hasContext) local.setProcessDpiAwarenessContext = nullptr;
            if (!c.hasShcore) local.setProcessDpiAwareness = nullptr;
            g_v2Works = c.v2;
            g_v1Works = c.v1;
            g_shcoreWorks = c.shcore;
            g_systemWorks = c.system;
            g_contextError = c.contextError;
            g_shcoreResult = c.shcoreResult;
            DpiAwareness::setApi(&local);
            const DpiAwareness::Result result = DpiAwareness::apply(c.requested);
            const std::string where = std::string(" (") + c.name + ")";
            check(joined(g_calls) == c.calls, "calls " + joined(g_calls) + ", expected " + c.calls + where);
            check(result.requested == c.requested, "requested" + where);
            check(result.applied == c.applied, "applied" + where);
            check(result.alreadySet == c.alreadySet, "alreadySet" + where);
            check(result.before == DpiAwareness::A_unaware, "before: unaware" + where);
            check(result.after == c.after, format("after %d, expected %d", result.after, c.after) + where);
            check(DpiAwareness::isActive() == (c.after == DpiAwareness::A_perMonitorAware), "isActive" + where);
            const std::string text = DpiAwareness::describe(result);
            check(!text.empty() && text.find(c.requested ? "dpiAware on" : "dpiAware off") == 0, "describe: " + text + where);
            if (c.alreadySet)
                check(text.find("compatibility settings") != std::string::npos, "describe names the compatibility settings: " + text + where);
            std::printf("  apply %-62s -> %s\n", c.name, text.c_str());
        }
        DpiAwareness::setApi(nullptr);
        resetMock();
    }

    // ---- the frame under a mocked DPI (the real AdjustWindowRectExForDpi) ------------------------------------------------------------------------------------------
    void testFrames()
    {
        const DpiAwareness::Api &real = DpiAwareness::getDefaultApi();
        if (!real.adjustWindowRectExForDpi)
        {
            std::printf("NOTE: no AdjustWindowRectExForDpi on this Windows: the frame checks are skipped\n");
            return;
        }
        check(DpiAwareness::getThreadAwareness() == DpiAwareness::A_unaware, "this test process is DPI unaware (no manifest entry)");
        check(DpiAwareness::getMonitorDpi(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY)) == 0u,
              "getMonitorDpi answers 0 in an unaware thread: the plugin keeps the v1.0 AdjustWindowRect in an unaware process");
        const unsigned long styles[] = { 0x06c80000ul, 0x86000000ul, 0x86000000ul | WS_VISIBLE };
        const char *const names[] = { "windowed", "borderless / full screen (WS_POPUP)", "WS_POPUP visible" };
        const int sizes[][2] = { { 1280, 720 }, { 1024, 768 }, { 3840, 2160 }, { 800, 600 } };
        for (size_t s = 0; s < sizeof(styles) / sizeof(styles[0]); ++s)
            for (const auto &size : sizes)
            {
                // 96 DPI: the v1.0 call (AdjustWindowRect in this unaware process) gives exactly the same window
                RECT original = { 0, 0, size[0], size[1] };
                AdjustWindowRect(&original, styles[s], FALSE);
                DpiAwareness::Rect at96;
                check(DpiAwareness::windowRectForClient(size[0], size[1], styles[s], 0, 96, at96), "windowRectForClient at 96");
                check(at96.left == original.left && at96.top == original.top && at96.right == original.right && at96.bottom == original.bottom,
                      format("%s %dx%d at 96 DPI: (%d %d %d %d), the v1.0 AdjustWindowRect (%ld %ld %ld %ld)", names[s], size[0], size[1], at96.left, at96.top, at96.right,
                             at96.bottom, original.left, original.top, original.right, original.bottom));
                int previousWidth = at96.right - at96.left, previousHeight = at96.bottom - at96.top;
                for (unsigned dpi : { 120u, 144u, 168u, 192u, 240u, 288u })
                {
                    DpiAwareness::Rect rect;
                    check(DpiAwareness::windowRectForClient(size[0], size[1], styles[s], 0, dpi, rect), format("windowRectForClient at %u", dpi));
                    const int width = rect.right - rect.left, height = rect.bottom - rect.top;
                    // the client area sits inside the frame at (-left, -top): the window is the client plus the frame on every side
                    check(rect.left <= 0 && rect.top <= 0 && rect.right >= size[0] && rect.bottom >= size[1], format("%s at %u DPI: the client fits in the frame", names[s], dpi));
                    check(width >= previousWidth && height >= previousHeight, format("%s at %u DPI: the frame does not shrink as the DPI grows (%dx%d after %dx%d)", names[s], dpi,
                                                                                      width, height, previousWidth, previousHeight));
                    if ((styles[s] & WS_CAPTION) == 0)
                        check(width == size[0] && height == size[1], format("%s at %u DPI: no frame (%dx%d)", names[s], dpi, width, height));
                    previousWidth = width;
                    previousHeight = height;
                }
            }
        DpiAwareness::Rect r144;
        DpiAwareness::windowRectForClient(1280, 720, 0x06c80000ul, 0, 144, r144);
        DpiAwareness::Rect r96;
        DpiAwareness::windowRectForClient(1280, 720, 0x06c80000ul, 0, 96, r96);
        std::printf("  frame of the windowed 1280x720 device: %dx%d at 96 DPI (the v1.0 AdjustWindowRect), %dx%d at 144 DPI\n", r96.right - r96.left, r96.bottom - r96.top,
                    r144.right - r144.left, r144.bottom - r144.top);
        check((r144.right - r144.left) > (r96.right - r96.left) && (r144.bottom - r144.top) > (r96.bottom - r96.top), "the 144 DPI frame is larger than the 96 DPI frame");
    }

    // ---- WM_GETDPISCALEDSIZE / WM_DPICHANGED ------------------------------------------------------------------------------------------------------------------------
    int g_sizeAnswer = 1;
    int g_sizeWidth = 1280, g_sizeHeight = 720;
    int sizeSource(int &width, int &height)
    {
        width = g_sizeWidth;
        height = g_sizeHeight;
        return g_sizeAnswer;
    }
    std::vector<std::string> g_reports;
    void reportSink(const char *text) { g_reports.push_back(text); }

    void testMessages(const DpiAwareness::Api &api)
    {
        if (!api.adjustWindowRectExForDpi)
            return;
        resetMock();
        DpiAwareness::setApi(&api);
        DpiAwareness::setClientSizeFunction(&sizeSource);
        DpiAwareness::setReportFunction(&reportSink);
        void *const window = reinterpret_cast<void *>(0x1234);
        intptr_t result = -7;
        check(!DpiAwareness::handleWindowMessage(window, WM_SIZE, 0, 0, &result) && result == -7, "WM_SIZE is not handled");
        check(!DpiAwareness::handleWindowMessage(window, 0x2e1, 0, 0, &result), "0x2e1 is not handled");

        // the windowed device: a drag across monitors of 96 -> 144 -> 192 -> 120 -> 96 DPI
        g_sizeAnswer = 1;
        const unsigned dpis[] = { 144u, 192u, 120u, 96u, 144u };
        int left = 100;
        for (unsigned dpi : dpis)
        {
            // WM_GETDPISCALEDSIZE: Windows proposes the window scaled linearly; the handler answers the size that keeps the client area
            SIZE proposed = { 2000, 1200 };
            result = 0;
            check(DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmGetDpiScaledSize, dpi, reinterpret_cast<intptr_t>(&proposed), &result) && result == TRUE,
                  format("WM_GETDPISCALEDSIZE %u is answered", dpi));
            RECT frame = { 0, 0, 1280, 720 };
            api.adjustWindowRectExForDpi(&frame, g_style, FALSE, 0, dpi);
            check(proposed.cx == frame.right - frame.left && proposed.cy == frame.bottom - frame.top,
                  format("WM_GETDPISCALEDSIZE %u: %ldx%ld, the 1280x720 client area with the frame of %u DPI is %ldx%ld", dpi, proposed.cx, proposed.cy, dpi,
                         frame.right - frame.left, frame.bottom - frame.top));
            // WM_DPICHANGED: the suggested rectangle (Windows' anchor) gives the place, the size keeps the client area
            RECT suggested = { left, 50, left + proposed.cx, 50 + proposed.cy };
            g_moves.clear();
            result = -1;
            check(DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmDpiChanged, (dpi << 16) | dpi, reinterpret_cast<intptr_t>(&suggested), &result) && result == 0,
                  format("WM_DPICHANGED %u is handled with 0", dpi));
            check(g_moves.size() == 1, format("WM_DPICHANGED %u: one SetWindowPos", dpi));
            if (g_moves.size() == 1)
            {
                const WindowPos &m = g_moves[0];
                check(m.x == left && m.y == 50 && m.w == frame.right - frame.left && m.h == frame.bottom - frame.top,
                      format("WM_DPICHANGED %u: SetWindowPos(%d, %d, %d, %d), expected (%d, 50, %ld, %ld)", dpi, m.x, m.y, m.w, m.h, left, frame.right - frame.left,
                             frame.bottom - frame.top));
                check(m.flags == (SWP_NOZORDER | SWP_NOACTIVATE), "SWP_NOZORDER | SWP_NOACTIVATE (a hidden test window stays hidden, the focus stays)");
                // the client area the window gets: its size minus the frame of the new DPI
                check(m.w - (frame.right - frame.left - 1280) == 1280 && m.h - (frame.bottom - frame.top - 720) == 720, "the client area stays 1280x720");
            }
            left += 1500;
        }
        check(DpiAwareness::getStatistics().dpiChanges == 5 && DpiAwareness::getStatistics().windowsMoved == 5 && DpiAwareness::getStatistics().scaledSizeQueries == 5,
              "statistics: 5 queries, 5 changes, 5 moves");
        check(g_reports.size() == 5 && g_reports[0].find("keeps its 1280x720 client area") != std::string::npos, "one report line per WM_DPICHANGED");
        if (!g_reports.empty())
            std::printf("  report: %s\n", g_reports[0].c_str());

        // the borderless window (WS_POPUP): no frame at any DPI, the client = the window
        g_style = 0x86000000ul;
        g_sizeWidth = 3840;
        g_sizeHeight = 2160;
        {
            RECT suggested = { 0, 0, 5760, 3240 };
            g_moves.clear();
            DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmDpiChanged, (144u << 16) | 144u, reinterpret_cast<intptr_t>(&suggested), &result);
            check(g_moves.size() == 1 && g_moves[0].x == 0 && g_moves[0].y == 0 && g_moves[0].w == 3840 && g_moves[0].h == 2160,
                  "borderless 3840x2160: Windows' 5760x3240 suggestion is not taken, the window stays 3840x2160");
        }
        g_style = 0x06c80000ul;
        g_sizeWidth = 1280;
        g_sizeHeight = 720;

        // a full screen device: the window is left alone (the swap chain owns its size)
        g_sizeAnswer = 0;
        {
            SIZE proposed = { 1920, 1080 };
            check(!DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmGetDpiScaledSize, 144, reinterpret_cast<intptr_t>(&proposed), &result) && proposed.cx == 1920,
                  "full screen: WM_GETDPISCALEDSIZE is left to DefWindowProc");
            RECT suggested = { 0, 0, 1920, 1080 };
            g_moves.clear();
            result = -1;
            check(DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmDpiChanged, 144, reinterpret_cast<intptr_t>(&suggested), &result) && result == 0 && g_moves.empty(),
                  "full screen: WM_DPICHANGED is answered 0 without moving the window");
        }
        // no device yet (-1) and no size source: the client area the window had at WM_GETDPISCALEDSIZE, else its client area now
        g_sizeAnswer = -1;
        g_client = { 0, 0, 800, 600 };
        {
            RECT suggested = { 10, 20, 1210, 920 };
            g_moves.clear();
            DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmDpiChanged, 144, reinterpret_cast<intptr_t>(&suggested), &result);
            RECT frame = { 0, 0, 800, 600 };
            api.adjustWindowRectExForDpi(&frame, g_style, FALSE, 0, 144);
            check(g_moves.size() == 1 && g_moves[0].w == frame.right - frame.left && g_moves[0].h == frame.bottom - frame.top, "unknown size: the current client area 800x600 is kept");
            SIZE proposed = { 1, 1 };
            DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmGetDpiScaledSize, 192, reinterpret_cast<intptr_t>(&proposed), &result);
            g_client = { 0, 0, 777, 555 };                 // the frame changed before WM_DPICHANGED: the size remembered at WM_GETDPISCALEDSIZE decides
            g_moves.clear();
            DpiAwareness::handleWindowMessage(window, DpiAwareness::cms_wmDpiChanged, 192, reinterpret_cast<intptr_t>(&suggested), &result);
            RECT frame192 = { 0, 0, 800, 600 };
            api.adjustWindowRectExForDpi(&frame192, g_style, FALSE, 0, 192);
            check(g_moves.size() == 1 && g_moves[0].w == frame192.right - frame192.left && g_moves[0].h == frame192.bottom - frame192.top,
                  "the client area remembered at WM_GETDPISCALEDSIZE (800x600) is kept, not the one read later");
        }
        DpiAwareness::setClientSizeFunction(nullptr);
        DpiAwareness::setReportFunction(nullptr);
        DpiAwareness::setApi(nullptr);
        DpiAwareness::resetForTesting();
        resetMock();
    }

    // ---- the log line under a mocked scale ---------------------------------------------------------------------------------------------------------------------------
    void testDescribeWindow(const DpiAwareness::Api &api)
    {
        resetMock();
        DpiAwareness::setApi(&api);
        void *const window = reinterpret_cast<void *>(0x1234);
        g_physicalScale = 1.5;                             // an unaware window at 150 %: Windows stretches it
        int width = 0, height = 0;
        check(DpiAwareness::getPhysicalClientSize(window, width, height) && width == 1920 && height == 1080, format("150 %%: physical %dx%d, expected 1920x1080", width, height));
        std::string text = DpiAwareness::describeWindow(window, 1280, 720);
        check(text.find("= 1920x1080 physical pixels for the 1280x720 back buffer: 1.500 x 1.500") != std::string::npos && text.find("stretched by Windows") != std::string::npos,
              "describeWindow at 150 %: " + text);
        std::printf("  unaware at 150 %%: %s\n", text.c_str());
        g_awareness = DpiAwareness::A_perMonitorAware;     // a per monitor aware thread: its coordinates are physical, no conversion
        g_physicalScale = 3.0;                             // (would be wrong if it were used)
        text = DpiAwareness::describeWindow(window, 1280, 720);
        check(text.find("process per monitor aware") == 0 && text.find("= 1280x720 physical pixels for the 1280x720 back buffer: 1.000 x 1.000") != std::string::npos &&
                  text.find("sharp") != std::string::npos,
              "describeWindow per monitor aware: " + text);
        std::printf("  per monitor aware: %s\n", text.c_str());
        DpiAwareness::Api noConversion = api;
        noConversion.logicalToPhysicalPointForPerMonitorDPI = nullptr;
        g_awareness = DpiAwareness::A_unaware;
        DpiAwareness::setApi(&noConversion);
        text = DpiAwareness::describeWindow(window, 1280, 720);
        check(text.find("the physical size is not known") != std::string::npos, "without LogicalToPhysicalPointForPerMonitorDPI: " + text);
        DpiAwareness::setApi(nullptr);
        resetMock();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const DpiAwareness::Api mock = makeMockApi();
    testApply(mock);
    testFrames();
    testMessages(mock);
    testDescribeWindow(mock);
    // the process was never made DPI aware by any of the above (the recording Api only): the real awareness is the one Windows started it with
    check(DpiAwareness::getThreadAwareness() == DpiAwareness::A_unaware, "this process is still DPI unaware");
    std::printf("w33_06_dpi_unit_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
