// CuiDialogsUtil.h -- small helpers shared by the generic dialogs.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIDIALOGSUTIL_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIDIALOGSUTIL_H

#include "CuiTextUtils.h"
#include "UIString.h"
#include "UIText.h"

#include <cstdio>
#include <string>

namespace CuiDialogsUtil
{
    // UIText::Clear: a pre-localized text is emptied through SetLocalText, any other through SetText
    using CuiTextUtils::clearText;

    // UIText::SizeToContent: the widget takes the size of its laid-out text plus the margins (1 pixel of width)
    inline void sizeTextToContent(UIText &text)
    {
        const UISize &textSize = text.GetTextSize();
        const UIRect &margin = text.GetMargin();
        text.SetSize(UISize(textSize.x + margin.right + 1 + margin.left, textSize.y + margin.bottom + margin.top));
    }

    // itoa with radix 10
    inline std::string itoa10(int value)
    {
        char buffer[34];
        std::snprintf(buffer, sizeof(buffer), "%d", value);
        return std::string(buffer);
    }
}

#endif
