// CuiUtils.h -- clientUserInterface string <-> value helpers (vectors, colours, dates and durations).
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUIUTILS_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUIUTILS_H

#include "UITypes.h"
#include "Unicode.h"

#include <cstdint>
#include <ctime>

namespace CuiUtils
{
    struct Vector3 { float x, y, z; };
    struct Vector2 { float x, y; };
    struct VectorArgb { float a, r, g, b; };

    bool ParseVector(const Unicode::String &str, Vector3 &v);             // "x,y,z"; false when fewer than two commas
    bool ParseVector2d(const Unicode::String &str, Vector2 &v);           // "x,y"
    bool ParseVectorArgb(const Unicode::String &str, VectorArgb &v);      // "#RRGGBB" (UIUtils::ParseColor) -> a r g b in 0..1
    bool FormatVector2d(Unicode::String &str, const Vector2 &v);          // "%g,%g"
    bool FormatVector(Unicode::String &str, const Vector3 &v);            // "%g,%g,%g"
    bool FormatVectorArgb(Unicode::String &str, const VectorArgb &v);     // UIUtils::FormatColor of the truncated components * 255

    UIColor convertColor(uint32_t packedArgb);
    uint32_t convertColor(const UIColor &color);
    UIColor convertColor(const VectorArgb &v);                            // components * 255 truncated; same bytes in r g b a order

    bool FormatDate(Unicode::String &str, time_t seconds);                // ctime without the trailing newline (replaces the string)
    // appends to str
    bool FormatTimeDuration(Unicode::String &str, time_t secs, bool showDays, bool showHours, bool showMins, bool showSecs, bool shortHand);
    time_t GetSystemSeconds();                                            // time(0)
    time_t GetTimeZoneDifferenceFromUTC();                                // _ftime timezone (minutes) * 60
}

#endif
