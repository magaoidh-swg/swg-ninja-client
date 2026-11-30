// no original counterpart: the remembered window position ([ClientGraphics] windowX / windowY) of a per monitor DPI
// aware client ([ClientImprovements] dpiAware).
//
// What the improved path does with this file:
//   * it saves the position in the unaware (v1.0) coordinates: unawareWindowPosition (Graphics::windowPositionChanged, while DpiAwareness::isActive()), so the
//     key-off path and the v1.0 client read what they always read;
//   * it reads the saved position as unaware coordinates and turns it into physical pixels: logicalToPhysical (the plugin's install, its dpiAware frame), so a
//     position saved by v1.0 or with the key off opens the window at the same place on the screen;
//   * it keeps the window where it can be seen and moved: keepVisible (the plugin's positionWindow) -- a position whose window cannot be grabbed (its caption on no
//     monitor's work area) or is mostly off the monitors (saved by an older build in physical pixels, a monitor that is gone) is clamped into the work area of the
//     monitor nearest to it.
// The key-off path calls none of this.  The mapping is the one Windows makes for an unaware window: relative to the monitor that holds the point (or the nearest
// one), scaled by that monitor's physical / unaware size; the two sets of monitor rectangles come from GetMonitorInfo on this thread under the per monitor aware and
// the unaware DPI awareness context (SetThreadDpiAwarenessContext, Windows 10 1607).  Without per thread contexts the unaware rectangles are the physical ones
// divided by the system DPI's scale (what Windows 8.1 does for an unaware process).
// Win32 and the CRT only (the plugin and the exe both link it).
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_WINDOWPOSITION_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_WINDOWPOSITION_H

#include <cstdint>
#include <vector>

namespace WindowPosition
{
    struct Rect { int32_t left, top, right, bottom; };     // == RECT

    // one monitor in both coordinate systems: physical pixels (a per monitor aware thread) and the coordinates of a DPI unaware window
    struct Monitor
    {
        Rect physical, physicalWork;
        Rect logical, logicalWork;
    };

    // the monitors of the desktop (EnumDisplayMonitors / GetMonitorInfo on this thread under both awareness contexts); false when there is none.  `perThread` tells
    // whether Windows gave the unaware rectangles itself (Windows 10 1607 and later) or they were derived from the system DPI.
    bool readMonitors(std::vector<Monitor> &monitors, bool *perThread = nullptr);

    // a point between the coordinates of a DPI unaware window ([ClientGraphics] windowX / windowY as v1.0 saves them) and physical pixels.  The monitor whose
    // rectangle (in the point's own coordinates) holds the point, or the nearest one, gives the origin and the scale; rounded to the nearest pixel.  No monitor: the
    // point stays as it is.
    void logicalToPhysical(const std::vector<Monitor> &monitors, int &x, int &y);
    void physicalToLogical(const std::vector<Monitor> &monitors, int &x, int &y);

    // the top left corner of `window` (an HWND) in the coordinates of the DPI unaware v1.0 client: GetWindowRect on this per monitor aware thread (physical pixels),
    // physicalToLogical with the monitors of the moment.  What Graphics::windowPositionChanged saves on the improved path.  false: no window rectangle (x / y
    // unchanged); without monitors the physical corner is given.
    bool unawareWindowPosition(void *window, int &x, int &y);

    // the least a window needs to be grabbed: its caption rows lie on one monitor's work area with at least this many pixels of the caption's width (or the whole
    // width of a narrower window); and to be seen: this share of its area lies on the monitors
    const int cms_minimumVisibleWidth = 100;
    const double cms_minimumVisibleShare = 0.5;

    // `window` (physical pixels, its top left corner at x / y): true and x / y unchanged when the window can be seen and grabbed -- its top `captionHeight` rows (at
    // least 1) lie inside one monitor's work area vertically and overlap it by cms_minimumVisibleWidth pixels, and cms_minimumVisibleShare of it is on the monitors;
    // otherwise false and x / y moved so that the window lies in the work area of the monitor it overlaps most or, off every monitor, the nearest one (its top left
    // corner at the work area's when it is larger than the work area).  No monitor: true.
    bool keepVisible(const std::vector<Monitor> &monitors, const Rect &window, int captionHeight, int &x, int &y);
}

#endif
