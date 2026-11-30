// log_unit_test -- behaviour tests for sharedLog (LogManager, LogObserver filters, FileLogObserver, StdioFile, NetLogObserver, SetupSharedLog).
// Expectations are derived by hand from the behaviour of the original client.
#include "TestHarness.h"

#include "ConfigFile.h"
#include "ConfigSharedLog.h"
#include "FileLogObserver.h"
#include "LogManager.h"
#include "LogMessage.h"
#include "LogObserver.h"
#include "NetLogObserver.h"
#include "NetworkConnection.h"
#include "PerThreadData.h"
#include "Report.h"
#include "SetupSharedLog.h"
#include "StdioFile.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static std::string slurp(const std::string &path)
{
    std::ifstream f(path.c_str(), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

static std::string tempName(const char *leaf)
{
    const char *dir = std::getenv("TEMP");
    return std::string(dir ? dir : ".") + "\\a15_log_test_" + leaf;
}

static time_t fakeNow() { return 1000000000; }   // 2001-09-09 01:46:40 GMT

struct Recorder : LogObserver
{
    std::vector<std::string> lines;
    int flushes, updates;
    Recorder() : lines(), flushes(0), updates(0) {}
    void log(LogMessage const &m) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%llu", static_cast<unsigned long long>(m.getTimestamp()));
        lines.push_back(std::string(buf) + "|" + m.getProcId() + "|" + m.getChannel() + "|" + m.getText());
    }
    void flush() override { ++flushes; }
    void update() override { ++updates; }
};

// ----------------------------------------------------------------------------------------------------------------
static void testFilters()
{
    LogMessage m(1, "proc7", "chan.a", "hello world", Unicode::String());
    Recorder r;
    CHECK(!r.isFiltered(m));                       // no rules: nothing is filtered

    r.setFilter("c-chan");                          // drop when the channel contains "chan"
    CHECK(r.isFiltered(m));
    CHECK_EQ(r.getFilters().size(), 1u);
    r.setFilter("c-chan:c+n.a");                    // a later keep rule that matches wins
    CHECK_EQ(r.getFilters().size(), 2u);
    CHECK(!r.isFiltered(m));
    r.setFilter("d-world:c+zzz");                   // a non matching keep does not undo the drop
    CHECK(r.isFiltered(m));
    r.setFilter("p-!proc");                         // negated comparison: drop when the process id does NOT contain "proc"
    CHECK(!r.isFiltered(m));
    r.setFilter("p-!nope");
    CHECK(r.isFiltered(m));
    r.setFilter("d-*");                             // '*' matches everything
    CHECK(r.isFiltered(m));
    r.setFilter("x-chan:c?chan");                   // unknown source / unknown action: ignored
    CHECK(!r.isFiltered(m));
    r.setFilter("");
    CHECK_EQ(r.getFilters().size(), 0u);
    r.setFilter("a:b:");                            // a trailing separator adds no empty rule
    CHECK_EQ(r.getFilters().size(), 2u);

    // empty pattern: the STLport find of answers npos for an empty source (begin == end) before it looks at the needle, and
    // position 0 for a non-empty source
    LogMessage emptyChannel(1, "proc7", "", "hello world", Unicode::String());
    r.setFilter("c-");
    CHECK(!r.isFiltered(emptyChannel));             // empty channel: no match, not dropped
    CHECK(r.isFiltered(m));                         // "chan.a": the empty pattern matches at 0, dropped
    r.setFilter("c-!");
    CHECK(r.isFiltered(emptyChannel));              // negated no-match: dropped
    CHECK(!r.isFiltered(m));
    r.setFilter("c-*");                             // '*' is checked before the source: matches the empty channel too
    CHECK(r.isFiltered(emptyChannel));
}

// ----------------------------------------------------------------------------------------------------------------
static void testLogMessage()
{
    LogMessage m(20010909014640ULL, "p", "c", "text", Unicode::narrowToWide("uni"));
    Archive::ByteStream bs;
    m.pack(bs);
    Archive::ReadIterator ri(bs);
    LogMessage back(ri);
    CHECK(back.getTimestamp() == 20010909014640ULL);
    CHECK_STR(back.getProcId().c_str(), "p");
    CHECK_STR(back.getChannel().c_str(), "c");
    CHECK_STR(back.getText().c_str(), "text");
    CHECK_STR(Unicode::wideToNarrow(back.getUnicodeAttach()).c_str(), "uni");
}

// ----------------------------------------------------------------------------------------------------------------
static void testLogManager()
{
    LogManager::setTimeSource(&fakeNow);
    LogManager::install("procA", false);
    CHECK(LogManager::isInstalled());
    CHECK(!LogManager::getFlushOnWrite());

    Recorder *r = new Recorder;
    LogManager::addObserver(r);
    CHECK_EQ(LogManager::getNumberOfObservers(), 1);

    LogManager::setArgs("net");
    LogManager::log("value=%d %s", 42, "x");
    CHECK_EQ(r->lines.size(), 1u);
    CHECK_STR(r->lines[0].c_str(), "20010909014640|procA|net|value=42 x");

    LogManager::setProcessIdentifier("procB");
    LogManager::setArgs("ch2", Unicode::narrowToWide("a"));
    LogManager::log("%s", "again");
    CHECK_STR(r->lines[1].c_str(), "20010909014640|procB|ch2|again");

    // a line is cut at 16383 characters and a '+' marks the cut
    std::string big(20000, 'z');
    LogManager::setArgs("big");
    LogManager::log("%s", big.c_str());
    CHECK_EQ(r->lines.size(), 3u);
    const std::string prefix = "20010909014640|procB|big|";
    CHECK_EQ(r->lines[2].size(), prefix.size() + 16383u);
    CHECK_EQ(r->lines[2][r->lines[2].size() - 1], '+');
    CHECK_EQ(r->lines[2][r->lines[2].size() - 2], 'z');

    // filtered observers are skipped; observers are called in registration order
    Recorder *r2 = new Recorder;
    r2->setFilter("c-big");
    LogManager::addObserver(r2);
    LogManager::setArgs("big");
    LogManager::log("%s", "short");
    CHECK_EQ(r->lines.size(), 4u);
    CHECK_EQ(r2->lines.size(), 0u);
    LogManager::setArgs("other");
    LogManager::log("%s", "short");
    CHECK_EQ(r2->lines.size(), 1u);

    LogManager::update();
    CHECK_EQ(r->updates, 1);
    CHECK_EQ(r2->updates, 1);

    LogManager::removeObserver(r2);
    CHECK_EQ(LogManager::getNumberOfObservers(), 1);

    LogManager::remove();
    CHECK(!LogManager::isInstalled());
    LogManager::setArgs("ignored");   // not installed: no-ops, nothing locked
    LogManager::log("nothing");
    LogManager::setTimeSource(nullptr);
}

// ----------------------------------------------------------------------------------------------------------------
static void testStdioAndFileObserver()
{
    const std::string path = tempName("stdio.txt");
    std::remove(path.c_str());
    {
        StdioFile f(path.c_str(), "wb");
        CHECK(f.isOpen());
        CHECK_EQ(f.write(5, "hello"), 5);
        CHECK_EQ(f.tell(), 5);
        f.flush();
        CHECK_EQ(f.length(), 5);
        CHECK(f.seek(AbstractFile::SeekBegin, 1));
        CHECK_EQ(f.tell(), 1);
        f.close();
        CHECK(!f.isOpen());
    }
    {
        StdioFile f(path.c_str(), "rb");
        unsigned char *all = f.readEntireFileAndClose();
        CHECK(all != nullptr);
        CHECK(all && std::memcmp(all, "hello", 5) == 0);
        delete[] all;
    }
    CHECK(slurp(path) == "hello");
    std::remove(path.c_str());

    // FileLogObserver: "<ts>:<proc>:<channel>:<text>[:<attachment>]\n"
    const std::string log = tempName("file.log");
    std::remove(log.c_str());
    LogManager::setTimeSource(&fakeNow);
    LogManager::install("pid1", true);
    FileLogObserver::install();
    CHECK(LogManager::setupObserver("file:" + log + "{c-skip}"));
    CHECK_EQ(LogManager::getNumberOfObservers(), 1);
    LogManager::setArgs("chat");
    LogManager::log("line %d", 1);
    LogManager::setArgs("skip");
    LogManager::log("dropped");
    LogManager::setArgs("chat", Unicode::narrowToWide("att"));
    LogManager::log("line %d", 2);
    CHECK(!LogManager::setupObserver("nosuchtype:foo"));
    CHECK(!LogManager::setupObserver("garbage"));
    LogManager::remove();   // closes the file
    // the original opens the file with fopen(name, "a") (text mode), so Windows writes CRLF
    CHECK(slurp(log) == "20010909014640:pid1:chat:line 1\r\n20010909014640:pid1:chat:line 2:att\r\n");
    std::remove(log.c_str());

    // roll over: when the file reaches the limit, the next write goes to "<name>-2"
    const int oldSize = FileLogObserver::getRollOverSize();
    FileLogObserver::setRollOverSize(40);
    LogManager::install("p", true);
    FileLogObserver *fo = new FileLogObserver(log);
    LogManager::addObserver(fo);
    for (int i = 0; i < 4; ++i)
    {
        LogManager::setArgs("c");
        LogManager::log("0123456789");
    }
    CHECK(fo->getFileIndex() >= 1);
    LogManager::remove();
    CHECK(!slurp(log + "-2").empty());
    std::remove(log.c_str());
    for (int i = 2; i < 8; ++i)
        std::remove((log + "-" + std::to_string(i)).c_str());
    FileLogObserver::setRollOverSize(oldSize);
    LogManager::setTimeSource(nullptr);
}

// ----------------------------------------------------------------------------------------------------------------
struct NetBackend : NetworkConnection::Backend
{
    static std::vector<std::string> sent;
    static std::vector<NetworkConnection *> owners;
    void send(Archive::ByteStream const &message, bool reliable) override
    {
        Archive::ReadIterator ri(message);
        LogMessage m(ri);
        sent.push_back(m.getText() + (reliable ? "/R" : "/U"));
    }
    void disconnect(char const *) override {}
};
std::vector<std::string> NetBackend::sent;
std::vector<NetworkConnection *> NetBackend::owners;
static NetworkConnection::Backend *makeNetBackend(NetworkConnection *owner, std::string const &, unsigned short)
{
    NetBackend::owners.push_back(owner);
    return new NetBackend;
}
static int64_t g_now = 0;
static int64_t fakeMs() { return g_now; }

static void testNetLogObserver()
{
    ConfigFile cfg;
    cfg.loadString("[SharedLog]\nlogNetQueueSize=3\nlogNetReconnectTimeMs=1000\nlogTarget=net:10.0.0.9:4444{c-skip}\n", "");
    ConfigSharedLog::install(&cfg);
    CHECK_EQ(ConfigSharedLog::getLogNetQueueSize(), 3);
    CHECK_EQ(ConfigSharedLog::getLogNetReconnectTimeMs(), 1000);

    NetBackend::sent.clear();
    NetBackend::owners.clear();
    NetworkConnection::setBackendFactory(&makeNetBackend);
    NetLogObserver::setTimeSource(&fakeMs);
    NetLogObserver::resetStatics();

    LogManager::install("n", true);
    NetLogObserver::install();     // registerObserverType reads the logTarget entry and creates the observer
    CHECK_EQ(LogManager::getNumberOfObservers(), 1);

    CHECK(NetLogObserver::create("nocolon") == nullptr);
    LogObserver *made = NetLogObserver::create("1.2.3.4:77");
    NetLogObserver *no = dynamic_cast<NetLogObserver *>(made);
    CHECK(no != nullptr);
    if (no)
    {
        CHECK_EQ(no->getRemotePort(), 77);
        CHECK_STR(no->getRemoteAddress().c_str(), "1.2.3.4");
    }
    delete made;

    for (int i = 0; i < 5; ++i)
    {
        LogManager::setArgs("c");
        LogManager::log("m%d", i);
    }
    LogManager::setArgs("skip");
    LogManager::log("filtered");

    // not connected yet: update() reconnects only after the reconnect delay
    g_now = 500;
    LogManager::update();
    CHECK(NetBackend::owners.empty());
    g_now = 1500;
    LogManager::update();
    CHECK_EQ(NetBackend::owners.size(), 1u);
    if (!NetBackend::owners.empty())
    {
        NetBackend::owners[0]->backendOpened();
        LogManager::update();       // swaps the queues and sends the 3 queued messages (queue size 3), reliable, in order
        CHECK_EQ(NetBackend::sent.size(), 3u);
        if (NetBackend::sent.size() == 3u)
        {
            CHECK_STR(NetBackend::sent[0].c_str(), "m0/R");
            CHECK_STR(NetBackend::sent[2].c_str(), "m2/R");
        }

        // closing drops the connection; the next update after the delay makes a new one
        NetBackend::owners[0]->backendClosed();
        g_now = 1600;
        LogManager::update();
        CHECK_EQ(NetBackend::owners.size(), 1u);
        g_now = 2600;
        LogManager::update();
        CHECK_EQ(NetBackend::owners.size(), 2u);
    }

    LogManager::remove();
    NetworkConnection::deleteDisconnected();
    NetworkConnection::setBackendFactory(nullptr);
    NetLogObserver::setTimeSource(nullptr);
    ConfigSharedLog::reset();
}

// ----------------------------------------------------------------------------------------------------------------
static std::vector<std::string> g_seen;
struct Seen : LogObserver
{
    void log(LogMessage const &m) override { g_seen.push_back(m.getChannel() + ":" + m.getText()); }
};

static void testSetupSharedLog()
{
    ConfigFile cfg;
    cfg.loadString("[SharedLog]\nlogReportLogs=true\nlogReportWarnings=false\n", "");
    CHECK(!SetupSharedLog::isInstalled());
    SetupSharedLog::install(&cfg, "proc", true);
    CHECK(SetupSharedLog::isInstalled());
    CHECK(ConfigSharedLog::getLogReportLogs());
    CHECK(!ConfigSharedLog::getLogReportWarnings());
    CHECK(ConfigSharedLog::getLogReportFatals());            // default true
    CHECK(!ConfigSharedLog::getLogStderr());
    CHECK_EQ(ConfigSharedLog::getLogNetQueueSize(), 2000);   // defaults
    CHECK_EQ(ConfigSharedLog::getLogNetReconnectTimeMs(), 10000);

    LogManager::addObserver(new Seen);
    g_seen.clear();
    SetupSharedLog::logReportLog("a");
    SetupSharedLog::logReportWarning("b");
    SetupSharedLog::logReportFatal("c");
    CHECK_EQ(g_seen.size(), 3u);
    if (g_seen.size() == 3u)
    {
        CHECK_STR(g_seen[0].c_str(), "reportLog:a");
        CHECK_STR(g_seen[1].c_str(), "warning:b");
        CHECK_STR(g_seen[2].c_str(), "fatal:c");
    }

    // the log callback was bound by install: a Report::puts with RF_log reaches the log
    g_seen.clear();
    Report::setFlags(Report::RF_log);
    Report::puts("via report\n");
    CHECK_EQ(g_seen.size(), 1u);
    if (!g_seen.empty())
        CHECK_STR(g_seen[0].c_str(), "reportLog:via report\n");

    Report::bindLogCallback(nullptr);
    Report::bindWarningCallback(nullptr);
    Report::bindFatalCallback(nullptr);
    LogManager::remove();
    ConfigSharedLog::reset();
}

int main()
{
    PerThreadData::install();
    testFilters();
    testLogMessage();
    testLogManager();
    testStdioAndFileObserver();
    testNetLogObserver();
    testSetupSharedLog();
    std::printf("log_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
