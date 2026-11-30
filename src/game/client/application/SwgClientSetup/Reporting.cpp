// Reporting.cpp -- see Reporting.h.
#include "Reporting.h"

#include "ClientRegistry.h"
#include "CommandLine.h"
#include "HardwareInfo.h"
#include "Options.h"
#include "SetupLog.h"
#include "SetupStrings.h"
#include "SetupText.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cerrno>
#include <ctime>
#include <io.h>
#include <sys/stat.h>

namespace Reporting
{

const char *getMailAddress()
{
    return "swgbetatestcrashes@soe.sony.com";
}

std::vector<std::string> buildMailArguments(const std::string &to, const std::string &from, const std::string &subject, const std::string &body,
                                            const std::vector<std::string> &attachments)
{
    std::vector<std::string> argv;
    argv.reserve(13 + 2 * attachments.size());
    argv.push_back("blat");
    argv.push_back("-to");
    argv.push_back(to);
    argv.push_back("-subject");
    argv.push_back(subject);
    argv.push_back("-smtphost");
    argv.push_back("mail.station.sony.com");
    argv.push_back("-port");
    argv.push_back("2525");
    argv.push_back("-f");
    argv.push_back(from);
    argv.push_back("-body");
    argv.push_back(body);
    for (const std::string &attachment : attachments)
    {
        argv.push_back("-attach");
        argv.push_back(attachment);
    }
    return argv;
}

void sendMail(const std::string &to, const std::string &from, const std::string &subject, const std::string &body,
              const std::vector<std::string> &attachments)
{
    const std::vector<std::string> argv = buildMailArguments(to, from, subject, body, attachments);
    std::string summary;
    for (size_t i = 1; i < argv.size(); ++i)
    {
        if (argv[i - 1] == "-body")
            summary += "<" + std::to_string(argv[i].size()) + " bytes>";
        else
            summary += argv[i];
        summary += ' ';
    }
    SETUP_UNIMPLEMENTED("Blat SMTP transport (statically linked Blat 1.9.4; the SOE mail host no longer exists)", summary.c_str());
}

std::wstring getVersionField(const std::wstring &name)
{
    const int first = SetupText::find(name, L'-', 0) + 1;
    return SetupText::mid(name, first, SetupText::reverseFind(name, L'-') - first);
}

int getMajorVersion(const std::wstring &name)
{
    const std::wstring field = getVersionField(name);
    return SetupText::toInt(SetupText::mid(field, 0, SetupText::find(field, L'.', 0)));
}

int getMinorVersion(const std::wstring &name)
{
    const std::wstring field = getVersionField(name);
    return SetupText::toInt(SetupText::mid(field, SetupText::find(field, L'.', 0) + 1));
}

bool shouldSendCrash(const std::wstring &name)
{
    const int major = getMajorVersion(name);
    const int minor = getMinorVersion(name);
    return major > 99999 || (major == 0 && minor > 99999);
}

std::wstring getCrashSubject(const std::wstring &name)
{
    return L"automated crash dump " + name;
}

std::wstring readCrashBody(const std::wstring &name)
{
    SetupText::TextFile file;
    if (!file.open(name + L".txt", SetupText::TextFile::Read))
        return L"automated crash dump\n\nunknown: FATAL 00000000: minidump from options program\n";
    std::wstring body;
    std::wstring line;
    while (file.readString(line))
        body += line + L"\n";
    return body;
}

std::wstring readCrashSummary(const std::wstring &name)
{
    std::wstring result;
    SetupText::TextFile file;
    if (file.open(name + L".txt", SetupText::TextFile::Read))
    {
        std::wstring line;
        while (file.readString(line))
        {
            if (SetupText::find(line, L"Exception") != -1 || SetupText::find(line, L"FATAL") != -1)
            {
                result += line;
                break;
            }
        }
    }
    if (result.empty())
        result = L"unknown";
    return result;
}

std::wstring getMinidumpAttachment(const std::wstring &name)
{
    return SetupText::fileExists(name + L".mdmp") ? name + L".mdmp" : std::wstring();
}

std::wstring getLogAttachment(const std::wstring &name)
{
    return SetupText::fileExists(name + L".log") ? name + L".log" : std::wstring();
}

std::wstring formatTime(int64_t time, const wchar_t *format)
{
    if (!format)
        return std::wstring();
    wchar_t buffer[128];
    struct tm local;
    const __time64_t value = time;
    if (_localtime64_s(&local, &value) != 0 || wcsftime(buffer, 128, format, &local) == 0)
        buffer[0] = 0;
    return std::wstring(buffer);
}

void deleteFile(const char *path)
{
    if (_unlink(path) == -1 && errno == EACCES)
    {
        _chmod(path, _S_IWRITE);
        _unlink(path);
    }
}

std::vector<std::wstring> findCrashDumps()
{
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW found;
    const HANDLE find = FindFirstFileW(L"SwgClient_?.exe-*.*", &found);
    if (find == INVALID_HANDLE_VALUE)
        return names;
    do
    {
        const std::wstring fileName = found.cFileName;
        if (fileName == L"." || fileName == L"..")
            continue;
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 || (found.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE) == 0)
            continue;
        const std::wstring base = SetupText::left(fileName, SetupText::reverseFind(fileName, L'.'));
        if (std::find(names.begin(), names.end(), base) == names.end())
            names.push_back(base);
    } while (FindNextFileW(find, &found));
    FindClose(find);
    return names;
}

