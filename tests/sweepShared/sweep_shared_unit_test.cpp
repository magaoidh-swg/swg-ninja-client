// sweep_shared_unit_test.cpp -- behaviour tests of sharedThread and of the residual shared classes (class pools, static strings, BoundConfigFile).
// Expected values are derived from the behaviour of the original, never from the implementation under test.
#include "TestHarness.h"

#include "BoundConfigFile.h"
#include "ClassPool.h"
#include "ConfigFile.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "RunThread.h"
#include "SetupSharedThread.h"
#include "StaticStrings.h"
#include "Thread.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

using residual::BoundConfigFile;

// ---------------------------------------------------------------------------------------------------------------------
// Thread
namespace
{
    struct Recorder
    {
        CRITICAL_SECTION lock;
        std::vector<std::string> events;
        Recorder() { InitializeCriticalSection(&lock); }
        ~Recorder() { DeleteCriticalSection(&lock); }
        void add(const std::string &s) { EnterCriticalSection(&lock); events.push_back(s); LeaveCriticalSection(&lock); }
    };
    Recorder *g_rec = nullptr;
    HANDLE g_gate = nullptr;
    Thread *g_seenCurrent = nullptr;

    void recSetName(uint32_t, const char *name) { g_rec->add(std::string("name:") + name); }
    void recInstall() { g_rec->add("install"); }
    void recRemove() { g_rec->add("remove"); }
    void threadBody() { g_seenCurrent = Thread::getCurrentThread(); g_rec->add("run"); }
    void blockingBody() { g_seenCurrent = Thread::getCurrentThread(); WaitForSingleObject(g_gate, 10000); g_rec->add("run"); }
}

static void testThreadLayout()
{
#if defined(_M_IX86)
    CHECK_EQ(ThreadLayoutProbe::sizeofThread(), 0x14u);                // MainThread / Thread: vptr + handle + id + refcount + name
    CHECK_EQ(ThreadLayoutProbe::sizeofFuncPtrThreadZero(), 0x18u);      // operator new(0x18)
    CHECK_EQ(ThreadLayoutProbe::offsetHandle(), 4u);                    // CloseHandle([this+4])
    CHECK_EQ(ThreadLayoutProbe::offsetId(), 8u);                        // GetCurrentThreadId stored at [this+8]
    CHECK_EQ(ThreadLayoutProbe::offsetRefcount(), 0xcu);                // InterlockedDecrement(this+3)
    CHECK_EQ(ThreadLayoutProbe::offsetName(), 0x10u);                   // name at [this+0x10]
    CHECK_EQ(ThreadLayoutProbe::offsetFunction(), 0x14u);               // jmp [ecx+0x14]
#endif
}

