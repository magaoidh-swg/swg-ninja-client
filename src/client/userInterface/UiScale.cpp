// UiScale.cpp -- see UiScale.h.  An improvement; the original client has no counterpart.
#include "UiScale.h"

#include "Log.h"

#include <cmath>
#include <cstdio>

namespace
{
    int s_requested = 100;
    int s_applied = 100;
    float s_factor = 1.0f;
    int s_lastWidth = -1, s_lastHeight = -1;
    std::string s_describe;
}

int UiScale::effectivePercent(int requested, int width, int height)
{
    if (requested <= 100 || width <= 0 || height <= 0)
        return requested;
    // the largest whole percent p with interfaceLength(width, p) >= 800 and interfaceLength(height, p) >= 600
    int percent = requested;
    while (percent > 100 && (interfaceLength(width, percent) < cms_minimumInterfaceWidth || interfaceLength(height, percent) < cms_minimumInterfaceHeight))
        --percent;
    return percent;
}

int UiScale::interfaceLength(int pixels, int percent)
{
    if (percent <= 0 || percent == 100)
        return pixels;
    const int length = static_cast<int>(std::floor(static_cast<double>(pixels) * 100.0 / static_cast<double>(percent) + 0.5));
    return length < 1 ? 1 : length;
}

void UiScale::setRequestedPercent(int percent)
{
    s_requested = percent > 0 ? percent : 100;
}

int UiScale::getRequestedPercent()
{
    return s_requested;
}

int UiScale::apply(int width, int height)
{
    const int applied = effectivePercent(s_requested, width, height);
    const bool changed = applied != s_applied || width != s_lastWidth || height != s_lastHeight;
    s_applied = applied;
    s_factor = static_cast<float>(applied) / 100.0f;
    s_lastWidth = width;
    s_lastHeight = height;
    if (changed && (s_requested != 100 || !s_describe.empty()))
    {
        char line[256];
        if (applied == s_requested)
            std::snprintf(line, sizeof(line), "%d %% for the %dx%d render target: the interface's screen is %dx%d", applied, width, height,
                          interfaceLength(width, applied), interfaceLength(height, applied));
        else
            std::snprintf(line, sizeof(line), "%d %% requested, %d %% applied for the %dx%d render target (the interface's screen stays at %dx%d or more): %dx%d",
                          s_requested, applied, width, height, cms_minimumInterfaceWidth, cms_minimumInterfaceHeight, interfaceLength(width, applied),
                          interfaceLength(height, applied));
        s_describe = line;
        Log::write("UiScale ([ClientImprovements] uiScale): %s", s_describe.c_str());
    }
    return applied;
}

int UiScale::getAppliedPercent()
{
    return s_applied;
}

float UiScale::getFactor()
{
    return s_factor;
}

bool UiScale::isActive()
{
    return s_applied != 100;
}

float UiScale::toPixels(float interfaceValue)
{
    return s_applied == 100 ? interfaceValue : interfaceValue * s_factor;
}

// the window pixel under the centre of interface pixel `interfaceValue`
int UiScale::toPixels(int interfaceValue)
{
    if (s_applied == 100)
        return interfaceValue;
    return static_cast<int>(std::floor((static_cast<double>(interfaceValue) + 0.5) * static_cast<double>(s_applied) / 100.0));
}

float UiScale::toInterface(float pixelValue)
{
    return s_applied == 100 ? pixelValue : pixelValue / s_factor;
}

// the interface pixel under the centre of window pixel `pixelValue`
int UiScale::toInterface(int pixelValue)
{
    if (s_applied == 100)
        return pixelValue;
    return static_cast<int>(std::floor((static_cast<double>(pixelValue) + 0.5) * 100.0 / static_cast<double>(s_applied)));
}

int UiScale::edgeToPixels(int interfaceEdge)
{
    if (s_applied == 100)
        return interfaceEdge;
    return static_cast<int>(std::floor(static_cast<double>(interfaceEdge) * static_cast<double>(s_applied) / 100.0 + 0.5));
}

int UiScale::edgeToInterface(int pixelEdge)
{
    if (s_applied == 100)
        return pixelEdge;
    return static_cast<int>(std::floor(static_cast<double>(pixelEdge) * 100.0 / static_cast<double>(s_applied) + 0.5));
}

void UiScale::edgeToPixels(int &left, int &top, int &right, int &bottom)
{
    left = edgeToPixels(left);
    top = edgeToPixels(top);
    right = edgeToPixels(right);
    bottom = edgeToPixels(bottom);
}

const std::string &UiScale::describe()
{
    return s_describe;
}

void UiScale::reset()
{
    s_requested = 100;
    s_applied = 100;
    s_factor = 1.0f;
    s_lastWidth = s_lastHeight = -1;
    s_describe.clear();
}
