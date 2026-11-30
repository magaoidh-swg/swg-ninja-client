// UIClipboard.h -- the text clipboard of the UI text boxes: the Windows clipboard (CF_UNICODETEXT).
#ifndef SWG_CLIENT_UI_UICLIPBOARD_H
#define SWG_CLIENT_UI_UICLIPBOARD_H

#include "UIString.h"

class UIClipboard
{
public:
    static UIClipboard &gUIClipboard();   // the lazily created singleton

    void SetText(const UIString &text);
    void GetText(UIString &out) const;
    void EraseText();

    // test seam: when set, SetText / GetText use this string instead of the Windows clipboard (never set by the game)
    static void SetTestStorage(UIString *storage);

private:
    UIClipboard() {}
    UIString mText;
};

#endif
