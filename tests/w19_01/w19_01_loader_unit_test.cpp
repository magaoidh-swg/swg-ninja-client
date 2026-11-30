// w19_01_loader_unit_test.cpp -- the asynchronous loader (src/shared/sharedFile/asynchronousLoader) with a DETERMINISTIC worker, and the
// client TreeFile's file caches (src/shared/file/TreeFile.cpp: TreeFile::open / addCachedFile / clearCachedFiles / cacheFile).
//
// The expectations come from the behaviour of the original client, not from the code under test:
//   1. install                  nothing without [SharedFile] enableAsynchronousLoader / without the data file; the extension table (a name that carries a whole file
//                               name keeps the part after its last '.'), one file map entry per LOAD list keyed by its first record (first insertion wins)
//   2. add                      an unknown name runs the callback at once; a known one (after TreeFile::fixUpFileName: case, '\') queues a request; nothing is
//                               called back before processCallbacks; isIdle is false while a request is pending or completed
//   3. the worker               a record with a fetch function that finds the resource keeps the resource (no read); one without reads the file; a read file of
//                               an extension with a fetch function marks the record alreadyCached, so a second request sharing it does not read it again while
//                               the first holds it; FIFO
//   4. processCallbacks         the request's files are handed to the TreeFile (addCachedFile) for the callback and cleared after it; resources are released;
//                               alreadyCached is reset; the cached byte count returns to 0; [SharedFile] asynchronousLoaderCallbacksPerFrame limits the callbacks of
//                               one call
//   5. remove                   cancels the callback of a pending / completed request; its files are still freed and its resources released
//   6. postponing               above 0x800000 cached bytes a request waits (getNumberOfPostponedRequests) until processCallbacks frees the bytes and signals
//   7. enable / disable         move one counter; isEnabled is installed && counter == 0
//   8. the thread priority      the switch of install + Thread::setPriority (the table { -15, -2, 0, 2, 15 })
//   9. the client TreeFile      readCachedFile (stored bytes), addCachedFile / open (served once, then the disk), clearCachedFiles, cacheFile (the search cache:
//                               served before the disk for the rest of the run; 0 for a cached or missing file)
//  10. the client binding       AsynchronousLoaderTreeFile::install reads the ASYN file through the client TreeFile / Iff and [SharedFile] from the client
//                               ConfigFile; a callback reads the bytes the worker read even when the file on disk changed in between
#include "AsynchronousLoader.h"
#include "AsynchronousLoaderTreeFile.h"
#include "ConfigFile.h"
#include "ExitChain.h"
#include "PerThreadData.h"
#include "TestHarness.h"
#include "TreeFile.h"
#include "TreeFileName.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

// the [SharedFile] keys (ConfigSharedFile::install reads them through SharedFileConfig::Source)
#include "../../src/shared/sharedFile/ConfigSharedFile.h"

namespace
{
    class TestConfig : public SharedFileConfig::Source
    {
    public:
        std::map<std::string, std::string> keys;
        int getKeyInt(const char *, const char *key, int, int defaultValue) const override
        {
            std::map<std::string, std::string>::const_iterator i = keys.find(key);
            return i == keys.end() ? defaultValue : std::atoi(i->second.c_str());
        }
        bool getKeyBool(const char *, const char *key, int, bool defaultValue) const override
        {
            std::map<std::string, std::string>::const_iterator i = keys.find(key);
            return i == keys.end() ? defaultValue : std::atoi(i->second.c_str()) != 0;
        }
        const char *getKeyString(const char *, const char *key, int index, const char *defaultValue) const override
        {
            std::map<std::string, std::string>::const_iterator i = keys.find(key);
            return (i == keys.end() || index != 0) ? defaultValue : i->second.c_str();
        }
    };
    TestConfig g_config;
    void setKeys(const std::map<std::string, std::string> &keys)
    {
        g_config.keys = keys;
        SharedFileConfig::setSource(&g_config);
        ConfigSharedFile::install();
    }

