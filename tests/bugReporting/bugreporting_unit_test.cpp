// bugreporting_unit_test.cpp -- behaviour tests of the bug / crash reporting code: SetupClientBugReporting, ClientBugReporting,
// ToolBugReporting (dump discovery, mail subject / body / summary, Blat argument vectors, minidump.log), CrashReporterLauncher (against a stub
// exe: real CreateEvent / CreateProcess / WaitForSingleObject), ExceptionHandler (the .txt report, file names, minidump request) and
// CrashReportInformation.  Expectations follow the behaviour of the original.
// No mail is ever sent: a recording BugReportMailer replaces the Blat transport, which this code base does not contain.
#include "BugReportMailer.h"
#include "ClientBugReporting.h"
#include "ConfigFile.h"
#include "CrashReportInformation.h"
#include "CrashReporterLauncher.h"
#include "ExceptionHandler.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Os.h"
#include "PerThreadData.h"
#include "SetupClientBugReporting.h"
#include "TestHarness.h"
#include "ToolBugReporting.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    struct RecordingMailer : BugReportMailer
    {
        std::vector<std::vector<std::string> > sent;
        int result;
        RecordingMailer() : result(0) {}
        virtual int send(int argc, char **argv)
        {
            std::vector<std::string> v;
            for (int i = 0; i < argc; ++i)
                v.push_back(argv[i]);
            sent.push_back(v);
            return result;
        }
    };

    std::string readAll(const char *path)
    {
        std::ifstream f(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }
    void writeAll(const char *path, const std::string &text)
    {
        std::ofstream f(path, std::ios::binary);
        f << text;
    }
    bool exists(const char *path) { return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES; }

    std::vector<std::string> g_fatals;
    void fatalHook(const char *text) { g_fatals.push_back(text); }
    std::vector<std::string> g_debugStrings;
    void debugHook(const char *text) { g_debugStrings.push_back(text); }
    std::string g_miniDumpName;
    bool miniDumpHook(const char *name, _EXCEPTION_POINTERS *) { g_miniDumpName = name; return true; }
    void localTimeHook(struct tm *out)
    {
        std::memset(out, 0, sizeof(*out));
        out->tm_year = 126;   // 2026
        out->tm_mon = 9;      // October
        out->tm_mday = 18;
        out->tm_hour = 7;
        out->tm_min = 5;
        out->tm_sec = 3;
    }
    const char *fatalTextHook() { return "FATAL text from the buffer"; }
}

static void testConfiguration()
{
    ClientBugReporting::loadConfiguration(0);
    CHECK(!ClientBugReporting::getDisableToolBugReports());
    CHECK_STR(ClientBugReporting::getEmailAddress(), "swgtoolbugreports@soe.sony.com");
    CHECK_STR(ClientBugReporting::getSmtpServer(), "monitor.station.sony.com");
    CHECK_STR(ClientBugReporting::getSmtpPort(), "25");
    CHECK_STR(ClientBugReporting::getCrashReporterExeName(), "CrashReporter_r.exe");
    const std::string from = ClientBugReporting::getFromEmailAddress();
    CHECK(from.size() > 13 && from.substr(from.size() - 13) == "@soe.sony.com");

    ConfigFile config;
    config.loadString("[ClientBugReporting]\n\tdisableToolBugReports=1\n\ttoolBugReportEmailAddress=a@b.c\n\ttoolBugReportFromEmailAddress=f@g.h\n"
                      "\ttoolBugReportSmtpServer=smtp.test\n\ttoolBugReportSmtpPort=2525\n\tcrashReporterExeName=Other.exe\n", ".");
    ClientBugReporting::loadConfiguration(&config);
    CHECK(ClientBugReporting::getDisableToolBugReports());
    CHECK_STR(ClientBugReporting::getEmailAddress(), "a@b.c");
    CHECK_STR(ClientBugReporting::getFromEmailAddress(), "f@g.h");
    CHECK_STR(ClientBugReporting::getSmtpServer(), "smtp.test");
    CHECK_STR(ClientBugReporting::getSmtpPort(), "2525");
    CHECK_STR(ClientBugReporting::getCrashReporterExeName(), "Other.exe");

    // SetupClientBugReporting::install: configuration + both installed flags, removed again by the exit chain (always = true)
    CHECK(!ClientBugReporting::isInstalled() && !ToolBugReporting::isInstalled());
    SetupClientBugReporting::install(0);
    CHECK(ClientBugReporting::isInstalled() && ToolBugReporting::isInstalled());
    ExitChain::run();
    CHECK(!ClientBugReporting::isInstalled() && !ToolBugReporting::isInstalled());
}

