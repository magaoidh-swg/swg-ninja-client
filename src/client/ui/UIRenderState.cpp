// UIRenderState.cpp -- see UIRenderState.h.
#include "UIRenderState.h"

namespace
{
    float s_textOpacityRelativeMin = 0.0f;   // zero-initialised .bss
    bool s_textEnabled = true;
    bool s_dropShadows = true;
    bool s_brightShadows = false;
    UIPoint s_shadowOffset(1, 1);
}

float UIRenderState::GetTextOpacityRelativeMin() { return s_textOpacityRelativeMin; }
void UIRenderState::SetTextOpacityRelativeMin(float value) { s_textOpacityRelativeMin = value; }
bool UIRenderState::GetTextEnabled() { return s_textEnabled; }
void UIRenderState::SetTextEnabled(bool enabled) { s_textEnabled = enabled; }
bool UIRenderState::GetDropShadowsEnabled() { return s_dropShadows; }
void UIRenderState::SetDropShadowsEnabled(bool enabled) { s_dropShadows = enabled; }
bool UIRenderState::GetBrightTextShadows() { return s_brightShadows; }
void UIRenderState::SetBrightTextShadows(bool enabled) { s_brightShadows = enabled; }
UIPoint UIRenderState::GetShadowOffset() { return s_shadowOffset; }
void UIRenderState::SetShadowOffset(const UIPoint &offset) { s_shadowOffset = offset; }
