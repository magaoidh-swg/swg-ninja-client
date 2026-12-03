// UiScale.h -- [ClientImprovements] uiScale: the 2D interface drawn larger or smaller than the original's one window pixel per interface pixel.
//
// An improvement; the original client has no UI scale.  docs/improvements.md "Interface scale".
//
// How it works.  The UI library lays the interface out on a screen of its own, the "interface screen": the root page's size.  The original makes it the render
// target's size (CuiManager::install), so one interface pixel is one window pixel.  With a scale s (applied() / 100) the interface screen is the render target's
// size divided by s, and everything crosses between the two spaces in four places only:
//   * drawing: CuiLayerRenderer::writeVertex multiplies every vertex position the UI writes by s (the canvases clip on the CPU in interface pixels, so clipping,
//     text and images follow; the batch keeps its -0.5 texel centre in window pixels);
//   * Graphics calls a widget makes with its own rectangle (the 3D viewers' viewports, the radar): toPixels;
//   * the mouse: the window position a UI event or a cursor query gets is divided by s (toInterface), and a position the UI sets (the pointer moved to a point
//     of the interface) is multiplied (toPixels);
//   * the world overlays that project a world position into window pixels (names, chat bubbles, damage numbers): toInterface.
// At 100 % (the default, enabled=0 too) every conversion is the identity and nothing the original does changes.
//
// The applied percent: the requested one (ClientImprovements::getUiScale, 50 .. 200), except that a scale above 100 % never makes the interface screen smaller
// than 800 x 600, the smallest screen the original's pages are laid out for: above that, the applied percent is the largest whole percent that keeps it (but
// never below 100 %).  A scale below 100 % is applied as it is.
#ifndef SWG_CLIENT_USERINTERFACE_UISCALE_H
#define SWG_CLIENT_USERINTERFACE_UISCALE_H

#include <string>

namespace UiScale
{
    const int cms_minimumInterfaceWidth = 800;
    const int cms_minimumInterfaceHeight = 600;

    // pure: the percent applied to a render target of width x height for `requested` (see above); width / height <= 0: `requested`
    int effectivePercent(int requested, int width, int height);
    // pure: the interface screen's size for a render target and an applied percent (each side rounded to the nearest pixel, at least 1)
    int interfaceLength(int pixels, int percent);

    // ClientMain: the [ClientImprovements] uiScale of this run (ClientImprovements::getUiScale); default 100
    void setRequestedPercent(int percent);
    int getRequestedPercent();

    // CuiManager (install and every change of the render target's size): applies the requested percent to a width x height render target; returns the applied
    // percent and logs a line when it changes ("UiScale: ...")
    int apply(int width, int height);
    int getAppliedPercent();                 // 100 until apply
    float getFactor();                       // getAppliedPercent() / 100
    bool isActive();                         // getAppliedPercent() != 100

    // the conversions (identity at 100 %); window pixels <-> interface pixels.  The integer forms give the pixel of the other space under the centre of the given
    // pixel (floor((v + 0.5) * s) / floor((v + 0.5) / s)), so a mouse position maps to the interface pixel it covers.
    float toPixels(float interfaceValue);
    int toPixels(int interfaceValue);
    float toInterface(float pixelValue);
    int toInterface(int pixelValue);

    // a rectangle's edge (not a pixel): round(v * s) / round(v / s), so a widget's rectangle in interface pixels covers the window pixels it is drawn on
    int edgeToPixels(int interfaceEdge);
    int edgeToInterface(int pixelEdge);
    void edgeToPixels(int &left, int &top, int &right, int &bottom);

    // the log line of the last apply ("" before it)
    const std::string &describe();

    // tests: back to the default (requested and applied 100)
    void reset();
}

#endif