void processCrashDumps(CrashUi *ui, int64_t now)
{
    const std::vector<std::wstring> names = findCrashDumps();
    if (names.empty())
        return;

    const bool send = ClientRegistry::getSendCrashLogs();
    if (send)
    {
        if (ui)
        {
            ui->beginProgress(static_cast<int>(names.size()));
            ui->setProgressText(SetupText::format(L"Sending %i log(s)...", static_cast<int>(names.size())));
        }
        for (const std::wstring &name : names)
        {
            std::vector<std::string> attachments;
            const std::wstring minidump = getMinidumpAttachment(name);
            if (!minidump.empty())
                attachments.push_back(SetupText::toAnsi(minidump));
            const std::wstring log = getLogAttachment(name);
            if (!log.empty())
                attachments.push_back(SetupText::toAnsi(log));
            if (shouldSendCrash(name))
                sendMail(getMailAddress(), getMailAddress(), SetupText::toAnsi(getCrashSubject(name)), SetupText::toAnsi(readCrashBody(name)), attachments);
            if (ui && ui->stepAndCheckCancel())
                break;
        }
        if (ui)
            ui->endProgress();
    }

    SetupText::TextFile minidumpLog;
    if (minidumpLog.open(L"minidump.log", SetupText::TextFile::Append))
    {
        minidumpLog.writeString(formatTime(now, L"-- %Y-%m-%d %H:%M ") + (send ? L"sent" : L"not sent") + L'\n');
        for (const std::wstring &name : names)
        {
            minidumpLog.writeString(name + L".txt " + readCrashSummary(name) + L'\n');
            const std::string ansiName = SetupText::toAnsi(name);
            deleteFile((ansiName + ".txt").c_str());
            deleteFile((ansiName + ".mdmp").c_str());
            deleteFile((ansiName + ".log").c_str());
        }
        minidumpLog.writeString(L"\n");
    }
    minidumpLog.close();
    if (ui)
        ui->showCrashMessage(SetupStrings::load(1109));
}

void sendHardwareInformation(const std::wstring &commandLine)
{
    if (ClientRegistry::getSendHardwareInformation())
    {
        const unsigned long previous = ClientRegistry::getValue(L"HardwareInformationCrc");
        const std::wstring description = HardwareInfo::getHardwareInformationText() + Options::getUserInformationText();
        const uint32_t crc = HardwareInfo::crc32(SetupText::toAnsi(description).c_str());
        if (crc != previous)
        {
            const std::wstring stationId = CommandLine::getStationId(commandLine);
            ClientRegistry::setValue(L"HardwareInformationCrc", crc);
            const std::wstring subject = L"machine description from " + stationId;
            sendMail(getMailAddress(), getMailAddress(), SetupText::toAnsi(subject), SetupText::toAnsi(description), std::vector<std::string>());
        }
    }
    // the second checksum is taken over the hardware text alone, so with the survey enabled the stored value alternates and the description
    // is mailed on every start (original behaviour)
    const unsigned long previous = ClientRegistry::getValue(L"HardwareInformationCrc");
    const uint32_t crc = HardwareInfo::crc32(SetupText::toAnsi(HardwareInfo::getHardwareInformationText()).c_str());
    if (crc != previous)
    {
        ClientRegistry::setValue(L"HardwareInformationCrc", crc);
        ClientRegistry::setValue(L"MachineRequirementsDisplayCount", 0);
    }
}

}
