// ClientBugReporting.cpp -- see ClientBugReporting.h.
#include "ClientBugReporting.h"

#include "BugReportMailer.h"
#include "ConfigFile.h"
#include "ExitChain.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace
{
    bool        ms_installed;
    int         ms_minidumpProcessId;
    bool        ms_disableToolBugReports;
    std::string ms_emailAddress = "swgtoolbugreports@soe.sony.com";
    std::string ms_fromEmailAddress;
    std::string ms_smtpServer = "monitor.station.sony.com";
    std::string ms_smtpPort = "25";
    std::string ms_crashReporterExeName = "CrashReporter_r.exe";

    const char *const cms_defaultSmtpHost = "mail.station.sony.com";
    const char *const cms_defaultSmtpPort = "2525";
}

void ClientBugReporting::loadConfiguration(const ConfigFile *config)
{
    char userName[0x110] = "";
    DWORD size = 0x10f;
    GetUserNameA(userName, &size);
    std::strncat(userName, "@soe.sony.com", 0x10f);
    std::string const defaultFrom(userName);

    char const *const section = "ClientBugReporting";
    if (config)
    {
        ms_disableToolBugReports = config->getKeyBool(section, "disableToolBugReports", 0, false);
        ms_emailAddress = config->getKeyString(section, "toolBugReportEmailAddress", 0, "swgtoolbugreports@soe.sony.com");
        ms_fromEmailAddress = config->getKeyString(section, "toolBugReportFromEmailAddress", 0, defaultFrom);
        ms_smtpServer = config->getKeyString(section, "toolBugReportSmtpServer", 0, "monitor.station.sony.com");
        ms_smtpPort = config->getKeyString(section, "toolBugReportSmtpPort", 0, "25");
        ms_crashReporterExeName = config->getKeyString(section, "crashReporterExeName", 0, "CrashReporter_r.exe");
    }
    else
    {
        ms_disableToolBugReports = false;
        ms_emailAddress = "swgtoolbugreports@soe.sony.com";
        ms_fromEmailAddress = defaultFrom;
        ms_smtpServer = "monitor.station.sony.com";
        ms_smtpPort = "25";
        ms_crashReporterExeName = "CrashReporter_r.exe";
    }
}

void ClientBugReporting::install()
{
    ExitChain::add(ClientBugReporting::remove, "ClientBugReporting::remove", 0, true);
    ms_installed = true;
}

void ClientBugReporting::remove() { ms_installed = false; }

bool ClientBugReporting::isInstalled() { return ms_installed; }

bool ClientBugReporting::getDisableToolBugReports() { return ms_disableToolBugReports; }
const char *ClientBugReporting::getEmailAddress() { return ms_emailAddress.c_str(); }
const char *ClientBugReporting::getFromEmailAddress() { return ms_fromEmailAddress.c_str(); }
const char *ClientBugReporting::getSmtpServer() { return ms_smtpServer.c_str(); }
const char *ClientBugReporting::getSmtpPort() { return ms_smtpPort.c_str(); }
const char *ClientBugReporting::getCrashReporterExeName() { return ms_crashReporterExeName.c_str(); }

void ClientBugReporting::setMinidumpProcessId(int id) { ms_minidumpProcessId = id; }

std::vector<std::string> ClientBugReporting::findFiles(const char *pattern, unsigned requiredAttributes, unsigned excludedAttributes)
{
    std::vector<std::string> result;
    WIN32_FIND_DATAA data;
    HANDLE const find = FindFirstFileA(pattern, &data);
    if (find == INVALID_HANDLE_VALUE)
        return result;
    do
    {
        if ((excludedAttributes & data.dwFileAttributes) == 0 && (requiredAttributes & data.dwFileAttributes) != 0 && data.cFileName[0] != '.')
            result.push_back(data.cFileName);
    } while (FindNextFileA(find, &data));
    FindClose(find);
    return result;
}

std::vector<std::string> ClientBugReporting::buildMailArguments(const std::string &to, const std::string &from, const std::string &subject,
                                                                const std::string &body, const std::vector<std::string> &attachments,
                                                                bool attachLatestMinidump)
{
    std::vector<std::string> argv;
    argv.push_back("");   // argv[0] is left uninitialised by the original (Blat does not read it)
    argv.push_back("-to");
    argv.push_back(to);
    argv.push_back("-subject");
    argv.push_back(subject);
    argv.push_back("-smtphost");
    argv.push_back(cms_defaultSmtpHost);
    argv.push_back("-port");
    argv.push_back(cms_defaultSmtpPort);
    argv.push_back("-f");
    argv.push_back(from);
    argv.push_back("-body");
    argv.push_back(body);
    for (size_t i = 0; i < attachments.size(); ++i)
    {
        argv.push_back("-attach");
        argv.push_back(attachments[i]);
    }

    if (attachLatestMinidump)
    {
        char number[16];
        _itoa_s(ms_minidumpProcessId, number, sizeof(number), 10);
        std::string const needle = std::string("_") + number + ".mdmp";
        std::vector<std::string> const dumps = findFiles(".\\SwgClient_*.mdmp", 0xffffffffu, 0x10);
        std::string found;
        for (size_t i = 0; i < dumps.size(); ++i)
            if (dumps[i].find(needle) != std::string::npos)
                found = dumps[i];
        if (!found.empty())
        {
            argv.push_back("-attach");
            argv.push_back(found);
        }
    }
    return argv;
}

bool ClientBugReporting::sendMail(const std::string &to, const std::string &from, const std::string &subject, const std::string &body,
                                  const std::vector<std::string> &attachments, bool attachLatestMinidump)
{
    std::vector<std::string> arguments = buildMailArguments(to, from, subject, body, attachments, attachLatestMinidump);
    std::vector<char *> argv;
    for (size_t i = 0; i < arguments.size(); ++i)
        argv.push_back(&arguments[i][0]);
    return BugReportMailer::getMailer()->send(static_cast<int>(argv.size()), &argv[0]) == 0;
}
