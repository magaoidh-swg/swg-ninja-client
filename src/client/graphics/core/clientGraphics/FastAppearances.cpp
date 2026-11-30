// FastAppearances.cpp -- see FastAppearances.h.
#include "clientGraphics/FastAppearances.h"

#include <cstring>
#include <vector>

namespace
{
    bool s_on = false;
    bool s_configured = false;                     // the last setOn (the configuration); the measurement's windows switch only within it

    bool s_lightsKnown = false;
    std::vector<const Light *> s_lights;           // the pointers the plugin holds (the last setLights made)

    bool s_alphaFadeKnown = false;
    bool s_alphaFadeEnabled = false;               // the last setAlphaFadeOpacity made
    float s_alphaFadeOpacity = 1.0f;

    FastAppearances::Statistics s_statistics;
}

bool FastAppearances::isOn() { return s_on; }

void FastAppearances::setOn(bool on)
{
    s_configured = on;
    s_on = on;
    forget();
    s_statistics = Statistics();
}

void FastAppearances::setOnForMeasurement(bool on)
{
    s_on = on && s_configured;
    forget();
    s_statistics = Statistics();
}

void FastAppearances::forget()
{
    s_lightsKnown = false;
    s_lights.clear();
    s_alphaFadeKnown = false;
}

bool FastAppearances::lightsAlreadySet(const Light *const *lights, size_t count)
{
    if (s_lightsKnown && s_lights.size() == count && (count == 0 || std::memcmp(s_lights.data(), lights, count * sizeof(const Light *)) == 0))
    {
        ++s_statistics.lightCallsSkipped;
        return true;
    }
    s_lights.assign(lights, lights + count);
    s_lightsKnown = true;
    ++s_statistics.lightCallsMade;
    return false;
}

bool FastAppearances::alphaFadeAlreadySet(bool enabled, float opacity)
{
    // the plugin's own test: `enabled != flag`, `opacity != stored opacity` -- floats compared as floats (+0 == -0, a NaN never equal)
    if (s_alphaFadeKnown && enabled == s_alphaFadeEnabled && opacity == s_alphaFadeOpacity)
    {
        ++s_statistics.alphaFadeCallsSkipped;
        return true;
    }
    s_alphaFadeKnown = true;
    s_alphaFadeEnabled = enabled;
    s_alphaFadeOpacity = opacity;
    ++s_statistics.alphaFadeCallsMade;
    return false;
}

FastAppearances::Statistics FastAppearances::getStatistics() { return s_statistics; }