static void testThread()
{
    Recorder rec;
    g_rec = &rec;
    Thread::Platform platform = { &recSetName, &recInstall, &recRemove };
    const Thread::Platform *saved = Thread::setPlatform(&platform);

    // install: PerThreadData then the main thread object named "Main", attached to the calling thread
    SetupSharedThread::install();
    Thread *mainThread = Thread::getMainThread();
    CHECK(mainThread != nullptr);
    CHECK(Thread::getCurrentThread() == mainThread);
    CHECK_EQ(mainThread->getName(), std::string("Main"));
    CHECK_EQ(mainThread->threadId(), static_cast<unsigned>(GetCurrentThreadId()));
    CHECK_EQ(mainThread->refCount(), 1L);
    CHECK(mainThread->nativeHandle() != nullptr);
    CHECK(mainThread->nativeHandle() != GetCurrentThread());   // a DuplicateHandle copy, not the pseudo handle
    CHECK(std::find(rec.events.begin(), rec.events.end(), "name:Main") != rec.events.end());   // attach -> Os::setThreadName(id, "Main")

    // runThread: setThreadName(id, name) / threadInstall / run / threadRemove, in this order, then the thread drops its reference
    rec.events.clear();
    {
        FuncPtrThreadZeroHandle h = runThread(&threadBody);
        CHECK(!!h);
        h->wait();
        CHECK(h->done());
        CHECK(g_seenCurrent == h.getImpl());                            // TlsSetValue(implindex, thread) at the start of threadFunc
        CHECK_EQ(h->refCount(), 1L);                                    // creation reference + handle reference - the thread's kill()
        const char *expected[] = { "name:", "install", "run", "remove" };   // unnamed: Thread() has an empty name string
        CHECK_EQ(rec.events.size(), 4u);
        for (size_t i = 0; i < rec.events.size() && i < 4; ++i)
            CHECK_STR(rec.events[i].c_str(), expected[i]);
    }

    rec.events.clear();
    {
        FuncPtrThreadZeroHandle h = runNamedThread("worker", &threadBody);
        h.waitZero();
        CHECK(!h);
        CHECK_EQ(rec.events.size(), 4u);
        if (rec.events.size() == 4) CHECK_STR(rec.events[0].c_str(), "name:worker");
    }

    // setPriority: THREAD_PRIORITY_IDLE, LOWEST, NORMAL, HIGHEST, TIME_CRITICAL
    g_gate = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    {
        FuncPtrThreadZeroHandle h = runThread(&blockingBody);
        const int expectedPriority[5] = { THREAD_PRIORITY_IDLE, THREAD_PRIORITY_LOWEST, THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_HIGHEST,
                                          THREAD_PRIORITY_TIME_CRITICAL };
        for (int p = 0; p < 5; ++p)
        {
            h->setPriority(static_cast<Thread::ePriority>(p));
            CHECK_EQ(GetThreadPriority(static_cast<HANDLE>(h->nativeHandle())), expectedPriority[p]);
        }
        CHECK(!h->done());                       // still blocked: WaitForSingleObject(handle, 0) times out
        h->setName("renamed");
        CHECK_EQ(h->getName(), std::string("renamed"));
        CHECK_STR(rec.events.back().c_str(), "name:renamed");
        SetEvent(g_gate);
        h.waitZero();
    }
    CloseHandle(g_gate);

    // the copy / assign semantics of the handle: every handle holds one reference
    {
        FuncPtrThreadZeroHandle a = runThread(&threadBody);
        FuncPtrThreadZeroHandle b = a;
        a->wait();
        CHECK_EQ(a->refCount(), 2L);             // creation ref + 2 handles - the thread's kill()
        b.zero();
        CHECK_EQ(a->refCount(), 1L);
    }

    // remove (the ExitChain callback): deletes the main thread object and clears the pointer
    Thread::remove();
    CHECK(Thread::getMainThread() == nullptr);
    Thread::setPlatform(saved == nullptr ? nullptr : saved);
    g_rec = nullptr;   // PerThreadData stays installed: the later tests register exit chain entries
}

