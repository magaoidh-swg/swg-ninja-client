// UtilityDiag.cpp -- see UtilityDiag.h.
#include "UtilityDiag.h"
#include "Log.h"
#include <cstring>
#include <mutex>

namespace
{
    std::mutex s_lock;
    bool s_recording = false;
    std::vector<std::string> s_warnings;
    std::vector<std::string> s_unimplemented;

    // Fatal.cpp formats "unknown location : <WARNING> <crc %08x>: <message>\n"; keep only <message>.
    std::string stripPrefix(const char *text)
    {
        static const char head[] = "unknown location : WARNING ";
        std::string s(text ? text : "");
        const size_t headLength = sizeof(head) - 1;
        if (s.compare(0, headLength, head) == 0 && s.size() >= headLength + 10 && s[headLength + 8] == ':' && s[headLength + 9] == ' ')
            s.erase(0, headLength + 10);
        if (!s.empty() && s[s.size() - 1] == '\n')
            s.erase(s.size() - 1);
        return s;
    }

    void recordingSink(int flags, const char *text)
    {
        Log::write("%s", text);   // the default sink behaviour
        if (flags != FoundationDebug::RF_warning)
            return;
        std::lock_guard<std::mutex> g(s_lock);
        if (s_recording)
            s_warnings.push_back(stripPrefix(text));
    }
}

void UtilityDiag::unimplemented(const char *what)
{
    FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s", what);
    std::lock_guard<std::mutex> g(s_lock);
    if (s_recording) s_unimplemented.push_back(what);
}

void UtilityDiag::setRecording(bool enable)
{
    std::lock_guard<std::mutex> g(s_lock);
    s_recording = enable;
    s_warnings.clear();
    s_unimplemented.clear();
    FoundationDebug::setReportSink(enable ? &recordingSink : nullptr);
}
const std::vector<std::string> &UtilityDiag::recordedWarnings() { return s_warnings; }
const std::vector<std::string> &UtilityDiag::recordedUnimplemented() { return s_unimplemented; }
unsigned UtilityDiag::warningCount() { return static_cast<unsigned>(FoundationDebug::getWarningCount()); }
void UtilityDiag::resetRecorded()
{
    std::lock_guard<std::mutex> g(s_lock);
    s_warnings.clear();
    s_unimplemented.clear();
}
