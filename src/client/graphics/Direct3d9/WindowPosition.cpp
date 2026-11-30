// no original counterpart.  WindowPosition.cpp -- see WindowPosition.h and
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "WindowPosition.h"

#include <cmath>

namespace
{
    using WindowPosition::Monitor;
    using WindowPosition::Rect;

    // DPI_AWARENESS_CONTEXT values (windef.h, Windows 10 1607 / 1703)
    const intptr_t kContextUnaware = -1;
    const intptr_t kContextPerMonitorAware = -3;
    const intptr_t kContextPerMonitorAwareV2 = -4;

    typedef HANDLE (WINAPI *SetThreadContextFunction)(HANDLE);
    typedef UINT (WINAPI *GetDpiForSystemFunction)();

    FARPROC user32(const char *name)
    {
        const HMODULE module = GetModuleHandleA("user32.dll");
        return module ? GetProcAddress(module, name) : nullptr;
    }

    Rect fromRect(const RECT &r) { const Rect out = { r.left, r.top, r.right, r.bottom }; return out; }

    BOOL CALLBACK collectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
    {
        reinterpret_cast<std::vector<HMONITOR> *>(data)->push_back(monitor);
        return TRUE;
    }

    bool monitorInfo(HMONITOR monitor, Rect &area, Rect &work)
    {
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoA(monitor, &mi)) return false;
        area = fromRect(mi.rcMonitor);
        work = fromRect(mi.rcWork);
        return true;
    }

    // a rectangle in the coordinates of an unaware window under system DPI virtualization (Windows 8.1): divided by the system scale
    Rect divided(const Rect &r, unsigned dpi)
    {
        const auto f = [dpi](int32_t v) { return static_cast<int32_t>(std::floor(static_cast<double>(v) * 96.0 / static_cast<double>(dpi) + 0.5)); };
        const Rect out = { f(r.left), f(r.top), f(r.right), f(r.bottom) };
        return out;
    }

    bool contains(const Rect &r, int x, int y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

    // the squared distance from a point to a rectangle (0 inside)
    double distanceSquared(const Rect &r, int x, int y)
    {
        const double dx = x < r.left ? r.left - x : (x >= r.right ? x - (r.right - 1) : 0);
        const double dy = y < r.top ? r.top - y : (y >= r.bottom ? y - (r.bottom - 1) : 0);
        return dx * dx + dy * dy;
    }

    // the monitor whose rectangle in the point's own coordinates holds the point, or the nearest one
    size_t monitorFor(const std::vector<Monitor> &monitors, bool logical, int x, int y)
    {
        size_t best = 0;
        double bestDistance = -1.0;
        for (size_t i = 0; i < monitors.size(); ++i)
        {
            const Rect &r = logical ? monitors[i].logical : monitors[i].physical;
            if (contains(r, x, y)) return i;
            const double d = distanceSquared(r, x, y);
            if (bestDistance < 0.0 || d < bestDistance)
            {
                best = i;
                bestDistance = d;
            }
        }
        return best;
    }

    int mapCoordinate(int value, int32_t fromOrigin, int32_t fromEnd, int32_t toOrigin, int32_t toEnd)
    {
        const double fromSize = static_cast<double>(fromEnd - fromOrigin), toSize = static_cast<double>(toEnd - toOrigin);
        if (fromSize <= 0.0 || toSize <= 0.0) return value - fromOrigin + toOrigin;
        return static_cast<int>(std::floor(static_cast<double>(toOrigin) + static_cast<double>(value - fromOrigin) * toSize / fromSize + 0.5));
    }

    void mapPoint(const std::vector<Monitor> &monitors, bool fromLogical, int &x, int &y)
    {
        if (monitors.empty()) return;
        const Monitor &m = monitors[monitorFor(monitors, fromLogical, x, y)];
        const Rect &from = fromLogical ? m.logical : m.physical;
        const Rect &to = fromLogical ? m.physical : m.logical;
        x = mapCoordinate(x, from.left, from.right, to.left, to.right);
        y = mapCoordinate(y, from.top, from.bottom, to.top, to.bottom);
    }

    // the area two rectangles share (0 when they do not overlap)
    double overlapArea(const Rect &a, const Rect &b)
    {
        const double w = static_cast<double>((a.right < b.right ? a.right : b.right) - (a.left > b.left ? a.left : b.left));
        const double h = static_cast<double>((a.bottom < b.bottom ? a.bottom : b.bottom) - (a.top > b.top ? a.top : b.top));
        return w > 0.0 && h > 0.0 ? w * h : 0.0;
    }

    // the squared distance between two rectangles (0 when they touch or overlap)
    double rectDistanceSquared(const Rect &a, const Rect &b)
    {
        const double dx = a.right <= b.left ? b.left - a.right : (b.right <= a.left ? a.left - b.right : 0);
        const double dy = a.bottom <= b.top ? b.top - a.bottom : (b.bottom <= a.top ? a.top - b.bottom : 0);
        return dx * dx + dy * dy;
    }

    int clampStart(int start, int size, int32_t low, int32_t high)
    {
        if (size >= high - low) return low;                              // larger than the work area: its top / left edge at the work area's
        if (start < low) return low;
        if (start + size > high) return high - size;
        return start;
    }
}

