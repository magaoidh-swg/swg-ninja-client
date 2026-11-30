// UIRenderState.h -- the two pieces of process-wide state the UI render pass shares between widgets and the text styles.
#ifndef SWG_CLIENT_UI_UIRENDERSTATE_H
#define SWG_CLIENT_UI_UIRENDERSTATE_H

#include "UITypes.h"

namespace UIRenderState
{
    float GetTextOpacityRelativeMin();
    void SetTextOpacityRelativeMin(float value);
    bool GetTextEnabled();
    void SetTextEnabled(bool enabled);
    bool GetDropShadowsEnabled();                 // the global byte at (initialised 1; CuiManager::render sets it from the "textDropShadow" debug flag, default 1)
    void SetDropShadowsEnabled(bool enabled);
    bool GetBrightTextShadows();                  // the global byte at (clear until the game option sets it): bright text always gets a shadow
    void SetBrightTextShadows(bool enabled);
    UIPoint GetShadowOffset();                    // the globals (initialised from UIPoint::one)
    void SetShadowOffset(const UIPoint &offset);
}

#endif
