// CuiIconManagerCallback.h -- what an object icon owner (an inventory container, a toolbar ...) can customise about the icons it registers.
//
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIICONMANAGERCALLBACK_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIICONMANAGERCALLBACK_H

#include "Unicode.h"

class ClientObject;
class UICursor;
class UIWidget;

class CuiIconManagerCallback
{
public:
    CuiIconManagerCallback() {}
    virtual ~CuiIconManagerCallback() {}
    virtual void overrideTooltip(const ClientObject &obj, Unicode::String &str) const = 0;
    virtual void overrideCursor(const ClientObject &obj, UICursor *&cursor) const;
    virtual bool overrideDoubleClick(const UIWidget &viewer) const;
};

#endif
