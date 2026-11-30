// ServiceUiUtil.h -- the small widget helpers the help screens of this library share.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SERVICEUIUTIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SERVICEUIUTIL_H

#include "UIString.h"
#include "UIText.h"

class UIPage;

namespace ServiceUiUtil
{
    // UIText::Clear: a pre-localized text is emptied through SetLocalText, any other through SetText
    inline void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    // UIText::AppendLocalText, 959 bytes, not part of the UI library: the local text grows by `text`.  A text whose layout is already dirty (flag 1) is only
    // appended to; any other is appended to and its new tail laid out incrementally (working text, the caret / line tables shifted).  Here the whole text is set
    // again (SetLocalText), which marks the layout dirty and gives the same final layout -- the incremental update itself is not reconstructed.
    inline void appendLocalText(UIText &widget, const UIString &text)
    {
        UIString combined = widget.GetLocalText();
        combined += text;
        widget.SetLocalText(combined);
    }

    // the common start of the "report a player" buttons (see ServiceUiUtil.cpp): false, after an info box, without a connection to the customer service server or when
    // the player has as many tickets as the server allows
    bool checkCanReportHarassment();

    // the start of the windows' create functions: a copy of the page at `path` (a UIPage) below `root` becomes the top child of `root`, is
    // linked and centred; null when the page does not exist
    UIPage *createWindowPage(UIPage &root, const char *path);
}

#endif