// ---------------------------------------------------------------------------------------------------------------------
// class pools
static void testClassPools()
{
    using namespace residual;
    CHECK(classPoolCount() >= 70u);
    ClassPool *deltas = findClassPool("DeltasMessage");
    CHECK(deltas != nullptr);
    if (!deltas)
        return;
    const ClassPoolSpec &spec = deltas->spec();
    CHECK_EQ(spec.installAddr, 0xadaff0u);          // DeltasMessage::install
    CHECK_EQ(spec.removeAddr, 0xadb070u);
    CHECK_EQ(spec.newAddr, 0xadb0a0u);
    CHECK_EQ(spec.deleteAddr, 0xadb0c0u);
    CHECK_EQ(spec.elementSize, 0x78);               // MemoryBlockManager(..., true, 0x78, 0, 0, 0)
    CHECK_STR(spec.exitChainName, "DeltasMessage::remove");
    CHECK(!deltas->installed());
    deltas->install();
    CHECK(deltas->installed());
    CHECK_EQ(deltas->manager()->getElementSize(), 0x78);
    CHECK_STR(deltas->manager()->getName(), "DeltasMessage memoryBlockManager");

    // allocate / free / reuse: the last element of a new block comes out first and a freed element is handed out again
    void *a = deltas->allocate();
    void *b = deltas->allocate();
    CHECK(a && b && a != b);
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
    CHECK_EQ(static_cast<size_t>(reinterpret_cast<char *>(a) - reinterpret_cast<char *>(b)), 0x78u);   // blocks are walked downwards
#endif
    CHECK_EQ(deltas->manager()->getAllocatedCount(), 2);
    deltas->free(b);
    void *c = deltas->allocate();
    CHECK(c == b);
    deltas->free(nullptr);                          // free tests the pointer: a null delete is ignored
    deltas->free(a);
    deltas->free(c);
    CHECK_EQ(deltas->manager()->getAllocatedCount(), 0);
    CHECK(ClassPool::place(&a) == &a);              // place returns the pointer it is given

    // every spec is self-consistent and unique
    std::set<uint32_t> globals, installs;
    for (size_t i = 0; i < classPoolCount(); ++i)
    {
        const ClassPoolSpec &s = classPool(i).spec();
        CHECK(s.elementSize > 0);
        CHECK(s.managerName != nullptr && s.className != nullptr);
        CHECK(s.installAddr < s.removeAddr && s.removeAddr < s.newAddr);   // the macro lays install, remove, new, [placement new], delete out in this order
        CHECK(s.newAddr < s.deleteAddr);
        CHECK(globals.insert(s.poolGlobal).second);
        CHECK(installs.insert(s.installAddr).second);
    }

    // install everything, allocate once from each, free, remove
    installAllClassPools();
    for (size_t i = 0; i < classPoolCount(); ++i)
    {
        ClassPool &p = classPool(i);
        CHECK(p.installed());
        CHECK_EQ(p.manager()->getElementSize(), p.spec().elementSize < 4 ? 4 : p.spec().elementSize);   // elements are at least 4 bytes (free-list link)
        void *x = p.allocate();
        CHECK(x != nullptr);
        p.free(x);
    }
    // the exit chain removes the pools whose install registered it (DeltasMessage::remove, StaticCallbackEntry::remove)
    ExitChain::run();
    CHECK(!deltas->installed());
    ClassPool *callback = findClassPool("StaticCallbackEntry");
    CHECK(callback && !callback->installed());
    removeAllClassPools();
    for (size_t i = 0; i < classPoolCount(); ++i)
        CHECK(!classPool(i).installed());
}

// ---------------------------------------------------------------------------------------------------------------------
// static strings
static void testStaticStrings()
{
    using namespace residual;
    CHECK(staticStringCount() >= 150u);
    const std::string *system = findStaticString(0x01946590);   // the chat room name constant "system"
    CHECK(system && *system == "system");
    const std::string *version = findStaticString(0x01946468);
    CHECK(version && *version == "20050408-18:00");
    // the SharedObjectAttributes copy of the second translation unit: wpn_damage_min
    const std::string *wpn = findStaticString(0x0199c4f4);
    CHECK(wpn && *wpn == "wpn_damage_min");
    // every literal is non-trivial and the table keeps one object per initialiser
    std::set<const std::string *> seen;
    for (size_t i = 0; i < staticStringCount(); ++i)
    {
        const std::string &s = staticString(i);
        CHECK_STR(s.c_str(), staticStringSpec(i).literal);
        CHECK(seen.insert(&s).second);
    }
    // the second SharedObjectAttributes copy: stride 0x100 between consecutive initialisers, 12 bytes between the globals (descending);
    // the first few initialisers are claimed by other packages' indexes and are not in this table
    int present = 0;
    for (uint32_t init = 0x12418e0; init < 0x1248fe0; init += 0x100)
    {
        const StaticStringSpec *cur = nullptr, *next = nullptr;
        for (size_t i = 0; i < staticStringCount(); ++i)
        {
            if (staticStringSpec(i).initAddr == init) cur = &staticStringSpec(i);
            if (staticStringSpec(i).initAddr == init + 0x100) next = &staticStringSpec(i);
        }
        present += cur != nullptr;
        if (cur && next)
            CHECK_EQ(cur->globalAddr - next->globalAddr, 0xcu);
    }
    CHECK(present >= 80);
}

