// ToolBugReporting.cpp -- see ToolBugReporting.h for the formats.
#include "ToolBugReporting.h"

#include "BugReportMailer.h"
#include "ClientBugReporting.h"
#include "ExitChain.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>

namespace
{
    bool ms_installed;
    long long ms_testTime = -1;

    bool canOpen(const std::string &path)
    {
        std::ifstream file(path.c_str());
        return file.good();
    }

    std::string timeText()
    {
        time_t now = ms_testTime >= 0 ? static_cast<time_t>(ms_testTime) : time(0);
        struct tm local;
        localtime_s(&local, &now);
        char buffer[64];
        asctime_s(buffer, sizeof(buffer), &local);
        return buffer;   // ends in '\n'
    }
}

void ToolBugReporting::setTimeForTesting(long long secondsSinceEpoch) { ms_testTime = secondsSinceEpoch; }

void ToolBugReporting::install()
{
    ExitChain::add(ToolBugReporting::remove, "ToolBugReporting::remove", 0, true);
    ms_installed = true;
}

void ToolBugReporting::remove() { ms_installed = false; }

bool ToolBugReporting::isInstalled() { return ms_installed; }

std::vector<std::string> ToolBugReporting::findMinidumps(const char *prefix)
{
    std::vector<std::string> names;
    std::string const pattern = std::string(prefix) + "-*.mdmp";
    WIN32_FIND_DATAA data;
    HANDLE const find = FindFirstFileA(pattern.c_str(), &data);
    if (find == INVALID_HANDLE_VALUE)
        return names;
    do
    {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && (data.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE) != 0)
        {
            std::string name(data.cFileName);
            std::string::size_type const dot = name.rfind('.');
            if (dot != std::string::npos)
                name.erase(dot);
            names.push_back(name);
        }
    } while (FindNextFileA(find, &data));
    FindClose(find);
    return names;
}

std::string ToolBugReporting::getMinidumpFileName(const std::string &name)
{
    std::string const path = name + ".mdmp";
    return canOpen(path) ? path : std::string();
}

std::string ToolBugReporting::getTextFileName(const std::string &name)
{
    std::string const path = name + ".txt";
    return canOpen(path) ? path : std::string();
}

std::string ToolBugReporting::getSubject(const std::string &name) { return "automated crash dump " + name; }

std::string ToolBugReporting::getBody(const std::string &name, const char *extra)
{
    std::string body;
    std::string const textFile = getTextFileName(name);
    if (textFile.empty())
    {
        body += "automated crash dump";
        body += "\n\n";
        body += "unknown: FATAL 00000000: minidump from ToolBugReporting.";
        body += "\n";
        body += "Backtrace for ";
        body += name;
        body += " not found.";
        body += "\n";
    }
    else
    {
        // The original copies the file with `file >> stream.rdbuf` (STLport istream::operator>>(streambuf *): istream sentry with
        // noskipws = false, then the copy).  The sentry skips the leading whitespace of the file (skipws is set by default
        // classic ctype: \t \n \v \f \r and space).  When nothing is copied the failbit goes on the ifstream, not on the stringstream, so the
        // extra block below is still appended.
        std::ifstream file(textFile.c_str());
        if (file.good())
        {
            std::string const contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            std::string::size_type first = 0;
            while (first < contents.size() && (contents[first] == ' ' || (contents[first] >= '\t' && contents[first] <= '\r')))
                ++first;
            body.append(contents, first, std::string::npos);
        }
    }
    if (extra)
    {
        body += "\n";
        body += "------------------------------------";
        body += "\n";
        body += extra;
        body += "\n";
    }
    return body;
}

std::string ToolBugReporting::getSummary(const std::string &name)
{
    std::string summary;
    std::string const textFile = getTextFileName(name);
    if (!textFile.empty())
    {
        std::ifstream file(textFile.c_str());
        if (file.good())
        {
            char line[0x400];
            while (!file.eof())
            {
                line[0] = 0;
                file.getline(line, sizeof(line), '\n');
                if (std::strstr(line, "Exception") || std::strstr(line, "FATAL"))
                {
                    summary = line;
                    break;
                }
                if (file.fail() && !file.eof())
                    break;   // a line longer than 1023 characters: the original keeps calling a failed getline forever
            }
        }
    }
    if (summary.empty())
        summary = "unknown";
    return summary;
}

