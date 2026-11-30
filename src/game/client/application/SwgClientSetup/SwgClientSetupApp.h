// SwgClientSetupApp.h -- the application object of SwgClientSetup (CWinApp subclass SwgClientSetupApp, vtable, global).
//
// The original's only override with behaviour is InitInstance, which does all the work and returns FALSE, so MFC never runs a
// message loop. Flow:
//   1. single instance: semaphore "SwgClientSetupInstanceRunning" (string 1103 when it exists)
//   2. crash dumps (Reporting::processCrashDumps), hardware detection (HardwareInfo::detect)
//   3. Options::load(locale from the command line), SetThreadLocale(0x411 for Japanese, else 0x409), ParseCommandLine
//   4. no parameters: the options editor (SwgClientSetupDlg); OK saves options.cfg (string 1111 when it cannot be written); without
//      Direct3D string 1112 is shown instead
//   5. parameters (launcher): station parameter warning (string 93, Yes/No), DirectX 9.0c check, known-bad driver warnings (MessageBox2),
//      first-run wizard when SendHardwareInformation is missing, Options::save, hardware survey, minimum-requirements warning (at most three
//      times), CreateProcess("SwgClient_r.exe", "SwgClient_r.exe <command line>") (string 1114 on failure)
#ifndef SWG_CLIENT_SETUP_SWG_CLIENT_SETUP_APP_H
#define SWG_CLIENT_SETUP_SWG_CLIENT_SETUP_APP_H

#include <string>

class SwgClientSetupApp
{
public:
    SwgClientSetupApp(const std::wstring &commandLine, int argc, wchar_t **argv);
    bool initInstance();

private:
    void runEditor();
    void runLauncher(int missingStationParameters);
    std::wstring m_commandLine;   // CWinApp::m_lpCmdLine
    int m_argc;
    wchar_t **m_argv;
    void *m_instanceSemaphore;
};

#endif