// ---------------------------------------------------------------------------------------------------------------------
// BoundConfigFile
static void configLoad(BoundConfigFile &cfg, const char *text)
{
    const std::string buffer = std::string(text) + "\n";   // loadFile appends '\n' and '\0' (size + 2 bytes)
    std::vector<char> v(buffer.begin(), buffer.end());
    v.push_back('\0');
    cfg.loadBuffer(v.data(), v.size());
}

static void testBoundConfigFile()
{
    BoundConfigFile cfg;
    cfg.install();
    CHECK(cfg.isInstalled());
    CHECK(cfg.isEmpty());
    configLoad(cfg,
               "# comment\n"
               "; another\n"
               "[Alpha]\n"
               "  one=1\n"
               "two = 2\n"
               "two = 3\n"                       // a repeated key appends a value: the 3-argument getters read the last one
               "multi = a b  \"c d\" e\n"        // several values on one line
               "joined = 5 & other = 7\n"        // '&' starts another assignment
               "tail = x ; hidden\n"
               "hash = y # hidden\n"
               "emptyq = \"\"\n"
               "hex = 0x1F\n"
               "neg = -12abc\n"
               "t1 = TRUE\n" "t2 = no\n" "t3 = 3\n"
               "f = 1.5\n"
               "[Beta]\n"
               "one = beta\n"
               "[Alpha]\n"                       // an existing section is selected again
               "late = 9\n");
    CHECK(!cfg.isEmpty());
    CHECK_EQ(cfg.getKeyInt("Alpha", "one", 99), 1);
    CHECK_EQ(cfg.getKeyInt("Alpha", "two", 99), 3);                    // last value (index = count - 1)
    CHECK_EQ(cfg.getKeyInt("Alpha", "two", 0, 99), 2);                 // with an explicit index
    CHECK_EQ(cfg.getKeyInt("Alpha", "two", 1, 99), 3);
    CHECK_EQ(cfg.getKeyInt("Alpha", "two", 2, 99), 99);                // out of range: the default
    CHECK_EQ(cfg.getKeyInt("Alpha", "two", -1, 99), 99);
    CHECK_STR(cfg.getKeyString("Alpha", "multi", 0, "?"), "a");
    CHECK_STR(cfg.getKeyString("Alpha", "multi", 1, "?"), "b");
    CHECK_STR(cfg.getKeyString("Alpha", "multi", 2, "?"), "c d");      // quoted value
    CHECK_STR(cfg.getKeyString("Alpha", "multi", 3, "?"), "e");
    CHECK_STR(cfg.getKeyString("Alpha", "multi", 4, "?"), "?");
    CHECK_STR(cfg.getKeyString("Alpha", "joined", "?"), "5");
    CHECK_STR(cfg.getKeyString("Alpha", "other", "?"), "7");
    CHECK_STR(cfg.getKeyString("Alpha", "tail", "?"), "x");
    CHECK_EQ(cfg.getSection("Alpha")->findKey("tail")->getCount(), 1);
    CHECK_STR(cfg.getKeyString("Alpha", "hash", "?"), "y");
    CHECK_STR(cfg.getKeyString("Alpha", "emptyq", "?"), "");
    CHECK_EQ(cfg.getKeyInt("Alpha", "hex", 0), 0x1F);                  // "0x" + lowercased hex digits
    CHECK_EQ(cfg.getKeyInt("Alpha", "neg", 0), -12);                   // _atoi stops at the first non digit
    CHECK(cfg.getKeyBool("Alpha", "t1", false));
    CHECK(!cfg.getKeyBool("Alpha", "t2", true));
    CHECK(cfg.getKeyBool("Alpha", "t3", false));                       // not a keyword: getAsInt() != 0
    CHECK(cfg.getKeyFloat("Alpha", "f", 0.0f) == 1.5f);
    CHECK_EQ(cfg.getKeyInt("Alpha", "late", 0), 9);
    CHECK_STR(cfg.getKeyString("Beta", "one", "?"), "beta");
    CHECK_STR(cfg.getKeyString("beta", "one", "?"), "?");              // section and key names are case sensitive
    CHECK_STR(cfg.getKeyString("Alpha", "ONE", "?"), "?");
    CHECK_EQ(cfg.getKeyInt("Missing", "x", 17), 17);
    CHECK_EQ(cfg.getKeyInt("Alpha", "missing", 17), 17);

    // command line tokens
    CHECK(cfg.loadFromCommandLine("-s Gamma k=v q=\"a b\" n=5   -s Alpha one=11"));
    CHECK_STR(cfg.getKeyString("Gamma", "k", "?"), "v");
    CHECK_STR(cfg.getKeyString("Gamma", "q", "?"), "a b");
    CHECK_EQ(cfg.getKeyInt("Gamma", "n", 0), 5);
    CHECK_EQ(cfg.getKeyInt("Alpha", "one", 0, 99), 1);
    CHECK_EQ(cfg.getKeyInt("Alpha", "one", 99), 11);                   // a repeated key appends
    cfg.removeSection("Gamma");
    CHECK(cfg.getSection("Gamma") == nullptr);

    // createSection replaces an existing section
    cfg.createSection("Beta");
    CHECK_STR(cfg.getKeyString("Beta", "one", "?"), "?");

    cfg.remove();
    CHECK(!cfg.isInstalled());
    CHECK(cfg.isEmpty());
}