static void testClientMailArguments()
{
    ClientBugReporting::setMinidumpProcessId(0);
    const std::vector<std::string> none;
    std::vector<std::string> a = ClientBugReporting::buildMailArguments("to@x", "from@x", "subj", "body text", none, false);
    const char *expect[] = { "", "-to", "to@x", "-subject", "subj", "-smtphost", "mail.station.sony.com", "-port", "2525", "-f", "from@x", "-body", "body text" };
    CHECK_EQ(a.size(), 13u);
    for (size_t i = 0; i < a.size() && i < 13; ++i)
        CHECK_STR(a[i].c_str(), expect[i]);

    std::vector<std::string> att;
    att.push_back("one.bin");
    att.push_back("two.bin");
    a = ClientBugReporting::buildMailArguments("t", "f", "s", "b", att, false);
    CHECK_EQ(a.size(), 17u);
    CHECK(a[13] == "-attach" && a[14] == "one.bin" && a[15] == "-attach" && a[16] == "two.bin");

    // the latest ".\SwgClient_*.mdmp" whose name contains "_<pid>.mdmp" (pid is 0 in the retail code)
    writeAll("SwgClient_a_0.mdmp", "x");
    writeAll("SwgClient_b_0.mdmp", "x");
    writeAll("SwgClient_c_7.mdmp", "x");
    a = ClientBugReporting::buildMailArguments("t", "f", "s", "b", none, true);
    CHECK_EQ(a.size(), 15u);
    CHECK(a[13] == "-attach" && a[14] == "SwgClient_b_0.mdmp");   // the last match in directory order
    ClientBugReporting::setMinidumpProcessId(7);
    a = ClientBugReporting::buildMailArguments("t", "f", "s", "b", none, true);
    CHECK(a.size() == 15u && a[14] == "SwgClient_c_7.mdmp");
    ClientBugReporting::setMinidumpProcessId(99);
    a = ClientBugReporting::buildMailArguments("t", "f", "s", "b", none, true);
    CHECK_EQ(a.size(), 13u);   // no match: no attachment
    ClientBugReporting::setMinidumpProcessId(0);

    RecordingMailer mailer;
    BugReportMailer::setMailer(&mailer);
    CHECK(ClientBugReporting::sendMail("t", "f", "s", "b", none, false));
    mailer.result = 3;
    CHECK(!ClientBugReporting::sendMail("t", "f", "s", "b", none, false));
    CHECK_EQ(mailer.sent.size(), 2u);
    BugReportMailer::setMailer(0);
    std::remove("SwgClient_a_0.mdmp");
    std::remove("SwgClient_b_0.mdmp");
    std::remove("SwgClient_c_7.mdmp");
}