    // ---- a deterministic file system: an in-memory file table, reads that wait on a gate the test opens ----------------------------------------------------
    struct FakeFile { std::string name; int bytes; };
    std::map<std::string, int> g_fileSizes;                 // name -> the number of bytes "read"
    std::mutex g_mutex;
    std::vector<std::string> g_reads;                       // worker thread reads, in order
    std::vector<std::string> g_cachedNow;                   // the files handed to the TreeFile right now
    std::vector<std::string> g_cachedDuringCallback;        // what the last callback saw
    int g_clears = 0;
    int g_destroyed = 0;
    HANDLE g_gate;                                          // manual reset: closed = the worker waits in openFile
    AsynchronousLoader::DataFile g_dataFile;
    bool g_haveDataFile = true;

    bool fakeReadDataFile(const char *, AsynchronousLoader::DataFile &out)
    {
        if (!g_haveDataFile)
            return false;
        out = g_dataFile;
        return true;
    }
    volatile LONG g_opensEntered = 0;
    bool threadInsideRead() { return g_opensEntered > 0; }
    void *fakeOpenFile(const char *fileName, int &bytes)
    {
        InterlockedIncrement(&g_opensEntered);
        WaitForSingleObject(g_gate, INFINITE);
        std::map<std::string, int>::const_iterator i = g_fileSizes.find(fileName);
        if (i == g_fileSizes.end())
            return nullptr;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_reads.push_back(fileName);
        }
        bytes = i->second;
        return new FakeFile{ fileName, i->second };
    }
    int fakeGetFileBytes(const void *file) { return static_cast<const FakeFile *>(file)->bytes; }
    void fakeAddCachedFile(const char *fileName, void *file)
    {
        g_cachedNow.push_back(fileName);
        delete static_cast<FakeFile *>(file);   // the TreeFile owns it from here on
    }
    void fakeClearCachedFiles() { ++g_clears; g_cachedNow.clear(); }
    void fakeDestroyFile(void *file) { ++g_destroyed; delete static_cast<FakeFile *>(file); }
    void fakeFixUp(const char *fileName, char *out) { TreeFileName::fixUp(out, fileName); }
    const AsynchronousLoader::FileSystem g_fakeFileSystem = { &fakeReadDataFile, &fakeOpenFile, &fakeGetFileBytes, &fakeAddCachedFile, &fakeClearCachedFiles,
                                                              &fakeDestroyFile, &fakeFixUp };

    // the data file: a string pool with the extensions and the records, LOAD lists of record offsets
    struct DataFileBuilder
    {
        AsynchronousLoader::DataFile data;
        std::map<std::string, int> records;
        int addString(const std::string &s)
        {
            const int offset = static_cast<int>(data.names.size());
            data.names.insert(data.names.end(), s.begin(), s.end());
            data.names.push_back(0);
            return offset;
        }
        void addExtension(const std::string &s) { data.extensionOffsets.push_back(addString(s)); }
        int record(const std::string &name, int extension)
        {
            std::map<std::string, int>::const_iterator i = records.find(name);
            if (i != records.end())
                return i->second;
            const int offset = static_cast<int>(data.names.size());
            data.names.push_back(0);                                  // alreadyCached
            data.names.push_back(static_cast<char>(extension));      // extension index
            data.names.insert(data.names.end(), name.begin(), name.end());
            data.names.push_back(0);
            records[name] = offset;
            return offset;
        }
        void addList(const std::vector<std::pair<std::string, int>> &files)
        {
            std::vector<int> list;
            for (size_t i = 0; i < files.size(); ++i)
                list.push_back(record(files[i].first, files[i].second));
            data.fileRecordLists.push_back(list);
        }
    };

    // callbacks: each records its tag and what was cached while it ran
    std::vector<std::string> g_callbacks;
    std::map<std::string, std::vector<std::string>> g_cachedSeen;
    void callback(void *data)
    {
        const std::string tag = static_cast<const char *>(data);
        g_callbacks.push_back(tag);
        g_cachedSeen[tag] = g_cachedNow;
    }

    // fetch / release: "txt" never finds a loaded resource (so its files are read), "res" finds one for every name that starts with "loaded"
    int g_fetches = 0, g_releases = 0;
    const void *txtFetch(const char *) { ++g_fetches; return nullptr; }
    void txtRelease(const void *) { ++g_releases; }
    const void *resFetch(const char *name) { ++g_fetches; return std::strncmp(name, "loaded", 6) == 0 ? name : nullptr; }
    void resRelease(const void *) { ++g_releases; }

    int readCount()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        return static_cast<int>(g_reads.size());
    }
    bool waitFor(bool (*condition)(), int milliseconds = 5000)
    {
        for (int i = 0; i < milliseconds; ++i)
        {
            if (condition())
                return true;
            Sleep(1);
        }
        return condition();
    }
    int g_expectedFilesRead = 0;
    bool filesReadReached() { return AsynchronousLoader::getNumberOfFilesRead() >= g_expectedFilesRead; }
    int g_expectedPostponed = 0;
    bool postponedReached() { return AsynchronousLoader::getNumberOfPostponedRequests() >= g_expectedPostponed; }
    void drain()
    {
        for (int i = 0; i < 5000 && !AsynchronousLoader::isIdle(); ++i)
        {
            AsynchronousLoader::processCallbacks();
            Sleep(1);
        }
        AsynchronousLoader::processCallbacks();
    }

    static char kTagUnknown[] = "unknown";
    static char kTagA[] = "A";
    static char kTagB[] = "B";
    static char kTagC[] = "C";
    static char kTagD[] = "D";
    static char kTagE[] = "E";
    static char kTagBig[] = "big";
    static char kTagSmall[] = "small";

    // ============================================================================================================================================================
    void testCore()
    {
        std::printf("-- 1. install\n");
        DataFileBuilder b;
        b.addExtension("txt");                       // 0
        b.addExtension("res");                       // 1
        b.addExtension("shader/whole_name.sht");     // 2: the extension is the part after the last '.'
        b.addExtension("bin");                       // 3
        b.addList({ { "dir/a.txt", 0 }, { "dir/shared.txt", 0 }, { "loaded_texture.res", 1 }, { "missing_texture.res", 1 } });
        b.addList({ { "dir/b.txt", 0 }, { "dir/shared.txt", 0 } });
        b.addList({ { "dir/c.txt", 0 }, { "dir/shared.txt", 0 } });
        b.addList({ { "dir/a.txt", 0 }, { "dir/other.txt", 0 } });   // the same key as the first list: the first insertion stays
        b.addList({ { "big.bin", 3 } });
        b.addList({ { "small.bin", 3 } });
        g_dataFile = b.data;
        g_fileSizes = { { "dir/a.txt", 10 }, { "dir/b.txt", 20 }, { "dir/c.txt", 30 }, { "dir/shared.txt", 5 }, { "missing_texture.res", 7 }, { "dir/other.txt", 3 },
                        { "big.bin", 0x900000 }, { "small.bin", 4 } };

        AsynchronousLoader::setFileSystem(&g_fakeFileSystem);
        setKeys({ { "enableAsynchronousLoader", "0" } });
        AsynchronousLoader::install("misc/data.iff");
        CHECK(!AsynchronousLoader::isInstalled());                  // [SharedFile] enableAsynchronousLoader=0: install returns at once
        setKeys({});
        g_haveDataFile = false;
        AsynchronousLoader::install("misc/data.iff");
        CHECK(!AsynchronousLoader::isInstalled());                  // Iff::open(name, true) failed
        CHECK(!AsynchronousLoader::isEnabled());
        g_haveDataFile = true;
        AsynchronousLoader::install("misc/data.iff");
        CHECK(AsynchronousLoader::isInstalled());
        CHECK(AsynchronousLoader::isEnabled());
        CHECK(AsynchronousLoader::isIdle());
        CHECK_EQ(AsynchronousLoader::getEnabledCounter(), 0);
        CHECK_EQ(AsynchronousLoader::getNumberOfExtensions(), 4);
        CHECK_EQ(AsynchronousLoader::getNumberOfFileRecordLists(), 5);   // six lists, one key twice
        AsynchronousLoader::bindFetchReleaseFunctions("txt", &txtFetch, &txtRelease);
        AsynchronousLoader::bindFetchReleaseFunctions("res", &resFetch, &resRelease);
        AsynchronousLoader::bindFetchReleaseFunctions("unknown", &txtFetch, &txtRelease);   // no such extension: ignored
        CHECK(AsynchronousLoader::isExtensionBound("txt"));
        CHECK(AsynchronousLoader::isExtensionBound("res"));
        CHECK(!AsynchronousLoader::isExtensionBound("sht"));
        AsynchronousLoader::bindFetchReleaseFunctions("sht", &txtFetch, &txtRelease);
        CHECK(AsynchronousLoader::isExtensionBound("sht"));         // "shader/whole_name.sht" -> "sht"
        CHECK(!AsynchronousLoader::isExtensionBound("bin"));

        std::printf("-- 2. add\n");
        AsynchronousLoader::add("dir/nothing.txt", &callback, kTagUnknown);
        CHECK_EQ(g_callbacks.size(), 1u);                           // unknown: the callback ran at once
        CHECK_EQ(AsynchronousLoader::getNumberOfRequestsSubmitted(), 0);
        CHECK(AsynchronousLoader::isIdle());
        g_callbacks.clear();

        std::printf("-- 3. the worker (reads held at the gate)\n");
        ResetEvent(g_gate);
        AsynchronousLoader::add("DIR\\A.txt", &callback, kTagA);    // TreeFile::fixUpFileName: "dir/a.txt"
        AsynchronousLoader::add("dir/b.txt", &callback, kTagB);
        CHECK_EQ(AsynchronousLoader::getNumberOfRequestsSubmitted(), 2);
        CHECK(!AsynchronousLoader::isIdle());
        AsynchronousLoader::processCallbacks();                     // nothing completed yet
        CHECK(g_callbacks.empty());
        CHECK_EQ(readCount(), 0);
        SetEvent(g_gate);
        g_expectedFilesRead = 4;                                    // A: a, shared, missing_texture (loaded_texture is a resource);  B: b (shared is alreadyCached)
        CHECK(waitFor(&filesReadReached));
        Sleep(20);
        CHECK_EQ(AsynchronousLoader::getNumberOfFilesRead(), 4);
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            const std::vector<std::string> expected = { "dir/a.txt", "dir/shared.txt", "missing_texture.res", "dir/b.txt" };
            CHECK(g_reads == expected);
        }
        CHECK_EQ(AsynchronousLoader::getNumberOfCachedBytes(), 10 + 5 + 7 + 20);
        CHECK(g_callbacks.empty());                                 // only processCallbacks calls back
        CHECK(!AsynchronousLoader::isIdle());

        std::printf("-- 4. processCallbacks\n");
        AsynchronousLoader::processCallbacks();
        {
            const std::vector<std::string> expected = { "A", "B" };
            CHECK(g_callbacks == expected);
        }
        {
            const std::vector<std::string> seenA = { "dir/a.txt", "dir/shared.txt", "missing_texture.res" };
            const std::vector<std::string> seenB = { "dir/b.txt" };
            CHECK(g_cachedSeen["A"] == seenA);                      // TreeFile::addCachedFile before the callback
            CHECK(g_cachedSeen["B"] == seenB);
        }
        CHECK_EQ(g_clears, 2);                                      // TreeFile::clearCachedFiles after every callback
        CHECK(g_cachedNow.empty());
        CHECK_EQ(g_releases, 1);                                    // loaded_texture.res: fetched on the thread, released after the callback
        CHECK_EQ(AsynchronousLoader::getNumberOfCachedBytes(), 0);
        CHECK(AsynchronousLoader::isIdle());
        CHECK_EQ(AsynchronousLoader::getNumberOfCallbacksRun(), 2);
        // alreadyCached was reset by processCallbacks: a third request sharing dir/shared.txt reads it again
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_reads.clear();
        }
        AsynchronousLoader::add("dir/c.txt", &callback, kTagC);
        drain();
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            const std::vector<std::string> expected = { "dir/c.txt", "dir/shared.txt" };
            CHECK(g_reads == expected);
        }
        CHECK_EQ(g_callbacks.size(), 3u);

        std::printf("-- 4b. [SharedFile] asynchronousLoaderCallbacksPerFrame\n");
        setKeys({ { "asynchronousLoaderCallbacksPerFrame", "1" } });
        g_callbacks.clear();
        ResetEvent(g_gate);
        AsynchronousLoader::add("dir/a.txt", &callback, kTagA);
        AsynchronousLoader::add("dir/b.txt", &callback, kTagB);
        AsynchronousLoader::add("dir/c.txt", &callback, kTagC);
        g_expectedFilesRead = AsynchronousLoader::getNumberOfFilesRead() + 5;   // a shared missing / b (shared held by A) / c (shared held by A)
        SetEvent(g_gate);
        CHECK(waitFor(&filesReadReached));
        Sleep(20);
        AsynchronousLoader::processCallbacks();
        CHECK_EQ(g_callbacks.size(), 1u);                           // one callback per call
        AsynchronousLoader::processCallbacks();
        CHECK_EQ(g_callbacks.size(), 2u);
        AsynchronousLoader::processCallbacks();
        CHECK_EQ(g_callbacks.size(), 3u);
        CHECK(AsynchronousLoader::isIdle());
        setKeys({});

        std::printf("-- 5. remove\n");
        g_callbacks.clear();
        const int releasesBefore = g_releases;
        const int destroyedBefore = g_destroyed;
        // the thread is held inside C's first read, so D is certainly still pending when its callback is removed
        const int filesBefore = AsynchronousLoader::getNumberOfFilesRead();
        ResetEvent(g_gate);
        g_opensEntered = 0;
        AsynchronousLoader::add("dir/c.txt", &callback, kTagC);     // the holder: c.txt, shared.txt
        CHECK(waitFor(&threadInsideRead));
        AsynchronousLoader::add("dir/a.txt", &callback, kTagD);     // pending
        AsynchronousLoader::remove(&callback, kTagD);
        AsynchronousLoader::add("dir/b.txt", &callback, kTagE);
        SetEvent(g_gate);
        g_expectedFilesRead = filesBefore + 3;                      // C: c, shared; D: nothing (no callback when the thread takes it); E: b (shared is held by C)
        CHECK(waitFor(&filesReadReached));
        Sleep(20);
        CHECK_EQ(AsynchronousLoader::getNumberOfFilesRead(), filesBefore + 3);
        AsynchronousLoader::remove(&callback, kTagE);               // completed, not called back yet
        drain();
        {
            const std::vector<std::string> expected = { "C" };
            CHECK(g_callbacks == expected);
        }
        CHECK_EQ(g_releases, releasesBefore);                       // D read nothing, C's and E's lists have no resource
        CHECK_EQ(g_destroyed, destroyedBefore + 1);                 // E's file was never handed over: deleted
        CHECK_EQ(AsynchronousLoader::getNumberOfRequestsCancelled(), 2);   // D and E
        CHECK_EQ(AsynchronousLoader::getNumberOfCachedBytes(), 0);
        CHECK(AsynchronousLoader::isIdle());

        std::printf("-- 6. postponing above 0x800000 cached bytes\n");
        g_callbacks.clear();
        AsynchronousLoader::add("big.bin", &callback, kTagBig);
        g_expectedFilesRead = AsynchronousLoader::getNumberOfFilesRead() + 1;
        CHECK(waitFor(&filesReadReached));
        Sleep(20);
        CHECK(AsynchronousLoader::getNumberOfCachedBytes() > 0x800000);
        AsynchronousLoader::add("small.bin", &callback, kTagSmall);
        g_expectedPostponed = 1;
        CHECK(waitFor(&postponedReached));
        Sleep(20);
        CHECK(AsynchronousLoader::getNumberOfPostponedRequests() >= 1);
        CHECK_EQ(g_callbacks.size(), 0u);
        drain();
        {
            const std::vector<std::string> expected = { "big", "small" };
            CHECK(g_callbacks == expected);
        }
        CHECK_EQ(AsynchronousLoader::getNumberOfPostponedRequests(), 0);
        CHECK_EQ(AsynchronousLoader::getNumberOfCachedBytes(), 0);

        std::printf("-- 7. enable / disable\n");
        AsynchronousLoader::disable();
        CHECK(!AsynchronousLoader::isEnabled());
        AsynchronousLoader::disable();
        CHECK_EQ(AsynchronousLoader::getEnabledCounter(), -2);
        AsynchronousLoader::enable();
        CHECK(!AsynchronousLoader::isEnabled());
        AsynchronousLoader::enable();
        CHECK(AsynchronousLoader::isEnabled());
        AsynchronousLoader::enable();
        CHECK(!AsynchronousLoader::isEnabled());                    // counter 1: not 0
        AsynchronousLoader::disable();
        CHECK(AsynchronousLoader::isEnabled());

        AsynchronousLoader::shutdown();
        CHECK(!AsynchronousLoader::isInstalled());
        CHECK(!AsynchronousLoader::isEnabled());
        CHECK(AsynchronousLoader::isIdle());

        std::printf("-- 8. the thread priority (switch table)\n");
        CHECK_EQ(AsynchronousLoader::getThreadPriorityForConfigValue(-2), -15);
        CHECK_EQ(AsynchronousLoader::getThreadPriorityForConfigValue(-1), -2);
        CHECK_EQ(AsynchronousLoader::getThreadPriorityForConfigValue(0), 0);
        CHECK_EQ(AsynchronousLoader::getThreadPriorityForConfigValue(1), 2);
        CHECK_EQ(AsynchronousLoader::getThreadPriorityForConfigValue(2), 15);
        CHECK_EQ(AsynchronousLoader::getThreadPriorityForConfigValue(3), 0);
        CHECK_EQ(AsynchronousLoader::getThreadPriorityForConfigValue(-3), 0);
    }

    // ============================================================================================================================================================
    std::string g_dir;
    void writeFile(const std::string &path, const std::string &content)
    {
        FILE *f = std::fopen(path.c_str(), "wb");
        if (f)
        {
            std::fwrite(content.data(), 1, content.size(), f);
            std::fclose(f);
        }
    }
    std::string text(const std::vector<uint8_t> &bytes) { return std::string(bytes.begin(), bytes.end()); }

    void testTreeFile()
    {
        std::printf("-- 9. the client TreeFile caches\n");
        TreeFile vfs;
        vfs.addSearchPath(g_dir, 1);
        CreateDirectoryA((g_dir + "\\data").c_str(), nullptr);
        writeFile(g_dir + "\\data\\one.txt", "first");
        writeFile(g_dir + "\\data\\two.txt", "second content");

        TreeFile::CachedFile file;
        CHECK(vfs.readCachedFile("data/one.txt", file));
        CHECK_EQ(text(file.data), std::string("first"));
        CHECK(!file.compressed);
        CHECK_EQ(file.length, 5u);
        CHECK(!vfs.readCachedFile("data/none.txt", file));

        // addCachedFile: open takes it once (empties the map entry), then reads the disk again
        std::unique_ptr<TreeFile::CachedFile> handed(new TreeFile::CachedFile);
        handed->data = std::vector<uint8_t>{ 'c', 'a', 'c', 'h', 'e', 'd' };
        handed->length = 6;
        vfs.addCachedFile("data/one.txt", std::move(handed));
        std::unique_ptr<TreeFile::CachedFile> second(new TreeFile::CachedFile);
        second->data = std::vector<uint8_t>{ 'x' };
        second->length = 1;
        vfs.addCachedFile("DATA\\ONE.TXT", std::move(second));      // the same name: the first file stays
        CHECK_EQ(vfs.getNumberOfCachedFiles(), 1u);
        std::vector<uint8_t> bytes;
        CHECK(vfs.open("data/one.txt", bytes));
        CHECK_EQ(text(bytes), std::string("cached"));
        CHECK_EQ(vfs.getNumberOfCachedFiles(), 0u);
        CHECK(vfs.open("data/one.txt", bytes));
        CHECK_EQ(text(bytes), std::string("first"));
        std::unique_ptr<TreeFile::CachedFile> third(new TreeFile::CachedFile);
        third->data = std::vector<uint8_t>{ 'y' };
        third->length = 1;
        vfs.addCachedFile("data/two.txt", std::move(third));
        vfs.clearCachedFiles();
        CHECK_EQ(vfs.getNumberOfCachedFiles(), 0u);
        CHECK(vfs.open("data/two.txt", bytes));
        CHECK_EQ(text(bytes), std::string("second content"));

        // cacheFile: the search cache keeps the bytes for the rest of the run and comes first
        CHECK_EQ(vfs.cacheFile("data/two.txt"), 14);
        CHECK_EQ(vfs.cacheFile("Data/Two.txt"), 0);                  // cached already
        CHECK_EQ(vfs.cacheFile("data/none.txt"), 0);
        CHECK_EQ(vfs.getNumberOfSearchCacheFiles(), 1u);
        CHECK_EQ(vfs.getSearchCacheBytes(), 14u);
        writeFile(g_dir + "\\data\\two.txt", "changed on disk");
        CHECK(vfs.open("data/two.txt", bytes));
        CHECK_EQ(text(bytes), std::string("second content"));
        CHECK(vfs.open("data/two.txt", bytes));                       // every open, not once
        CHECK_EQ(text(bytes), std::string("second content"));

        // TreeFile moves with its caches
        TreeFile moved(std::move(vfs));
        CHECK(moved.open("data/two.txt", bytes));
        CHECK_EQ(text(bytes), std::string("second content"));
    }

    // ---- 10: an IFF writer for the ASYN file (FORM / chunk sizes are big-endian) -------------------------------------------------------------------------------
    void put32be(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xff)); }
    void put32le(std::string &s, int32_t v) { for (int i = 0; i < 4; ++i) s.push_back(static_cast<char>((static_cast<uint32_t>(v) >> (8 * i)) & 0xff)); }
    std::string chunk(const char *tag, const std::string &payload)
    {
        std::string s(tag, 4);
        put32be(s, static_cast<uint32_t>(payload.size()));
        return s + payload;
    }
    std::string form(const char *type, const std::string &payload)
    {
        std::string s("FORM", 4);
        put32be(s, static_cast<uint32_t>(payload.size() + 4));
        return s + std::string(type, 4) + payload;
    }

    std::string g_seenInCallback;
    const TreeFile *g_callbackFiles = nullptr;
    void bindingCallback(void *)
    {
        std::vector<uint8_t> bytes;
        if (g_callbackFiles && g_callbackFiles->open("asyn/model.txt", bytes))
            g_seenInCallback = text(bytes);
    }
    bool bindingFilesRead() { return AsynchronousLoader::getNumberOfFilesRead() >= 2; }

    void testBinding()
    {
        std::printf("-- 10. the client binding (AsynchronousLoaderTreeFile)\n");
        CreateDirectoryA((g_dir + "\\misc").c_str(), nullptr);
        CreateDirectoryA((g_dir + "\\asyn").c_str(), nullptr);
        DataFileBuilder b;
        b.addExtension("txt");
        b.addExtension("dds");
        b.addList({ { "asyn/model.txt", 0 }, { "asyn/skin.dds", 1 } });
        std::string names(b.data.names.begin(), b.data.names.end());
        std::string extn, load;
        for (size_t i = 0; i < b.data.extensionOffsets.size(); ++i)
            put32le(extn, b.data.extensionOffsets[i]);
        for (size_t i = 0; i < b.data.fileRecordLists.size(); ++i)
        {
            put32le(load, static_cast<int32_t>(b.data.fileRecordLists[i].size()));
            for (size_t j = 0; j < b.data.fileRecordLists[i].size(); ++j)
                put32le(load, b.data.fileRecordLists[i][j]);
        }
        writeFile(g_dir + "\\misc\\asynchronous_loader_data_2.iff", form("ASYN", form("0001", chunk("NAME", names) + chunk("EXTN", extn) + chunk("LOAD", load))));
        writeFile(g_dir + "\\asyn\\model.txt", "model as the thread read it");
        writeFile(g_dir + "\\asyn\\skin.dds", "pixels");

        TreeFile vfs;
        vfs.addSearchPath(g_dir, 1);
        ConfigFile config;
        config.loadString("[SharedFile]\n\tasynchronousLoaderPriority=-1\n\tasynchronousLoaderCallbacksPerFrame=3\n", ".", "<test>");
        AsynchronousLoaderTreeFile::install(&vfs, &config);
        CHECK_EQ(ConfigSharedFile::getAsynchronousLoaderPriority(), -1);
        CHECK_EQ(ConfigSharedFile::getAsynchronousLoaderCallbacksPerFrame(), 3);
        CHECK(ConfigSharedFile::getEnableAsynchronousLoader());
        AsynchronousLoader::install("misc/asynchronous_loader_data_2.iff");
        CHECK(AsynchronousLoader::isInstalled());
        CHECK_EQ(AsynchronousLoader::getNumberOfExtensions(), 2);
        CHECK_EQ(AsynchronousLoader::getNumberOfFileRecordLists(), 1);

        g_callbackFiles = &vfs;
        AsynchronousLoader::add("asyn/model.txt", &bindingCallback, nullptr);
        CHECK(waitFor(&bindingFilesRead));
        Sleep(20);
        writeFile(g_dir + "\\asyn\\model.txt", "model changed on disk after the read");
        CHECK(g_seenInCallback.empty());
        drain();
        CHECK_EQ(g_seenInCallback, std::string("model as the thread read it"));   // the TreeFile served the file the thread read (addCachedFile)
        CHECK_EQ(vfs.getNumberOfCachedFiles(), 0u);                                 // and cleared the rest after the callback
        std::vector<uint8_t> bytes;
        CHECK(vfs.open("asyn/model.txt", bytes));
        CHECK_EQ(text(bytes), std::string("model changed on disk after the read"));
        AsynchronousLoader::shutdown();
        g_callbackFiles = nullptr;

        // a malformed data file leaves the loader uninstalled
        writeFile(g_dir + "\\misc\\asynchronous_loader_data_1.iff", form("ASYN", form("0002", chunk("NAME", names))));
        AsynchronousLoader::install("misc/asynchronous_loader_data_1.iff");
        CHECK(!AsynchronousLoader::isInstalled());
        AsynchronousLoader::install("misc/asynchronous_loader_data_9.iff");
        CHECK(!AsynchronousLoader::isInstalled());
        SharedFileConfig::setSource(nullptr);
        ConfigSharedFile::install();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    g_gate = CreateEventA(nullptr, TRUE, TRUE, nullptr);
    char temp[MAX_PATH];
    GetTempPathA(MAX_PATH, temp);
    g_dir = std::string(temp) + "w19_01_loader_unit_" + std::to_string(GetCurrentProcessId());
    CreateDirectoryA(g_dir.c_str(), nullptr);

    testCore();
    testTreeFile();
    testBinding();

    // the temporary files
    for (const char *f : { "\\data\\one.txt", "\\data\\two.txt", "\\misc\\asynchronous_loader_data_2.iff", "\\misc\\asynchronous_loader_data_1.iff", "\\asyn\\model.txt",
                           "\\asyn\\skin.dds" })
        DeleteFileA((g_dir + f).c_str());
    for (const char *d : { "\\data", "\\misc", "\\asyn", "" })
        RemoveDirectoryA((g_dir + d).c_str());
    CloseHandle(g_gate);
    ExitChain::run();

    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