// the file-level behaviour: loadFile / .include / current directory
static void testBoundConfigFileFiles()
{
    char dir[MAX_PATH];
    GetTempPathA(sizeof(dir), dir);
    const std::string base = std::string(dir) + "swg_w716_cfg_" + std::to_string(GetCurrentProcessId());
    CreateDirectoryA(base.c_str(), nullptr);
    const std::string main = base + "\\main.cfg", inc = base + "\\inc.cfg";
    FILE *f = std::fopen(inc.c_str(), "wb");
    std::fputs("[Inc]\r\nvalue = from_include\r\n", f);
    std::fclose(f);
    f = std::fopen(main.c_str(), "wb");
    std::fputs("[Main]\r\nbefore = 1\r\n.include \"", f);
    std::fputs(inc.c_str(), f);
    std::fputs("\"\r\nafter = 2\r\n   [Spaced]\r\n\tkey = v", f);   // no trailing newline: loadFile appends one
    std::fclose(f);

    BoundConfigFile cfg;
    cfg.install();
    CHECK(cfg.loadFile(main.c_str()));
    CHECK_EQ(cfg.getKeyInt("Main", "before", 0), 1);
    CHECK_STR(cfg.getKeyString("Inc", "value", "?"), "from_include");
    CHECK_EQ(cfg.getKeyInt("Main", "after", 0), 2);                    // the include restores the current section
    CHECK_STR(cfg.getKeyString("Spaced", "key", "?"), "v");            // leading blanks skipped before the section header
    CHECK(!cfg.loadFile((base + "\\missing.cfg").c_str()));
    DeleteFileA(main.c_str());
    DeleteFileA(inc.c_str());
    RemoveDirectoryA(base.c_str());
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testThreadLayout();
    std::printf("  thread layout done\n");
    testThread();
    std::printf("  thread done\n");
    testClassPools();
    std::printf("  class pools done\n");
    testStaticStrings();
    std::printf("  static strings done\n");
    testBoundConfigFile();
    std::printf("  bound config done\n");
    testBoundConfigFileFiles();
    std::printf("sweep_shared_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
