// CraftWidgets.h -- helpers shared by the crafting result screens for the widget classes the UI library does not have yet, and the colour interpolation the
// complexity bar uses.
// The real Runner is registered by UILoaderSetup. The original binds it with a typed CodeData lookup; the test harness also uses a named fake
// so this helper keeps its type-name fallback. Driving a real runner goes through CraftResultHost.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTWIDGETS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTWIDGETS_H

#include "UITypes.h"

class CuiMediator;
class UIBaseObject;
class UIWidget;

namespace CraftWidgets
{
    // true when `object` IsA(TUIRunner) or is a placeholder whose GetTypeName() is "Runner"
    bool isRunner(const UIBaseObject &object);
    // the TUIRunner instantiation of the typed CodeData lookup: the CodeData object `name` of `mediator` as a widget; Fatal when it is missing (or not a
    // runner) and not optional
    UIWidget *findRunner(const CuiMediator &mediator, const char *name, bool optional);

    // UIColor::lerp (cdecl, returns the colour in EAX): every channel is clamp(a + (b - a) * t, 0, 255) truncated by __ftol, evaluated at the x87
    // precision of the process (X87Precision.h)
    UIColor lerpColor(const UIColor &a, const UIColor &b, float t);
}

#endif