static void testToolReporting()
{
    ConfigFile config;
    config.loadString("[ClientBugReporting]\n\ttoolBugReportEmailAddress=bugs@test\n\ttoolBugReportFromEmailAddress=me@test\n"
                      "\ttoolBugReportSmtpServer=smtp.test\n\ttoolBugReportSmtpPort=2525\n", ".");
    ClientBugReporting::loadConfiguration(&config);
    _putenv_s("TZ", "UTC0");
    _tzset();
    ToolBugReporting::setTimeForTesting(1000000000);   // Sun Sep  9 01:46:40 2001 (UTC)
    std::remove("minidump.log");

    // discovery: "<prefix>-*.mdmp", files only, name without the extension
    CHECK(ToolBugReporting::findMinidumps("Prog.exe").empty());
    CHECK(!ToolBugReporting::hasMinidumps("Prog.exe"));
    writeAll("Prog.exe-v1-20010101010101.mdmp", "dump one");
    writeAll("Prog.exe-v1-20010101010101.txt", "line one\nsome Exception here\nlast\n");
    writeAll("Prog.exe-v1-20010202020202.mdmp", "dump two");   // no text file
    CreateDirectoryA("Prog.exe-v1-dir.mdmp", 0);
    std::vector<std::string> dumps = ToolBugReporting::findMinidumps("Prog.exe");
    CHECK_EQ(dumps.size(), 2u);
    CHECK(dumps.size() == 2 && dumps[0] == "Prog.exe-v1-20010101010101" && dumps[1] == "Prog.exe-v1-20010202020202");
    CHECK(ToolBugReporting::hasMinidumps("Prog.exe"));

    CHECK_STR(ToolBugReporting::getMinidumpFileName(dumps[0]).c_str(), "Prog.exe-v1-20010101010101.mdmp");
    CHECK_STR(ToolBugReporting::getTextFileName(dumps[1]).c_str(), "");
    CHECK_STR(ToolBugReporting::getSubject("abc").c_str(), "automated crash dump abc");
    CHECK_STR(ToolBugReporting::getSummary(dumps[0]).c_str(), "some Exception here");
    CHECK_STR(ToolBugReporting::getSummary(dumps[1]).c_str(), "unknown");

    // bodies
    CHECK_EQ(ToolBugReporting::getBody(dumps[0], 0), std::string("line one\nsome Exception here\nlast\n"));
    CHECK_EQ(ToolBugReporting::getBody(dumps[0], "extra info"),
             std::string("line one\nsome Exception here\nlast\n") + "\n------------------------------------\nextra info\n");
    CHECK_EQ(ToolBugReporting::getBody(dumps[1], 0),
             std::string("automated crash dump\n\nunknown: FATAL 00000000: minidump from ToolBugReporting.\nBacktrace for ") + dumps[1] + " not found.\n");
    CHECK_EQ(ToolBugReporting::getBody(dumps[1], "x"),
             std::string("automated crash dump\n\nunknown: FATAL 00000000: minidump from ToolBugReporting.\nBacktrace for ") + dumps[1] +
                 " not found.\n\n------------------------------------\nx\n");
    writeAll("empty-dump.txt", "");
    // getBody copies with `file >> stream.rdbuf`: an empty file sets failbit on the ifstream only, so the extra block is still appended
    CHECK_STR(ToolBugReporting::getBody("empty-dump", "kept").c_str(), "\n------------------------------------\nkept\n");
    CHECK_STR(ToolBugReporting::getBody("empty-dump", 0).c_str(), "");
    std::remove("empty-dump.txt");
    // ... and the istream sentry (noskipws = false) drops the file's leading whitespace, nothing else
    writeAll("ws-dump.txt", " \t\r\n\n  body text \n\n");
    CHECK_STR(ToolBugReporting::getBody("ws-dump", 0).c_str(), "body text \n\n");
    CHECK_STR(ToolBugReporting::getBody("ws-dump", "e").c_str(), "body text \n\n\n------------------------------------\ne\n");
    writeAll("ws-dump.txt", "\n \n\t");
    CHECK_STR(ToolBugReporting::getBody("ws-dump", "e").c_str(), "\n------------------------------------\ne\n");
    std::remove("ws-dump.txt");
    writeAll("fatal-dump.txt", "x\nFATAL: boom\n");
    CHECK_STR(ToolBugReporting::getSummary("fatal-dump").c_str(), "FATAL: boom");
    std::remove("fatal-dump.txt");

    // mail argument vector
    std::vector<std::string> att;
    att.push_back("a.mdmp");
    std::vector<std::string> args = ToolBugReporting::buildMailArguments("S", "B", att);
    const char *expect[] = { "", "-to", "bugs@test", "-subject", "S", "-smtphost", "smtp.test", "-port", "2525", "-f", "me@test", "-body", "B", "-attach", "a.mdmp" };
    CHECK_EQ(args.size(), 15u);
    for (size_t i = 0; i < args.size() && i < 15; ++i)
        CHECK_STR(args[i].c_str(), expect[i]);

    // processMinidumps: mails both dumps, logs, deletes
    RecordingMailer mailer;
    BugReportMailer::setMailer(&mailer);
    CHECK(ToolBugReporting::processMinidumps("Prog.exe", "build 119798"));
    CHECK_EQ(mailer.sent.size(), 2u);
    if (mailer.sent.size() == 2)
    {
        CHECK_EQ(mailer.sent[0].size(), 15u);   // dump one has a minidump: one attachment
        CHECK(mailer.sent[0][4] == "automated crash dump Prog.exe-v1-20010101010101");
        CHECK(mailer.sent[0][14] == "Prog.exe-v1-20010101010101.mdmp");
        CHECK_EQ(mailer.sent[1].size(), 15u);
        CHECK(mailer.sent[1][14] == "Prog.exe-v1-20010202020202.mdmp");
        CHECK(mailer.sent[1][12].find("Backtrace for Prog.exe-v1-20010202020202 not found.") != std::string::npos);
        CHECK(mailer.sent[1][12].find("build 119798") != std::string::npos);
    }
    CHECK(!exists("Prog.exe-v1-20010101010101.mdmp") && !exists("Prog.exe-v1-20010101010101.txt") && !exists("Prog.exe-v1-20010202020202.mdmp"));
    // minidump.log: header (asctime's '\n' + endl, so a blank line follows; CRLF in text mode), "<name>.txt <summary>" per
    // dump, final blank line
    CHECK_EQ(readAll("minidump.log"),
             std::string("Sun Sep  9 01:46:40 2001\r\n\r\n") +"Prog.exe-v1-20010101010101.txt some Exception here\r\n" + " unknown\r\n" + "\r\n");
    RemoveDirectoryA("Prog.exe-v1-dir.mdmp");

    // nothing to do / disabled
    CHECK(!ToolBugReporting::processMinidumps("Prog.exe", 0));
    writeAll("Prog.exe-v2-1.mdmp", "x");
    ConfigFile disabled;
    disabled.loadString("[ClientBugReporting]\n\tdisableToolBugReports=1\n", ".");
    ClientBugReporting::loadConfiguration(&disabled);
    mailer.sent.clear();
    CHECK(!ToolBugReporting::processMinidumps("Prog.exe", 0));
    CHECK(!ToolBugReporting::hasMinidumps("Prog.exe"));
    CHECK(mailer.sent.empty() && exists("Prog.exe-v2-1.mdmp"));
    ClientBugReporting::loadConfiguration(&config);

    // clearMinidumps: logs "[cleared]  ..." lines, deletes, sends nothing
    std::remove("minidump.log");
    writeAll("Prog.exe-v3-1.txt", "FATAL something\n");
    writeAll("Prog.exe-v3-1.mdmp", "x");
    ToolBugReporting::clearMinidumps("Prog.exe");
    CHECK(mailer.sent.empty());
    CHECK(!exists("Prog.exe-v3-1.mdmp") && !exists("Prog.exe-v3-1.txt") && !exists("Prog.exe-v2-1.mdmp"));
    CHECK_EQ(readAll("minidump.log"),
             std::string("Sun Sep  9 01:46:40 2001\r\n\r\n") + "[cleared]   unknown\r\n" + "[cleared]  Prog.exe-v3-1.txt FATAL something\r\n" + "\r\n");
    BugReportMailer::setMailer(0);
    std::remove("minidump.log");
}

