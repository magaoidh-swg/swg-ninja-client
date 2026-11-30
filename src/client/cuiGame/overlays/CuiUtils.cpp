// CuiUtils.cpp -- see CuiUtils.h.
#include "CuiUtils.h"

#include "CuiStringIdsOverlays.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/timeb.h>

namespace
{
    // the bytes of UIColor (r, g, b, a) written by the machine code's four fmul-by-255 / __ftol sequences (the low byte of the truncated value)
    unsigned char component(float v)
    {
        return static_cast<unsigned char>(static_cast<int>(static_cast<double>(v) * 255.0f));
    }

    const time_t secsPerMinute = 60;
    const time_t secsPerHour = secsPerMinute * 60;
    const time_t secsPerDay = secsPerHour * 24;
}

// The original finds the first two commas (std::find over the wide characters, positions counted in characters), converts the three pieces with
// atof and stores floats.  Its third piece is `substr(commas[1] + 1, commas[2])` where commas[2] is never written (an uninitialised stack slot of the
// original); the reconstruction takes the rest of the string, which atof reads up to the first character that is not part of the number.
bool CuiUtils::ParseVector(const Unicode::String &str, Vector3 &v)
{
    size_t commas[2];
    size_t pos = 0;
    for (int i = 0; i < 2; ++i)
    {
        size_t found = Unicode::String::npos;
        if (pos < str.size())
        {
            const size_t at = str.find(static_cast<Unicode::unicode_char_t>(','), pos);
            found = at;
        }
        if (found == Unicode::String::npos)
            return false;
        commas[i] = found;
        pos = found + 1;
    }
    const std::string narrow = Unicode::wideToNarrow(str);
    v.x = static_cast<float>(UIUtils::CrtAtof(narrow.substr(0, commas[0]).c_str()));
    v.y = static_cast<float>(UIUtils::CrtAtof(narrow.substr(commas[0] + 1, commas[1]).c_str()));
    v.z = static_cast<float>(UIUtils::CrtAtof(narrow.substr(commas[1] + 1).c_str()));
    return true;
}

// the same with one comma; the second piece is `substr(commas[0] + 1, commas[1])` and commas[1] is again never written, so it is the rest of the string
bool CuiUtils::ParseVector2d(const Unicode::String &str, Vector2 &v)
{
    size_t comma = Unicode::String::npos;
    if (!str.empty())
        comma = str.find(static_cast<Unicode::unicode_char_t>(','), 0);
    if (comma == Unicode::String::npos)
        return false;
    const std::string narrow = Unicode::wideToNarrow(str);
    v.x = static_cast<float>(UIUtils::CrtAtof(narrow.substr(0, comma).c_str()));
    v.y = static_cast<float>(UIUtils::CrtAtof(narrow.substr(comma + 1).c_str()));
    return true;
}

bool CuiUtils::ParseVectorArgb(const Unicode::String &str, VectorArgb &v)
{
    UIColor color;
    if (!UIUtils::ParseColor(str, color))
        return false;
    const float scale = 0.003921569f;   // the float
    v.a = static_cast<float>(color.a) * scale;
    v.r = static_cast<float>(color.r) * scale;
    v.g = static_cast<float>(color.g) * scale;
    v.b = static_cast<float>(color.b) * scale;
    return true;
}

bool CuiUtils::FormatVector2d(Unicode::String &str, const Vector2 &v)
{
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%g,%g", static_cast<double>(v.x), static_cast<double>(v.y));
    str = Unicode::narrowToWide(buffer);
    return true;
}

bool CuiUtils::FormatVector(Unicode::String &str, const Vector3 &v)
{
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%g,%g,%g", static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z));
    str = Unicode::narrowToWide(buffer);
    return true;
}

bool CuiUtils::FormatVectorArgb(Unicode::String &str, const VectorArgb &v)
{
    UIColor color(component(v.r), component(v.g), component(v.b), component(v.a));
    return UIUtils::FormatColor(str, color);
}

