// SpaceHudUtil.h -- small helpers shared by the screens of this library (the code the original inlines in every screen).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SPACEHUDUTIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SPACEHUDUTIL_H

#include "CuiMediator.h"
#include "UIBaseObject.h"
#include "UIString.h"
#include "UIText.h"

#include <climits>
#include <cmath>

namespace SpaceHudUtil
{
    // CuiMediator::getCodeDataObject with optional = true, then the caller's IsA test: the member is set only when the object exists and has the type
    template <typename T> T *findOptional(const CuiMediator &mediator, UITypeID id, const char *name, T *&var)
    {
        UIBaseObject *const object = mediator.getCodeDataObject(mediator.getCodeData(), id, name, true);
        if (object && object->IsA(id))
            var = static_cast<T *>(object);
        return var;
    }

    // __ftol: the x87 value truncated toward zero; a value outside the int range gives the integer indefinite 0x80000000
    inline int ftol(double v)
    {
        if (!(v > -2147483649.0 && v < 2147483648.0))
            return INT_MIN;
        return static_cast<int>(v);
    }

    // UIText::Clear: a pre-localized text is emptied through SetLocalText, any other through SetText
    inline void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }
}

#endif