static void testCrashReporterLauncher(const char *stubName)
{
    ConfigFile config;
    std::string text = std::string("[ClientBugReporting]\n\tcrashReporterExeName=") + stubName +
        "\n\ttoolBugReportEmailAddress=bugs@test\n\ttoolBugReportFromEmailAddress=me@test\n\ttoolBugReportSmtpServer=smtp.test\n\ttoolBugReportSmtpPort=2525\n";
    config.loadString(text, ".");
    ClientBugReporting::loadConfiguration(&config);
    std::remove("crashreporter_stub_args.txt");

    const std::string eventName = CrashReporterLauncher::buildEventName(1234);
    CHECK(eventName == std::string(Os::getShortProgramName()) + "_1234");
    CHECK_EQ(CrashReporterLauncher::buildCommandLine("EV", 1234),
             std::string(stubName) + " -e " + Os::getShortProgramName() + " -i 1234 -v EV -s smtp.test -p 2525 -t bugs@test -f me@test");

    CHECK(CrashReporterLauncher::start());
    CHECK(CrashReporterLauncher::getProcessId() != 0);
    const std::string args = readAll("crashreporter_stub_args.txt");
    CHECK(args.find(" -v " + CrashReporterLauncher::buildEventName(GetCurrentProcessId()) + " -s smtp.test -p 2525 -t bugs@test -f me@test") != std::string::npos);
    CHECK(args.find(" -i " + std::to_string(GetCurrentProcessId()) + " ") != std::string::npos);

    FoundationDebug::setThrowOnFatal(true);
    bool threw = false;
    try { CrashReporterLauncher::start(); } catch (const FatalException &e) { threw = std::strstr(e.what(), "CrashReporter already started") != 0; }
    CHECK(threw);
    FoundationDebug::setThrowOnFatal(false);

    const DWORD id = CrashReporterLauncher::getProcessId();
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, id);
    CHECK(process != 0);
    CrashReporterLauncher::terminate(5);
    CHECK_EQ(CrashReporterLauncher::getProcessId(), 0ul);
    if (process)
    {
        CHECK_EQ(WaitForSingleObject(process, 10000), static_cast<DWORD>(WAIT_OBJECT_0));   // TerminateProcess ended the stub
        CloseHandle(process);
    }

    // a missing executable: start() warns and reports failure
    ConfigFile missing;
    missing.loadString("[ClientBugReporting]\n\tcrashReporterExeName=NoSuchCrashReporter.exe\n", ".");
    ClientBugReporting::loadConfiguration(&missing);
    const int before = FoundationDebug::getWarningCount();
    CHECK(!CrashReporterLauncher::start());
    CHECK_EQ(CrashReporterLauncher::getProcessId(), 0ul);
    CHECK(FoundationDebug::getWarningCount() > before);
    std::remove("crashreporter_stub_args.txt");
}