// the bytes (b, g, r, a) of the packed dword become the UIColor bytes (r, g, b, a)
UIColor CuiUtils::convertColor(uint32_t packedArgb)
{
    return UIColor(static_cast<unsigned char>((packedArgb >> 16) & 0xff), static_cast<unsigned char>((packedArgb >> 8) & 0xff), static_cast<unsigned char>(packedArgb & 0xff),
                   static_cast<unsigned char>((packedArgb >> 24) & 0xff));
}

// the packed dword a << 24 | r << 16 | g << 8 | b (the value a PackedArgb holds)
uint32_t CuiUtils::convertColor(const UIColor &color)
{
    return (((static_cast<uint32_t>(color.a) << 8 | color.r) << 8 | color.g) << 8) | color.b;
}

UIColor CuiUtils::convertColor(const VectorArgb &v)
{
    return UIColor(component(v.r), component(v.g), component(v.b), component(v.a));
}

bool CuiUtils::FormatDate(Unicode::String &str, time_t seconds)
{
    const time_t copy = seconds;
    const char *text = std::ctime(&copy);
    std::string raw(text ? text : "");
    if (!raw.empty())
        raw.erase(raw.size() - 1);
    str = Unicode::narrowToWide(raw);
    return true;
}

bool CuiUtils::FormatTimeDuration(Unicode::String &str, time_t secs, bool showDays, bool showHours, bool showMins, bool showSecs, bool shortHand)
{
    time_t days = 0;
    time_t hours = 0;
    time_t mins = 0;
    if (showDays)
    {
        days = secs / secsPerDay;
        if (days != 0)
            secs %= secsPerDay;
    }
    if (showHours)
    {
        hours = secs / secsPerHour;
        if (hours != 0)
            secs %= secsPerHour;
    }
    if (showMins)
    {
        mins = secs / secsPerMinute;
        if (mins != 0)
            secs %= secsPerMinute;
    }

    Unicode::String number;
    // appends "<number>" followed by the whole token (long form, after a blank) or its first character (short hand)
    struct Piece
    {
        static void add(Unicode::String &out, Unicode::String &tmp, time_t value, const StringId &token, bool shortHandForm, bool separate)
        {
            if (separate && !out.empty())
            {
                if (!shortHandForm)
                    out.push_back(static_cast<Unicode::unicode_char_t>(','));
                out.push_back(static_cast<Unicode::unicode_char_t>(' '));
            }
            UIUtils::FormatInteger(tmp, static_cast<int>(value));
            out.append(tmp);
            const Unicode::String text = token.localize();
            if (shortHandForm)
                out.push_back(text.empty() ? static_cast<Unicode::unicode_char_t>(0) : text[0]);
            else
            {
                out.push_back(static_cast<Unicode::unicode_char_t>(' '));
                out.append(text);
            }
        }
    };

    if (showDays && days != 0)
        Piece::add(str, number, days, CuiStringIdsAvatarUi::token_days(), shortHand, false);
    if (showHours && hours != 0)
        Piece::add(str, number, hours, CuiStringIdsAvatarUi::token_hours(), shortHand, true);
    if (showMins && mins != 0)
        Piece::add(str, number, mins, CuiStringIdsAvatarUi::token_minutes_abbrev(), shortHand, true);
    if ((showSecs || str.empty()) && secs != 0)
        Piece::add(str, number, secs, CuiStringIdsAvatarUi::token_seconds_abbrev(), shortHand, true);
    return true;
}

time_t CuiUtils::GetSystemSeconds()
{
    time_t t = 0;
    time(&t);
    return t;
}

// struct _timeb (_ftime): timezone is in minutes
time_t CuiUtils::GetTimeZoneDifferenceFromUTC()
{
    struct _timeb t;
    _ftime_s(&t);
    return static_cast<time_t>(t.timezone * 60);
}
