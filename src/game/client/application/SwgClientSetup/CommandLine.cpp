// CommandLine.cpp -- see CommandLine.h.
#include "CommandLine.h"

#include "SetupText.h"

#include <cwchar>

namespace
{
    // the value after "<key>" up to the next blank
    bool findValue(const std::wstring &commandLine, const wchar_t *key, std::wstring &value)
    {
        const int position = SetupText::find(commandLine, key);
        if (position == -1)
            return false;
        const int equals = SetupText::find(commandLine, L"=", position);
        value = SetupText::right(commandLine, static_cast<int>(commandLine.size()) - equals - 1);
        const int blank = SetupText::find(value, L" ");
        if (blank != -1)
            value = SetupText::left(value, blank);
        return true;
    }
}

CommandLineInfo2::CommandLineInfo2() : m_numberOfParameters(0), m_missingStationParameters(5), m_debugExitPoll(false)
{
}

void CommandLineInfo2::parseParam(const wchar_t *param, bool, bool)
{
    if (!std::wcsstr(param, L"locale"))
        ++m_numberOfParameters;
    if (std::wcsstr(param, L"Station"))
        --m_missingStationParameters;
    if (std::wcsstr(param, L"sessionId"))
        --m_missingStationParameters;
    if (std::wcsstr(param, L"stationId"))
        --m_missingStationParameters;
    if (std::wcsstr(param, L"subscriptionFeatures"))
        --m_missingStationParameters;
    if (std::wcsstr(param, L"gameFeatures"))
        --m_missingStationParameters;
    m_debugExitPoll = m_debugExitPoll || std::wcsstr(param, L"debugExitPoll") != nullptr;
}

void CommandLineInfo2::parseCommandLine(int argc, wchar_t **argv)
{
    for (int i = 1; i < argc; ++i)
    {
        const wchar_t *param = argv[i];
        bool flag = false;
        if (param[0] == L'-' || param[0] == L'/')
        {
            flag = true;
            ++param;
        }
        parseParam(param, flag, i == argc - 1);
    }
}

namespace CommandLine
{

int getLocaleIndex(const std::wstring &commandLine)
{
    std::wstring value;
    if (!findValue(commandLine, L"locale=", value))
        return 0;
    return std::wcsncmp(value.c_str(), L"ja", 2) == 0 ? 1 : 0;
}

bool getGameFeaturesBit4(const std::wstring &commandLine)
{
    std::wstring value;
    if (!findValue(commandLine, L"gameFeatures=", value))
        return false;
    return ((SetupText::toInt(value) >> 4) & 1) != 0;
}

std::wstring getStationId(const std::wstring &commandLine)
{
    std::wstring value;
    if (!findValue(commandLine, L"stationId=", value))
        return L"0";
    return value;
}

}
