// CommandLine.h -- command-line handling of SwgClientSetup (SWGEmu_Setup.exe 0.0.171.845).
//
// Without parameters the tool is the options editor (LaunchPad's "Options" button). With parameters it is the client launcher: LaunchPad passes
// the client's command line (station, sessionId, stationId, subscriptionFeatures, gameFeatures, locale, ...); the tool checks the machine,
// rewrites options.cfg and starts "SwgClient_r.exe <the same command line>".
//
// CCommandLineInfo2 overrides only ParseParam; MFC's CWinApp::ParseCommandLine calls it for every argument after the
// program name with the leading '-' or '/' of a flag removed. The original never looks at bFlag / bLast.
#ifndef SWG_CLIENT_SETUP_COMMAND_LINE_H
#define SWG_CLIENT_SETUP_COMMAND_LINE_H

#include <string>

class CommandLineInfo2
{
public:
    CommandLineInfo2();
    void parseParam(const wchar_t *param, bool flag, bool last);
    void parseCommandLine(int argc, wchar_t **argv);                       // CWinApp::ParseCommandLine (MFC, re-implemented)

    int getNumberOfParameters() const { return m_numberOfParameters; }     // +0x24: parameters that do not contain "locale"
    int getMissingStationParameters() const { return m_missingStationParameters; }   // +0x28: 5 minus the Station/sessionId/... parameters seen
    bool getDebugExitPoll() const { return m_debugExitPoll; }             // +0x2C

private:
    int m_numberOfParameters;
    int m_missingStationParameters;
    bool m_debugExitPoll;
};

namespace CommandLine
{
    // values taken from the raw command line (CWinApp::m_lpCmdLine) by searching "<name>=" and cutting at the next blank
    int getLocaleIndex(const std::wstring &commandLine);       // 1 when locale= starts with "ja", else 0
    bool getGameFeaturesBit4(const std::wstring &commandLine); // bit 4 of gameFeatures= (false when missing)
    std::wstring getStationId(const std::wstring &commandLine);   // "0" when missing
}

#endif
