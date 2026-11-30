// CombatHudUiUtil.h -- the few UI widget helpers the combat HUD screens call that the UI library does not expose (all of them small UIWidget / UIText members
// of the original that no earlier package needed).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDUIUTIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDUIUTIL_H

#include "UIText.h"
#include "UITextStyle.h"
#include "UIWidget.h"

#include <vector>

namespace CombatHudUi
{
    // replaces the text by the empty string (SetLocalText when the text is pre-localized, SetText otherwise)
    inline void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    // sizes a text widget to its text: the text is laid out to (maximum width - left and right margin), the widget becomes
    // (text width + margins + 1) x (text height + margins).  Nothing happens without a text style.
    inline void sizeToContent(UIText &text)
    {
        UITextStyle *const style = text.GetTextStyle();
        if (!style)
            return;
        text.GetTextSize();                                    // makes the working text current (BuildWorkingText)
        const UIRect &margin = text.GetMargin();
        const int width = static_cast<int>(text.GetMaximumSize().x) - margin.right - margin.left;
        int textWidth = 0;
        int textHeight = 0;
        std::vector<const char16_t *> starts;
        std::vector<int> widths;
        style->LayoutText(text.GetWorkingText(), static_cast<int>(text.GetMaxLines()), width, textWidth, textHeight, &starts, &widths, true, true, false);
        text.SetSize(UISize(textWidth + margin.right + 1 + margin.left, textHeight + margin.bottom + margin.top));
    }

    // scrolls a widget so that the end of its scroll extent is visible
    inline void scrollToBottom(UIWidget &widget)
    {
        UISize extent(0, 0);
        widget.GetScrollExtent(extent);
        widget.SetScrollLocation(UIPoint(0, extent.y - widget.GetSize().y));
    }
}

#endif