static void testExceptionHandler()
{
    ExceptionHandler::reset();
    ExceptionHandler::Platform platform;
    platform.outputDebugString = &debugHook;
    platform.getLocalTime = &localTimeHook;
    platform.writeMiniDump = &miniDumpHook;
    platform.getFatalText = &fatalTextHook;
    ExceptionHandler::setPlatform(&platform);
    FoundationDebug::setFatalHook(&fatalHook);

    std::vector<std::string> first, second;
    first.push_back("line A\n");
    first.push_back("");
    second.push_back("line B\n");
    CrashReportInformation::setLines(first, second);
    CHECK_STR(CrashReportInformation::get(0), "line A\n");
    CHECK_STR(CrashReportInformation::get(1), "");
    CHECK_STR(CrashReportInformation::get(2), "line B\n");
    CHECK(CrashReportInformation::get(3) == 0);

    EXCEPTION_RECORD record;
    std::memset(&record, 0, sizeof(record));
    record.ExceptionCode = 0xC0000005;
    record.ExceptionAddress = reinterpret_cast<void *>(0x00401234);
    CONTEXT context;
    std::memset(&context, 0, sizeof(context));
    EXCEPTION_POINTERS pointers = { &record, &context };

    const std::string base = std::string(Os::getShortProgramName()) + "-";   // "<program>-<version>-<timestamp>"
    // without the minidump flag: only the debug string and the Fatal
    g_fatals.clear(); g_debugStrings.clear();
    CHECK_EQ(ExceptionHandler::handle(&pointers), 0l);
    CHECK_EQ(g_debugStrings.size(), 1u);
    CHECK(g_debugStrings.size() == 1 && g_debugStrings[0] == "Exception c0000005(-1073741819)=code 00401234=addr\n");
    CHECK(g_fatals.size() == 1 && g_fatals[0].find("ExceptionHandler invoked") != std::string::npos);
    CHECK(ExceptionHandler::isFatalDeclared());

    // with minidumps: report text + name + minidump request
    ExceptionHandler::setWriteMiniDumps(true);
    g_fatals.clear(); g_debugStrings.clear(); g_miniDumpName.clear();
    CHECK_EQ(ExceptionHandler::handle(&pointers), 0l);
    CHECK_EQ(g_debugStrings.size(), 4u);
    if (g_debugStrings.size() == 4)
    {
        CHECK(g_debugStrings[1] == "Generating minidump " && g_debugStrings[3] == "\n");
        CHECK(g_debugStrings[2] == g_miniDumpName);
    }
    // 2026-10-18 07:05:03 -> 20261018070503
    const std::string version = "stage.119798";
    const std::string mdmp = base + version + "-20261018070503.mdmp";
    const std::string txt = base + version + "-20261018070503.txt";
    (void)version;
    // the version comes from ApplicationVersion (marker blob); derive it from the produced name instead of assuming
    CHECK(g_miniDumpName.size() > 20 && g_miniDumpName.substr(g_miniDumpName.size() - 20) == "-20261018070503.mdmp");
    CHECK(g_miniDumpName.compare(0, base.size(), base) == 0);
    std::string txtName = g_miniDumpName.substr(0, g_miniDumpName.size() - 5) + ".txt";
    CHECK(exists(txtName.c_str()));
    const std::string report = readAll(txtName.c_str());
    const std::string versionPart = g_miniDumpName.substr(base.size(), g_miniDumpName.size() - base.size() - std::strlen("-20261018070503.mdmp"));
    CHECK_EQ(report, std::string("automated crash dump from ") + Os::getShortProgramName() + " " + versionPart + "\n\n\n" +
                         "Exception c0000005(-1073741819)=code 00401234=addr\n" + "\n\n" + "line A\n" + "line B\n");
    std::remove(txtName.c_str());
    (void)mdmp; (void)txt;

    // a breakpoint (Fatal) writes the Fatal text buffer instead of the exception line
    record.ExceptionCode = 0x80000003;
    g_miniDumpName.clear();
    ExceptionHandler::reset();   // the "generating" flag is never cleared by the original: a second report in one process is skipped
    ExceptionHandler::setPlatform(&platform);
    ExceptionHandler::setWriteMiniDumps(true);
    ExceptionHandler::handle(&pointers);
    txtName = g_miniDumpName.substr(0, g_miniDumpName.size() - 5) + ".txt";
    const std::string breakReport = readAll(txtName.c_str());
    CHECK(breakReport.find("\n\n\nFATAL text from the buffer\n\n") != std::string::npos);
    std::remove(txtName.c_str());

    CrashReportInformation::clear();
    FoundationDebug::setFatalHook(0);
    ExceptionHandler::reset();
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    char dir[MAX_PATH];
    GetTempPathA(MAX_PATH, dir);
    std::string work = std::string(dir) + "bugreporting_unit_" + std::to_string(GetCurrentProcessId());
    CreateDirectoryA(work.c_str(), 0);
    // the stub exe sits next to this test exe; CreateProcess searches the application directory first
    const std::string stubName = argc > 1 ? argv[1] : "CrashReporterStub.exe";
    SetCurrentDirectoryA(work.c_str());

    PerThreadData::install();
    std::printf("configuration\n"); testConfiguration();
    std::printf("client mail\n"); testClientMailArguments();
    std::printf("tool reporting\n"); testToolReporting();
    std::printf("crash reporter\n"); testCrashReporterLauncher(stubName.c_str());
    std::printf("exception handler\n"); testExceptionHandler();

    SetCurrentDirectoryA(dir);
    RemoveDirectoryA(work.c_str());
    std::printf("bugreporting_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