std::vector<std::string> ToolBugReporting::buildMailArguments(const std::string &subject, const std::string &body, const std::vector<std::string> &attachments)
{
    std::vector<std::string> argv;
    argv.push_back("");   // argv[0] is left uninitialised by the original
    argv.push_back("-to");
    argv.push_back(ClientBugReporting::getEmailAddress());
    argv.push_back("-subject");
    argv.push_back(subject);
    argv.push_back("-smtphost");
    argv.push_back(ClientBugReporting::getSmtpServer());
    argv.push_back("-port");
    argv.push_back(ClientBugReporting::getSmtpPort());
    argv.push_back("-f");
    argv.push_back(ClientBugReporting::getFromEmailAddress());
    argv.push_back("-body");
    argv.push_back(body);
    for (size_t i = 0; i < attachments.size(); ++i)
    {
        argv.push_back("-attach");
        argv.push_back(attachments[i]);
    }
    return argv;
}

void ToolBugReporting::sendMail(const std::string &subject, const std::string &body, const std::vector<std::string> &attachments)
{
    std::vector<std::string> arguments = buildMailArguments(subject, body, attachments);
    std::vector<char *> argv;
    for (size_t i = 0; i < arguments.size(); ++i)
        argv.push_back(&arguments[i][0]);
    BugReportMailer::getMailer()->send(static_cast<int>(argv.size()), &argv[0]);
}

bool ToolBugReporting::processMinidumps(const char *prefix, const char *extra)
{
    if (ClientBugReporting::getDisableToolBugReports())
        return false;

    std::vector<std::string> const dumps = findMinidumps(prefix);
    if (dumps.empty())
        return false;

    // ofstream("minidump.log", out | app) (STLport mode 0x11); asctime(localtime(time(0))) is written followed by endl (at
    // exactly as clearMinidumps does: asctime's own '\n' plus endl leave a blank line after the time stamp.
    std::ofstream log("minidump.log", std::ios::out | std::ios::app);
    if (log.good())
        log << timeText() << std::endl;

    for (size_t i = 0; i < dumps.size(); ++i)
    {
        std::string const &name = dumps[i];
        std::vector<std::string> attachments;
        std::string const minidump = getMinidumpFileName(name);
        if (!minidump.empty())
            attachments.push_back(minidump);
        std::string const textFile = getTextFileName(name);
        std::string const subject = getSubject(name);
        std::string const body = getBody(name, extra);
        sendMail(subject, body, attachments);

        if (log.good())
        {
            std::string const summary = getSummary(name);
            log << textFile << ' ' << summary << std::endl;
        }
        std::remove(textFile.c_str());
        std::remove(minidump.c_str());
    }
    log << std::endl;   // unconditional in the original; a failed stream writes nothing
    return true;
}

void ToolBugReporting::clearMinidumps(const char *prefix)
{
    std::vector<std::string> const dumps = findMinidumps(prefix);
    if (dumps.empty())
        return;

    std::ofstream log("minidump.log", std::ios::out | std::ios::app);
    if (log.good())
        log << timeText() << std::endl;

    for (size_t i = 0; i < dumps.size(); ++i)
    {
        std::string const &name = dumps[i];
        std::string const minidump = getMinidumpFileName(name);
        std::string const textFile = getTextFileName(name);
        if (log.good())
        {
            log << "[cleared]  ";
            std::string const summary = getSummary(name);
            log << textFile << ' ' << summary << std::endl;
        }
        std::remove(textFile.c_str());
        std::remove(minidump.c_str());
    }
    log << std::endl;
}

bool ToolBugReporting::hasMinidumps(const char *prefix)
{
    if (ClientBugReporting::getDisableToolBugReports())
        return false;
    return !findMinidumps(prefix).empty();
}
