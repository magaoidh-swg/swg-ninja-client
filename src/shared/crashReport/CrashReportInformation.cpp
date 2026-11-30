// CrashReportInformation.cpp -- see CrashReportInformation.h.
#include "CrashReportInformation.h"

#include "ExitChain.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace
{
    std::vector<std::string> ms_first;       // vector A..01944748: the static lines
    std::vector<std::string> ms_second;      // the lines setLines() installs (they read like the front of vector B)
    std::vector<const char *> ms_dynamic;    // vector B..0194473c: caller owned text
}

void CrashReportInformation::install()
{
    ExitChain::add(&CrashReportInformation::remove, "CrashReportInformation::remove", 0, false);
}

// frees the static copies (last to first) and empties both vectors
void CrashReportInformation::remove()
{
    ms_first.clear();
    ms_second.clear();
    ms_dynamic.clear();
}

// _vsnprintf into 256 bytes, then a copy of the C string (strlen + 1 bytes) appended to vector A
void CrashReportInformation::addStaticText(const char *format, ...)
{
    char buffer[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    buffer[sizeof(buffer) - 1] = '\0';
    ms_first.push_back(buffer);
}

// the pointer, not a copy: the caller keeps writing the text (GameNetwork's "Cluster: ..." / "User: ..." buffers)
void CrashReportInformation::addDynamicText(const char *text)
{
    ms_dynamic.push_back(text);
}

// std::remove of the first entry equal to the pointer (find, then memmove of the tail, end - 1); no match leaves the vector alone
void CrashReportInformation::removeDynamicText(const char *text)
{
    const std::vector<const char *>::iterator it = std::find(ms_dynamic.begin(), ms_dynamic.end(), text);
    if (it != ms_dynamic.end())
        ms_dynamic.erase(it);
}

const char *CrashReportInformation::get(int index)
{
    const int firstCount = static_cast<int>(ms_first.size());
    if (index < firstCount)
        return ms_first[static_cast<size_t>(index)].c_str();
    index -= firstCount;
    const int secondCount = static_cast<int>(ms_second.size());
    if (index < secondCount)
        return ms_second[static_cast<size_t>(index)].c_str();
    index -= secondCount;
    if (index < static_cast<int>(ms_dynamic.size()))
        return ms_dynamic[static_cast<size_t>(index)];
    return 0;
}

void CrashReportInformation::setLines(std::vector<std::string> const &first, std::vector<std::string> const &second)
{
    ms_first = first;
    ms_second = second;
}

void CrashReportInformation::clear()
{
    ms_first.clear();
    ms_second.clear();
    ms_dynamic.clear();
}
