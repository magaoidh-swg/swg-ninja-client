// UIActionListener.h -- the hook the game installs to be told when a UI control is "used" (a button pressed, a checkbox toggled, ...).
#ifndef SWG_CLIENT_UI_UIACTIONLISTENER_H
#define SWG_CLIENT_UI_UIACTIONLISTENER_H

#include "UISoundCanvas.h"
#include "UIString.h"

class UIBaseObject;

class UIActionListener
{
public:
    virtual ~UIActionListener() {}
    // slot 1 of the original listener: returns true when the object's action was performed
    virtual bool performActionForObject(const UIBaseObject &object) = 0;
    virtual bool constructTooltipForObject(const UIBaseObject &object, UIString &tooltip) = 0;
};

#endif
