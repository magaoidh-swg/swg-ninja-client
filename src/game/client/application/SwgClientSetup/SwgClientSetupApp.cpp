// SwgClientSetupApp.cpp -- see SwgClientSetupApp.h.
#include "SwgClientSetupApp.h"

#include "ClientRegistry.h"
#include "CommandLine.h"
#include "HardwareInfo.h"
#include "LaunchChecks.h"
#include "Options.h"
#include "Reporting.h"
#include "SetupDialogs.h"
#include "SetupMainDialog.h"
#include "SetupStrings.h"
#include "SetupText.h"
#include "SetupUi.h"

#include <commctrl.h>
#include <cstdlib>
#include <ctime>
#include <cwchar>

SwgClientSetupApp::SwgClientSetupApp(const std::wstring &commandLine, int argc, wchar_t **argv)
    : m_commandLine(commandLine), m_argc(argc), m_argv(argv), m_instanceSemaphore(nullptr)
{
}

bool SwgClientSetupApp::initInstance()
{
    ClientRegistry::setMessageBoxKeyName(ClientRegistry::getKeyName());
    // (AfxEnableControlContainer: no ActiveX controls are used)

    m_instanceSemaphore = CreateSemaphoreW(nullptr, 0, 1, L"SwgClientSetupInstanceRunning");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        MessageBoxW(nullptr, SetupStrings::load(1103).c_str(), nullptr, MB_ICONHAND);
        return false;
    }

    {
        DialogProgress progress;
        Reporting::processCrashDumps(&progress, static_cast<int64_t>(_time64(nullptr)));
    }
    HardwareInfo::detect();

    const int localeIndex = CommandLine::getLocaleIndex(m_commandLine);
    Options::load(localeIndex);
    SetThreadLocale(localeIndex == 1 ? 0x411 : 0x409);

    CommandLineInfo2 commandLineInfo;
    commandLineInfo.parseCommandLine(m_argc, m_argv);
    if (commandLineInfo.getNumberOfParameters() < 1)
        runEditor();
    else
        runLauncher(commandLineInfo.getMissingStationParameters());
    return false;
}

void SwgClientSetupApp::runEditor()
{
    if (!HardwareInfo::isDirect3dPresent())
    {
        SetupUi::messageBox(SetupStrings::load(1112), MB_OK);
        return;
    }
    {
        SwgClientSetupDlg dialog;
        if (dialog.doModal(nullptr) == IDOK && !Options::save())
            SetupUi::messageBox(SetupText::format(SetupStrings::load(1111).c_str(), Options::getFileName()), MB_OK);
        SetupUi::setMainWindow(nullptr);
    }
    if (m_instanceSemaphore)
        CloseHandle(m_instanceSemaphore);
}

void SwgClientSetupApp::runLauncher(int missingStationParameters)
{
    if (missingStationParameters != 0)
    {
        OutputDebugStringW((L"SwgClientSetup command line: " + m_commandLine + L"\n").c_str());
        if (MessageBoxW(nullptr, SetupStrings::load(93).c_str(), nullptr, MB_YESNO | MB_ICONEXCLAMATION) == IDNO)
            return;
    }

    if (LaunchChecks::isDirectXTooOld(HardwareInfo::getDirectXMajorVersion(), HardwareInfo::getDirectXVersionLetter()))
    {
        MessageBox2 box(LaunchChecks::getDirectXTooOldMessage(HardwareInfo::getDirectXVersion()));
        box.setOkText(L"Quit");
        box.setCancelText(L"");
        box.setWebPage(L"Go to web page", L"http://starwarsgalaxies.station.sony.com/content.jsp?page=Directx%20Upgrade");
        box.doModal(nullptr);
        return;
    }

    const LaunchChecks::DriverWarning warning =
        LaunchChecks::getDriverWarning(HardwareInfo::getVideoVendorId(), HardwareInfo::getVideoDeviceId(), HardwareInfo::getVideoDriverBuild());
    if (warning != LaunchChecks::DW_none)
    {
        const LaunchChecks::DriverWarningText text = LaunchChecks::getDriverWarningText(warning);
        MessageBox2 box(SetupText::fromUtf8(text.message));
        box.setOkText(L"Continue");
        box.setCancelText(L"Quit");
        box.setWebPage(L"Go to web page", SetupText::fromUtf8(text.url));
        box.setDoNotShowAgain(L"Do not show this warning again", SetupText::fromUtf8(text.registryValue));
        if (box.doModal(nullptr) == IDCANCEL)
            return;
    }

    if (!ClientRegistry::hasValue(L"SendHardwareInformation"))
        runCrashLogWizard();
    Options::save();
    Reporting::sendHardwareInformation(m_commandLine);

    const int memory = HardwareInfo::getPhysicalMemorySize();
    const int cpu = HardwareInfo::getCpuSpeed();
    const int video = HardwareInfo::getVideoMemorySize();
    if (LaunchChecks::isBelowRecommended(memory, cpu, video))
    {
        const unsigned long count = ClientRegistry::getValue(L"MachineRequirementsDisplayCount");
        if (static_cast<int>(count) < 3)
        {
            const bool belowMinimum = LaunchChecks::isBelowMinimum(CommandLine::getGameFeaturesBit4(m_commandLine), memory, cpu, video);
            const std::wstring message = LaunchChecks::getRequirementsMessage(belowMinimum, memory, cpu, video, count);
            ClientRegistry::setValue(L"MachineRequirementsDisplayCount", count + 1);
            SetupUi::messageBox(message, MB_ICONHAND);
        }
    }
    else
        ClientRegistry::setValue(L"MachineRequirementsDisplayCount", 0);

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    std::wstring commandLine = SetupText::format(L"%s %s", L"SwgClient_r.exe", m_commandLine.c_str());
    if (!CreateProcessW(L"SwgClient_r.exe", &commandLine[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
        SetupUi::messageBox(SetupText::format(SetupStrings::load(1114).c_str(), L"SwgClient_r.exe"), MB_ICONHAND);
    if (m_instanceSemaphore)
        CloseHandle(m_instanceSemaphore);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR commandLine, int)
{
    SetupStrings::setResourceModule(instance);
    INITCOMMONCONTROLSEX controls = { sizeof(INITCOMMONCONTROLSEX), ICC_TAB_CLASSES | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&controls);
    SwgClientSetupApp app(commandLine ? commandLine : L"", __argc, __wargv);
    app.initInstance();
    return 0;
}