bool WindowPosition::readMonitors(std::vector<Monitor> &monitors, bool *perThread)
{
    monitors.clear();
    if (perThread) *perThread = false;
    std::vector<HMONITOR> handles;
    EnumDisplayMonitors(nullptr, nullptr, &collectMonitor, reinterpret_cast<LPARAM>(&handles));
    if (handles.empty()) return false;
    const SetThreadContextFunction setContext = reinterpret_cast<SetThreadContextFunction>(reinterpret_cast<void *>(user32("SetThreadDpiAwarenessContext")));
    HANDLE previous = nullptr;
    bool aware = false;
    if (setContext)
    {
        previous = setContext(reinterpret_cast<HANDLE>(kContextPerMonitorAwareV2));
        if (!previous) previous = setContext(reinterpret_cast<HANDLE>(kContextPerMonitorAware));
        aware = previous != nullptr;
    }
    std::vector<Monitor> found(handles.size());
    std::vector<bool> valid(handles.size(), false);
    for (size_t i = 0; i < handles.size(); ++i)
        valid[i] = monitorInfo(handles[i], found[i].physical, found[i].physicalWork);
    bool logicalRead = false;
    if (aware && setContext(reinterpret_cast<HANDLE>(kContextUnaware)))
    {
        logicalRead = true;
        for (size_t i = 0; i < handles.size(); ++i)
            if (valid[i]) valid[i] = monitorInfo(handles[i], found[i].logical, found[i].logicalWork);
    }
    if (aware) setContext(previous);
    if (!logicalRead)
    {
        // no per thread awareness (before Windows 10 1607): an unaware process sees the desktop divided by the system DPI's scale
        unsigned dpi = 0;
        const GetDpiForSystemFunction getDpiForSystem = reinterpret_cast<GetDpiForSystemFunction>(reinterpret_cast<void *>(user32("GetDpiForSystem")));
        if (getDpiForSystem) dpi = getDpiForSystem();
        if (!dpi)
        {
            HDC screen = GetDC(nullptr);
            if (screen)
            {
                dpi = static_cast<unsigned>(GetDeviceCaps(screen, LOGPIXELSX));
                ReleaseDC(nullptr, screen);
            }
        }
        if (!dpi) dpi = 96;
        for (size_t i = 0; i < handles.size(); ++i)
        {
            found[i].logical = divided(found[i].physical, dpi);
            found[i].logicalWork = divided(found[i].physicalWork, dpi);
        }
    }
    for (size_t i = 0; i < handles.size(); ++i)
        if (valid[i]) monitors.push_back(found[i]);
    if (perThread) *perThread = logicalRead;
    return !monitors.empty();
}

void WindowPosition::logicalToPhysical(const std::vector<Monitor> &monitors, int &x, int &y) { mapPoint(monitors, true, x, y); }

void WindowPosition::physicalToLogical(const std::vector<Monitor> &monitors, int &x, int &y) { mapPoint(monitors, false, x, y); }

bool WindowPosition::unawareWindowPosition(void *window, int &x, int &y)
{
    RECT rect;
    if (!window || !GetWindowRect(static_cast<HWND>(window), &rect)) return false;
    int px = rect.left, py = rect.top;
    std::vector<Monitor> monitors;
    if (readMonitors(monitors)) physicalToLogical(monitors, px, py);
    x = px;
    y = py;
    return true;
}

bool WindowPosition::keepVisible(const std::vector<Monitor> &monitors, const Rect &window, int captionHeight, int &x, int &y)
{
    if (monitors.empty()) return true;
    const int width = window.right - window.left, height = window.bottom - window.top;
    const int caption = captionHeight > 0 ? captionHeight : 1;
    const int needed = width < cms_minimumVisibleWidth ? (width > 0 ? width : 1) : cms_minimumVisibleWidth;
    bool grabbed = false;
    double onMonitors = 0.0;
    for (const Monitor &m : monitors)
    {
        onMonitors += overlapArea(window, m.physical);                   // (monitors do not overlap)
        const Rect &w = m.physicalWork;
        if (window.top < w.top || window.top + caption > w.bottom) continue;
        const int overlap = (window.right < w.right ? window.right : w.right) - (window.left > w.left ? window.left : w.left);
        if (overlap >= needed) grabbed = true;
    }
    const double windowArea = static_cast<double>(width > 0 ? width : 1) * static_cast<double>(height > 0 ? height : 1);
    if (grabbed && onMonitors >= cms_minimumVisibleShare * windowArea) return true;
    // the monitor the window overlaps most, or the nearest one
    size_t best = 0;
    double bestArea = 0.0, bestDistance = -1.0;
    for (size_t i = 0; i < monitors.size(); ++i)
    {
        const double area = overlapArea(window, monitors[i].physical);
        if (area > bestArea)
        {
            bestArea = area;
            best = i;
        }
    }
    if (bestArea <= 0.0)
        for (size_t i = 0; i < monitors.size(); ++i)
        {
            const double d = rectDistanceSquared(window, monitors[i].physical);
            if (bestDistance < 0.0 || d < bestDistance)
            {
                bestDistance = d;
                best = i;
            }
        }
    const Rect &work = monitors[best].physicalWork;
    x = clampStart(window.left, width, work.left, work.right);
    y = clampStart(window.top, height, work.top, work.bottom);
    return false;
}
