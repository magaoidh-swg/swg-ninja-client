// sharedfile_unit_test.cpp -- behaviour tests of the sharedFile (bound) library on synthetic fixtures.
// The expected values are derived by hand from the behaviour of the original (see the comments).
#include "AbstractFile.h"
#include "AsynchronousLoader.h"
#include "AsynchronousLoaderSharedFile.h"
#include "ConfigSharedFile.h"
#include "CrcString.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "FileClasses.h"
#include "FileNameUtils.h"
#include "FileStreamer.h"
#include "IndentedFileWriter.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "SetupSharedFile.h"
#include "TestHarness.h"
#include "TreeFile.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace
{
    // ---- configuration source ------------------------------------------------------------------------------------------
    struct TestConfig : SharedFileConfig::Source
    {
        std::map<std::string, std::vector<std::string> > values;
        void add(const std::string &key, const std::string &value) { values[key].push_back(value); }
        const std::string *find(const char *key, int index) const
        {
            std::map<std::string, std::vector<std::string> >::const_iterator i = values.find(key);
            if (i == values.end() || index < 0 || index >= static_cast<int>(i->second.size()))
                return nullptr;
            return &i->second[static_cast<size_t>(index)];
        }
        int getKeyInt(const char *, const char *key, int index, int d) const { const std::string *s = find(key, index); return s ? std::atoi(s->c_str()) : d; }
        bool getKeyBool(const char *, const char *key, int index, bool d) const { const std::string *s = find(key, index); return s ? (*s == "1" || *s == "true") : d; }
        const char *getKeyString(const char *, const char *key, int index, const char *d) const { const std::string *s = find(key, index); return s ? s->c_str() : d; }
    };

    // ---- fixtures ------------------------------------------------------------------------------------------------------
    std::string g_root;

    void put32(std::vector<uint8_t> &v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); }

    // zlib stream made of stored deflate blocks (valid for any inflater)
    std::vector<uint8_t> zlibStore(const std::vector<uint8_t> &in)
    {
        std::vector<uint8_t> out = { 0x78, 0x01 };
        size_t pos = 0;
        do
        {
            const size_t n = std::min<size_t>(in.size() - pos, 65535);
            const bool last = pos + n >= in.size();
            out.push_back(last ? 1 : 0);
            out.push_back(static_cast<uint8_t>(n)); out.push_back(static_cast<uint8_t>(n >> 8));
            out.push_back(static_cast<uint8_t>(~n)); out.push_back(static_cast<uint8_t>((~n) >> 8));
            out.insert(out.end(), in.begin() + static_cast<long>(pos), in.begin() + static_cast<long>(pos + n));
            pos += n;
        } while (pos < in.size());
        uint32_t a = 1, b = 0;
        for (size_t i = 0; i < in.size(); ++i) { a = (a + in[i]) % 65521; b = (b + a) % 65521; }
        const uint32_t adler = (b << 16) | a;
        out.push_back(static_cast<uint8_t>(adler >> 24)); out.push_back(static_cast<uint8_t>(adler >> 16));
        out.push_back(static_cast<uint8_t>(adler >> 8)); out.push_back(static_cast<uint8_t>(adler));
        return out;
    }

    struct TreMember { std::string name; std::vector<uint8_t> data; bool compress; bool tombstone; };

    void writeFile(const std::string &path, const std::vector<uint8_t> &bytes)
    {
        FILE *f = std::fopen(path.c_str(), "wb");
        if (f)
        {
            std::fwrite(bytes.data(), 1, bytes.size(), f);
            std::fclose(f);
        }
    }

    // TRE with an arbitrary version tag (installed archives are "0005"); compressed members use stored-block zlib streams
    void writeTre(const std::string &path, std::vector<TreMember> members, uint32_t version = 0x30303035u, bool compressToc = false)
    {
        std::sort(members.begin(), members.end(), [](const TreMember &a, const TreMember &b) {
            const uint32_t ca = CrcString::rawCrc(a.name.c_str()), cb = CrcString::rawCrc(b.name.c_str());
            if (ca != cb) return ca < cb;
            return _stricmp(a.name.c_str(), b.name.c_str()) < 0;
        });
        std::vector<uint8_t> data, toc, names;
        const uint32_t base = 36;
        for (size_t i = 0; i < members.size(); ++i)
        {
            const TreMember &m = members[i];
            uint32_t offset = 0, length = 0, compressedLength = 0, compressor = 0;
            if (!m.tombstone)
            {
                offset = base + static_cast<uint32_t>(data.size());
                length = static_cast<uint32_t>(m.data.size());
                if (m.compress)
                {
                    const std::vector<uint8_t> z = zlibStore(m.data);
                    data.insert(data.end(), z.begin(), z.end());
                    compressor = 2;
                    compressedLength = static_cast<uint32_t>(z.size());
                }
                else
                    data.insert(data.end(), m.data.begin(), m.data.end());
            }
            put32(toc, CrcString::rawCrc(m.name.c_str())); put32(toc, length); put32(toc, offset); put32(toc, compressor);
            put32(toc, compressedLength); put32(toc, static_cast<uint32_t>(names.size()));
            names.insert(names.end(), m.name.begin(), m.name.end());
            names.push_back(0);
        }
        const std::vector<uint8_t> tocOut = compressToc ? zlibStore(toc) : toc;
        const std::vector<uint8_t> namesOut = compressToc ? zlibStore(names) : names;
        std::vector<uint8_t> file;
        put32(file, 0x54524545u); put32(file, version);
        put32(file, static_cast<uint32_t>(members.size()));
        put32(file, base + static_cast<uint32_t>(data.size()));
        put32(file, compressToc ? 2 : 0); put32(file, static_cast<uint32_t>(tocOut.size()));
        put32(file, compressToc ? 2 : 0); put32(file, static_cast<uint32_t>(namesOut.size()));
        put32(file, static_cast<uint32_t>(names.size() + (compressToc ? 64 : 0)));
        file.insert(file.end(), data.begin(), data.end());
        file.insert(file.end(), tocOut.begin(), tocOut.end());
        file.insert(file.end(), namesOut.begin(), namesOut.end());
        writeFile(path, file);
    }

    std::vector<uint8_t> bytesOf(const std::string &s) { return std::vector<uint8_t>(s.begin(), s.end()); }

    std::vector<uint8_t> readAll(AbstractFile *file)
    {
        std::vector<uint8_t> v;
        if (!file) return v;
        const int n = file->length();
        unsigned char *p = file->readEntireFileAndClose();
        v.assign(p, p + n);
        sfFree(p);
        delete file;
        return v;
    }
    std::string text(const std::vector<uint8_t> &v) { return std::string(v.begin(), v.end()); }
    std::string openText(const char *name)
    {
        AbstractFile *f = TreeFile::open(name, AbstractFile::PriorityData, true);
        return f ? text(readAll(f)) : std::string("<missing>");
    }

    // ===============================================================================================================
    void testFixUp()
    {
        const struct { const char *in; const char *out; } cases[] = {
            { "", "" }, { "A/B.TXT", "a/b.txt" }, { "a\\b\\c.dds", "a/b/c.dds" }, { "/a/b", "a/b" }, { "\\\\a", "a" }, { "a//b///c", "a/b/c" },
            { "./a", "a" }, { ".\\a", "a" }, { "./.\\a", "a" }, { "../a", "a" }, { "..\\..\\a", "a" }, { "./../a", "a" }, { ".a", ".a" }, { "..a", "..a" },
            { "a/./b", "a/./b" }, { "a/../b", "a/../b" }, { ".../a", ".../a" }, { "../.\\a", "./a" }, { "a/", "a/" }, { "a//", "a/" },
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            char out[128];
            TreeFile::fixUpFileName(cases[i].in, out);
            CHECK_STR(out, cases[i].out);
        }
    }

    // ===============================================================================================================
    void testSearchTrees()
    {
        const std::string a = g_root + "\\a.tre", b = g_root + "\\b.tre", c = g_root + "\\c.tre", d = g_root + "\\d0004.tre";
        std::vector<TreMember> ma, mb, mc;
        ma.push_back({ "dir/one.txt", bytesOf("one from A"), false, false });
        ma.push_back({ "dir/two.txt", bytesOf("two from A, compressed, repeated repeated repeated"), true, false });
        ma.push_back({ "dir/three.txt", bytesOf("three from A"), false, false });
        ma.push_back({ "mixed/case.txt", bytesOf("case"), false, false });
        mb.push_back({ "dir/one.txt", bytesOf("one from B"), false, false });
        mb.push_back({ "dir/four.txt", bytesOf("four from B"), true, false });
        mb.push_back({ "dir/three.txt", std::vector<uint8_t>(), false, true });   // deletion marker
        mc.push_back({ "dir/one.txt", bytesOf("one from C"), false, false });
        writeTre(a, ma);
        writeTre(b, mb, 0x30303035u, true);   // compressed TOC and name block
        writeTre(c, mc);
        writeTre(d, ma, 0x30303034u);

        CHECK(TreeFile::validateSearchTree(d.c_str()));          // validate accepts only "0004"
        CHECK(!TreeFile::validateSearchTree(a.c_str()));
        CHECK(!TreeFile::validateSearchTree((g_root + "\\missing.tre").c_str()));

        TreeFile::removeAllSearches();
        TreeFile::addSearchTree(a.c_str(), 1);
        TreeFile::addSearchTree(b.c_str(), 2);
        TreeFile::addSearchTree((g_root + "\\not_there.tre").c_str(), 3);   // warning only
        CHECK_EQ(TreeFile::getNumberOfSearchNodes(), 2);
        CHECK_STR(openText("dir/one.txt").c_str(), "one from B");                    // higher priority wins
        CHECK_STR(openText("DIR\\TWO.TXT").c_str(), "two from A, compressed, repeated repeated repeated");
        CHECK_STR(openText("dir/four.txt").c_str(), "four from B");
        CHECK(!TreeFile::exists("dir/three.txt"));                                    // hidden by B's deletion marker
        CHECK_EQ(TreeFile::getFileSize("dir/three.txt"), -1);
        CHECK(TreeFile::exists("MIXED\\Case.TXT"));                                    // queries are normalised (lower case, forward slashes)
        CHECK_EQ(TreeFile::getFileSize("dir/one.txt"), 10);
        CHECK_EQ(TreeFile::getFileSize("dir/two.txt"), static_cast<int>(std::strlen("two from A, compressed, repeated repeated repeated")));
        {
            AbstractFile *f = TreeFile::open("dir/two.txt", AbstractFile::PriorityData, true);
            CHECK(f && f->isZlibCompressed());
            CHECK(f && f->getZlibCompressedLength() > static_cast<int>(std::strlen("two from A, compressed, repeated repeated repeated")));
            delete f;
            f = TreeFile::open("dir/one.txt", AbstractFile::PriorityData, true);
            CHECK(f && !f->isZlibCompressed() && f->getZlibCompressedLength() == -1);
            delete f;
        }
        char path[600];
        CHECK(TreeFile::getPathName("dir/four.txt", path, sizeof(path)));
        CHECK_STR(path, (b + "[dir/four.txt]").c_str());
        CHECK(!TreeFile::getPathName("nothing", path, sizeof(path)) && path[0] == 0);
        CHECK(TreeFile::open("nothing", AbstractFile::PriorityData, true) == nullptr);
        {
            bool threw = false;
            try { TreeFile::open("nothing", AbstractFile::PriorityData, false); } catch (const FatalException &e) { threw = std::strstr(e.what(), "open 'nothing' not found") != nullptr; }
            CHECK(threw);
        }

        // equal priority: the node added LAST is searched first
        TreeFile::addSearchTree(c.c_str(), 2);
        CHECK_STR(openText("dir/one.txt").c_str(), "one from C");
        CHECK_EQ(TreeFile::getNumberOfSearchNodes(), 3);
        CHECK_EQ(TreeFile::getSearchNode(0)->getPriority(), 2);
        CHECK_EQ(TreeFile::getSearchNode(2)->getPriority(), 1);

        // the opened-file counters
        const int n0 = TreeFile::getNumberOfFilesOpenedTotal();
        const int s0 = TreeFile::getSizeOfFilesOpenedTotal();
        AbstractFile *f = TreeFile::open("dir/one.txt", AbstractFile::PriorityData, true);
        CHECK_EQ(TreeFile::getNumberOfFilesOpenedTotal(), n0 + 1);
        CHECK_EQ(TreeFile::getSizeOfFilesOpenedTotal(), s0 + f->length());
        delete f;

        // partial reads and seeks on FileStreamerFile / ZlibFile
        f = TreeFile::open("dir/one.txt", AbstractFile::PriorityData, true);
        char buffer[32] = {};
        CHECK(f->seek(AbstractFile::SeekBegin, 4));
        CHECK_EQ(f->tell(), 4);
        CHECK_EQ(f->read(buffer, 100), 6);               // clamped to what is left
        CHECK_STR(buffer, "from C");
        CHECK(f->seek(AbstractFile::SeekEnd, -3));
        CHECK_EQ(f->tell(), 7);
        CHECK(f->seek(AbstractFile::SeekCurrent, -100));
        CHECK_EQ(f->tell(), 0);                          // clamped
        CHECK_EQ(f->write(1, "x"), 0);
        delete f;
        f = TreeFile::open("dir/two.txt", AbstractFile::PriorityData, true);
        CHECK_EQ(f->tell(), 0);
        CHECK(f->seek(AbstractFile::SeekBegin, 4));
        std::memset(buffer, 0, sizeof(buffer));
        CHECK_EQ(f->read(buffer, 4), 4);
        CHECK_STR(buffer, "from");
        CHECK_EQ(f->tell(), 8);
        CHECK_EQ(f->write(1, "x"), 0);
        delete f;

        // version "0004" archives load too, an unknown version is fatal
        TreeFile::removeAllSearches();
        TreeFile::addSearchTree(d.c_str(), 1);
        CHECK_STR(openText("dir/one.txt").c_str(), "one from A");
        {
            const std::string bad = g_root + "\\bad.tre";
            writeTre(bad, ma, 0x30303033u);
            bool threw = false;
            try { TreeFile::addSearchTree(bad.c_str(), 1); } catch (const FatalException &e) { threw = std::strstr(e.what(), "TreeFile corruption detected") != nullptr; }
            CHECK(threw);
            DeleteFileA(bad.c_str());
        }
        TreeFile::removeAllSearches();
        DeleteFileA(a.c_str()); DeleteFileA(b.c_str()); DeleteFileA(c.c_str()); DeleteFileA(d.c_str());
    }

    // ===============================================================================================================
    void testSearchPathAndAbsolute()
    {
        const std::string dir = g_root + "\\loose";
        CreateDirectoryA(dir.c_str(), nullptr);
        CreateDirectoryA((dir + "\\Sub").c_str(), nullptr);
        writeFile(dir + "\\Sub\\File.TXT", bytesOf("loose content"));
        const std::string tre = g_root + "\\p.tre";
        writeTre(tre, { { "sub/file.txt", bytesOf("archive content"), false, false }, { "sub/only.txt", bytesOf("only in archive"), false, false } });

        TreeFile::removeAllSearches();
        TreeFile::addSearchTree(tre.c_str(), 1);
        TreeFile::addSearchPath(dir.c_str(), 2);
        CHECK_STR(openText("sub/file.txt").c_str(), "loose content");     // the loose directory has the higher priority
        CHECK_STR(openText("sub/only.txt").c_str(), "only in archive");
        CHECK_EQ(TreeFile::getFileSize("sub/file.txt"), 13);
        char path[600];
        CHECK(TreeFile::getPathName("sub/file.txt", path, sizeof(path)));
        CHECK(std::strstr(path, "/sub/file.txt") != nullptr);
        CHECK(std::strchr(path, '\\') == nullptr);
        const char *searchPath = TreeFile::getSearchPath(0);
        CHECK(searchPath != nullptr && TreeFile::getSearchPath(1) == nullptr);
        CHECK(searchPath && searchPath[std::strlen(searchPath) - 1] != '/');   // absolute, '/'-separated, no trailing slash

        // stripTreeFileSearchPathFromFile
        char out[600];
        CHECK(TreeFile::stripTreeFileSearchPathFromFile((dir + "\\Sub\\File.TXT").c_str(), out, sizeof(out)));
        CHECK_STR(out, "Sub/File.TXT");
        std::string s;
        CHECK(TreeFile::stripTreeFileSearchPathFromFile(dir + "\\Sub\\File.TXT", s) && s == "Sub/File.TXT");
        CHECK(!TreeFile::stripTreeFileSearchPathFromFile((g_root + "\\elsewhere.txt").c_str(), out, sizeof(out)));
        CHECK(TreeFile::getShortestExistingPath("x/y/sub/file.txt") != nullptr);
        CHECK_STR(TreeFile::getShortestExistingPath("x/y/sub/file.txt"), "sub/file.txt");
        CHECK(TreeFile::getShortestExistingPath("x/y/nothing.bin") == nullptr);

        // SearchAbsolute opens a name exactly as given (TreeFile lower-cases names, so use an all lower-case location)
        TreeFile::addSearchAbsolute(0);
        const std::string lowerDir = g_root + "\\abs";
        CreateDirectoryA(lowerDir.c_str(), nullptr);
        const std::string lowerFile = lowerDir + "\\file.txt";
        writeFile(lowerFile, bytesOf("absolute content"));
        std::string lowerName = lowerFile;
        for (size_t i = 0; i < lowerName.size(); ++i)
        {
            if (lowerName[i] == '\\') lowerName[i] = '/';
            lowerName[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(lowerName[i])));
        }
        const bool rootIsLower = lowerName.find(":/") != std::string::npos;
        if (rootIsLower)
        {
            // the lower-cased absolute name only exists on a case-insensitive file system, which Windows is
            CHECK_STR(openText(lowerName.c_str()).c_str(), "absolute content");
            CHECK_EQ(TreeFile::getFileSize(lowerName.c_str()), 16);
        }

        TreeFile::removeAllSearches();
        DeleteFileA(lowerFile.c_str()); RemoveDirectoryA(lowerDir.c_str());
        DeleteFileA((dir + "\\Sub\\File.TXT").c_str()); RemoveDirectoryA((dir + "\\Sub").c_str()); RemoveDirectoryA(dir.c_str());
        DeleteFileA(tre.c_str());
    }

    // ===============================================================================================================
    void testInstallFromConfig()
    {
        const std::string t0 = g_root + "\\i0.tre", t1 = g_root + "\\i1.tre", t2 = g_root + "\\i2.tre";
        writeTre(t0, { { "x/a.txt", bytesOf("sku0 prio1"), false, false }, { "x/pre.txt", bytesOf("preloaded body"), false, false } });
        writeTre(t1, { { "x/a.txt", bytesOf("sku1 prio1"), false, false } });
        writeTre(t2, { { "x/a.txt", bytesOf("sku0 prio3"), false, false } });

        // no sku bits: legacy keys "searchTree<priority>"
        {
            TestConfig cfg;
            cfg.add("searchTree1", t0);
            cfg.add("searchTree60", t2);        // above maxSearchPriority (default 20): never read
            cfg.add("preload", "x/pre.txt");
            SharedFileConfig::setSource(&cfg);
            ConfigSharedFile::install();
            CHECK_EQ(ConfigSharedFile::getNumberOfTreeFilePreloads(), 1);
            CHECK_STR(ConfigSharedFile::getTreeFilePreload(0), "x/pre.txt");
            CHECK(ConfigSharedFile::getEnableAsynchronousLoader());
            CHECK_EQ(ConfigSharedFile::getAsynchronousLoaderPriority(), 0);
            CHECK(!ConfigSharedFile::getValidateIff());
            TreeFile::install(0);
            CHECK(TreeFile::isInstalled());
            CHECK(!TreeFile::isLoggingFiles());                  // no file-open logging in the retail build
            CHECK_EQ(TreeFile::getNumberOfSearchNodes(), 3);   // the tree, SearchAbsolute and SearchCache
            CHECK_STR(openText("x/a.txt").c_str(), "sku0 prio1");
            CHECK_STR(openText("x/pre.txt").c_str(), "preloaded body");   // served from the preload table (once)
            CHECK(TreeFile::exists("x/pre.txt"));                          // and from the archive afterwards
            // SearchAbsolute and SearchCache take priority front()+1
            // (SearchAbsolute is added first with priority 2, then SearchCache with front()+1 == 3)
            CHECK_EQ(TreeFile::getSearchNode(0)->getPriority(), 3);
            CHECK(dynamic_cast<const TreeFile::SearchCache *>(TreeFile::getSearchNode(0)) != nullptr);
            CHECK_EQ(TreeFile::getSearchNode(1)->getPriority(), 2);
            CHECK(dynamic_cast<const TreeFile::SearchAbsolute *>(TreeFile::getSearchNode(1)) != nullptr);
            CHECK_EQ(TreeFile::getSearchNode(2)->getPriority(), 1);
            TreeFile::remove();
            CHECK(!TreeFile::isInstalled());
            CHECK_EQ(TreeFile::getNumberOfSearchNodes(), 0);
        }
        // sku bits 0b11: keys "searchTree_00_<p>" then "searchTree_01_<p>"; maxSearchPriority raises the limit
        {
            TestConfig cfg;
            cfg.add("maxSearchPriority", "70");
            cfg.add("searchTree_00_1", t0);
            cfg.add("searchTree_01_1", t1);
            cfg.add("searchTree_00_60", t2);
            cfg.add("searchAbsolute", "5");
            cfg.add("searchCache", "6");
            SharedFileConfig::setSource(&cfg);
            ConfigSharedFile::install();
            TreeFile::install(3);
            CHECK_EQ(TreeFile::getNumberOfSearchNodes(), 5);
            CHECK_STR(openText("x/a.txt").c_str(), "sku0 prio3");       // priority 60 beats priority 1
            TreeFile::remove();
            // equal priority across skus: sku 1 is added after sku 0 and therefore searched first
            TestConfig cfg2;
            cfg2.add("searchTree_00_1", t0);
            cfg2.add("searchTree_01_1", t1);
            SharedFileConfig::setSource(&cfg2);
            ConfigSharedFile::install();
            TreeFile::install(3);
            CHECK_STR(openText("x/a.txt").c_str(), "sku1 prio1");
            TreeFile::remove();
            // sku bit 1 only: the iteration still starts at sku 0 (and uses the _00_ infix)
            TestConfig cfg3;
            cfg3.add("searchTree_00_1", t0);
            cfg3.add("searchTree_01_1", t1);
            SharedFileConfig::setSource(&cfg3);
            ConfigSharedFile::install();
            TreeFile::install(2);
            CHECK_STR(openText("x/a.txt").c_str(), "sku1 prio1");
            CHECK_EQ(TreeFile::getNumberOfSearchNodes(), 4);
            TreeFile::remove();
        }
        SharedFileConfig::setSource(nullptr);
        ConfigSharedFile::install();
        DeleteFileA(t0.c_str()); DeleteFileA(t1.c_str()); DeleteFileA(t2.c_str());
    }

    // ===============================================================================================================
    void testFileStreamerThreaded()
    {
        CHECK(FileStreamer::isInstalled() && FileStreamer::getUseThread() && FileStreamerThread::isInstalled());
        // a 700 KB file is read in 128 KiB slices by the file thread
        std::vector<uint8_t> big(700 * 1024 + 123);
        for (size_t i = 0; i < big.size(); ++i) big[i] = static_cast<uint8_t>(i * 7 + (i >> 8));
        const std::string path = g_root + "\\big.bin";
        writeFile(path, big);
        CHECK_EQ(FileStreamer::getFileSize(path.c_str()), static_cast<int>(big.size()));
        CHECK(FileStreamer::exists(path.c_str()));
        CHECK(!FileStreamer::exists(g_root.c_str()));                         // directories do not count
        CHECK_EQ(FileStreamer::getFileSize((g_root + "\\nothing.bin").c_str()), -1);
        FileStreamer::File *file = FileStreamer::open(path.c_str(), true);
        CHECK(file != nullptr && file->isOpen());
        CHECK_EQ(file->length(), static_cast<int>(big.size()));
        std::vector<uint8_t> out(big.size());
        CHECK_EQ(file->read(0, out.data(), static_cast<int>(out.size()), AbstractFile::PriorityData), static_cast<int>(big.size()));
        CHECK(out == big);
        // reading past the end returns what exists
        std::vector<uint8_t> tail(1000);
        CHECK_EQ(file->read(static_cast<int>(big.size()) - 100, tail.data(), 1000, AbstractFile::PriorityAudioVideo), 100);
        CHECK(std::memcmp(tail.data(), big.data() + big.size() - 100, 100) == 0);
        delete file;

        // several threads read concurrently through their own gates
        std::atomic<int> failures(0);
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t)
            threads.push_back(std::thread([&, t]() {
                PerThreadData::threadInstall();
                FileStreamer::File *f = FileStreamer::open(path.c_str(), t % 2 == 0);
                for (int round = 0; round < 25; ++round)
                {
                    const int offset = (t * 9973 + round * 31337) % static_cast<int>(big.size() - 200000);
                    const int count = 1000 + round * 7919;
                    std::vector<uint8_t> v(static_cast<size_t>(count));
                    const int got = f->read(offset, v.data(), count, static_cast<AbstractFile::PriorityType>((t + round) % 3));
                    if (got != count || std::memcmp(v.data(), big.data() + offset, static_cast<size_t>(count)) != 0)
                        ++failures;
                }
                delete f;
                PerThreadData::threadRemove();
            }));
        for (size_t t = 0; t < threads.size(); ++t) threads[t].join();
        CHECK_EQ(failures.load(), 0);

        // the same file through TreeFile/SearchPath
        TreeFile::removeAllSearches();
        TreeFile::addSearchPath(g_root.c_str(), 1);
        AbstractFile *f = TreeFile::open("big.bin", AbstractFile::PriorityLow, true);
        CHECK(f != nullptr);
        CHECK(readAll(f) == big);
        TreeFile::removeAllSearches();
        DeleteFileA(path.c_str());
    }

    // ===============================================================================================================
    void testFileObjects()
    {
        // StdioFile and its factory
        const std::string path = g_root + "\\stdio.bin";
        {
            StdioFileFactory factory;
            CHECK(factory.createFile("", "wb") == nullptr && factory.createFile(path.c_str(), "") == nullptr && factory.createFile(nullptr, "wb") == nullptr);
            AbstractFile *w = factory.createFile(path.c_str(), "wb");
            CHECK(w && w->isOpen());
            CHECK_EQ(w->write(5, "hello"), 5);
            CHECK_EQ(w->write(6, " world"), 6);
            w->flush();
            delete w;
        }
        {
            StdioFile r(path.c_str(), "rb");
            CHECK(r.isOpen());
            CHECK_EQ(r.length(), 11);
            CHECK_EQ(r.tell(), 0);
            char b[16] = {};
            CHECK_EQ(r.read(b, 5), 5);
            CHECK_STR(b, "hello");
            CHECK(r.seek(AbstractFile::SeekEnd, -5));
            CHECK_EQ(r.tell(), 6);
            CHECK(r.seek(AbstractFile::SeekCurrent, -6));
            CHECK_EQ(r.tell(), 0);
            // an unknown seek type skips fseek and still returns true
            CHECK(r.seek(static_cast<AbstractFile::SeekType>(7), 3));
            CHECK_EQ(r.tell(), 0);
            r.close();
            CHECK(!r.isOpen());
            CHECK_EQ(r.tell(), 0);
        }
        {
            // MemoryFile over another file (the AbstractFile& constructor takes the whole file)
            StdioFile r(path.c_str(), "rb");
            MemoryFile m(r);
            CHECK_EQ(m.length(), 11);
            CHECK(!r.isOpen());
            char b[16] = {};
            CHECK_EQ(m.read(b, 100), 11);
            CHECK_STR(b, "hello world");
            CHECK_EQ(m.read(b, 100), 0);
            CHECK(m.isOpen());
            m.close();
            CHECK(!m.isOpen());
        }
        // the base class readEntireFileAndClose serves audio first
        static int audioServed = 0;
        AbstractFile::setAudioServe([] { ++audioServed; });
        {
            StdioFile r(path.c_str(), "rb");
            unsigned char *data = r.AbstractFile::readEntireFileAndClose();
            CHECK_EQ(audioServed, 1);
            CHECK(std::memcmp(data, "hello world", 11) == 0);
            CHECK(!r.isOpen());
            sfFree(data);
        }
        AbstractFile::setAudioServe(nullptr);
        DeleteFileA(path.c_str());

        // ZlibFile::getZlibCompressedDataAndClose: an owning file hands its buffer over, a non-owning one copies
        {
            const std::vector<uint8_t> plain = bytesOf("some plain bytes for the zlib file");
            const std::vector<uint8_t> z = zlibStore(plain);
            unsigned char *owned = static_cast<unsigned char *>(sfAlloc(z.size()));
            std::memcpy(owned, z.data(), z.size());
            ZlibFile owning(static_cast<int>(plain.size()), owned, static_cast<int>(z.size()), true);
            unsigned char *handed = nullptr;
            int handedLength = 0;
            owning.getZlibCompressedDataAndClose(handed, handedLength);
            CHECK(handed == owned && handedLength == static_cast<int>(z.size()) && !owning.isOpen());
            sfFree(handed);
            ZlibFile borrowing(static_cast<int>(plain.size()), const_cast<unsigned char *>(z.data()), static_cast<int>(z.size()), false);
            unsigned char *copy = nullptr;
            borrowing.getZlibCompressedDataAndClose(copy, handedLength);
            CHECK(copy != z.data() && std::memcmp(copy, z.data(), z.size()) == 0);
            sfFree(copy);
            unsigned char *own2 = static_cast<unsigned char *>(sfAlloc(z.size()));
            std::memcpy(own2, z.data(), z.size());
            ZlibFile third(static_cast<int>(plain.size()), own2, static_cast<int>(z.size()), true);
            unsigned char *bytes = third.readEntireFileAndClose();
            CHECK(std::memcmp(bytes, plain.data(), plain.size()) == 0 && !third.isOpen());
            sfFree(bytes);
        }

        // the base AbstractFile defaults
        {
            StdioFile r("nonexistent_file_for_default_test", "rb");
            CHECK(!r.isOpen());
            CHECK(!r.isZlibCompressed());
            CHECK_EQ(r.getZlibCompressedLength(), -1);
            unsigned char *p = reinterpret_cast<unsigned char *>(1);
            int n = 5;
            r.getZlibCompressedDataAndClose(p, n);
            CHECK(p == nullptr && n == -1);
        }
    }

    // ===============================================================================================================
    void testFileNameUtils()
    {
        CHECK_STR(FileNameUtils::getDrive("C:\\dir\\file.ext").c_str(), "C:");
        CHECK_STR(FileNameUtils::getDrive("\\\\host\\share\\x").c_str(), "//host");
        CHECK_STR(FileNameUtils::getDrive("relative/x").c_str(), "");
        CHECK_STR(FileNameUtils::getDirectory("C:\\dir\\sub\\file.ext").c_str(), "/dir/sub/");
        CHECK_STR(FileNameUtils::getFileName("C:\\dir\\sub\\file.tar.gz").c_str(), "file.tar");
        CHECK_STR(FileNameUtils::getExtension("C:\\dir\\sub\\file.tar.gz").c_str(), "gz");
        CHECK_STR(FileNameUtils::get("C:\\dir\\sub\\file.ext", FileNameUtils::drive | FileNameUtils::directory | FileNameUtils::fileName | FileNameUtils::extension).c_str(), "C:/dir/sub/file.ext");
        CHECK_STR(FileNameUtils::get("a/b/c.d", FileNameUtils::extension).c_str(), "d");
        CHECK_STR(FileNameUtils::get("a/b/c", FileNameUtils::fileName | FileNameUtils::extension).c_str(), "c");
        std::string swapped = "a\\b\\c";
        FileNameUtils::swapChar(swapped, '\\', '/');
        CHECK_STR(swapped.c_str(), "a/b/c");

        const std::string iff = g_root + "\\probe.iff", other = g_root + "\\probe.txt";
        writeFile(iff, bytesOf("FORMxxxx"));
        writeFile(other, bytesOf("not an iff"));
        CHECK(FileNameUtils::isReadable(iff) && !FileNameUtils::isReadable(g_root + "\\missing") && !FileNameUtils::isReadable(""));
        CHECK(FileNameUtils::isIff(iff) && !FileNameUtils::isIff(other) && !FileNameUtils::isIff(g_root + "\\missing"));
        const std::string created = g_root + "\\created.bin";
        CHECK(FileNameUtils::isWritable(created) && !FileNameUtils::isWritable("") && !FileNameUtils::isWritable(g_root + "\\no\\dir\\x"));
        CHECK(FileNameUtils::isReadable(created));        // isWritable creates (truncates) the file
        DeleteFileA(iff.c_str()); DeleteFileA(other.c_str()); DeleteFileA(created.c_str());
    }

    // ===============================================================================================================
    void testIffWriteAndRead()
    {
        const Tag T_ROOT = 0x524f4f54u, T_KIDS = 0x4b494453u, T_DATA = 0x44415441u, T_NAME = 0x4e414d45u, T_FLTS = 0x464c5453u;
        Iff w(64, true, true);
        w.insertForm(T_ROOT);
        w.insertChunk(T_NAME);
        w.insertChunkString("hello");
        Unicode::String uni;
        uni += static_cast<Unicode::unicode_char_t>(0x48);
        uni += static_cast<Unicode::unicode_char_t>(0x20ac);
        w.insertChunkString(uni);
        w.exitChunk(false);
        w.insertForm(T_KIDS);
        for (int i = 0; i < 3; ++i)
        {
            w.insertChunk(T_DATA);
            const int32_t v = 100 + i;
            w.insertChunkData(v);
            const float f = 0.5f * static_cast<float>(i);
            w.insertChunkData(f);
            w.exitChunk(false);
        }
        w.exitForm(false);
        w.insertChunk(T_FLTS);
        const float vec[3] = { 1.0f, 2.0f, 3.0f };
        const float argb[4] = { 0.25f, 0.5f, 0.75f, 1.0f };
        const float xf[12] = { 1, 0, 0, 5, 0, 1, 0, 6, 0, 0, 1, 7 };
        const float q[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
        w.insertChunkFloatVector(vec);
        w.insertChunkFloatVectorArgb(argb);
        w.insertChunkFloatTransform(xf);
        w.insertChunkFloatQuaternion(q);
        w.exitChunk(false);
        w.exitForm(false);
        CHECK_EQ(w.getStackDepth(), 0);
        CHECK(Iff::validateStructure(w.getRawData(), w.getRawDataSize()));

        // expected size: FORM(8)+type(4) + NAME chunk(8 + 6 + 4 + 4) + FORM KIDS(12 + 3*(8+8)) + FLTS(8+12+16+48+16)
        CHECK_EQ(w.getRawDataSize(), 12 + (8 + 6 + 8) + (12 + 48) + (8 + 92));
        // the top-level FORM size field is big-endian and excludes the 8 byte header
        const unsigned char *raw = w.getRawData();
        CHECK(std::memcmp(raw, "FORM", 4) == 0 && std::memcmp(raw + 8, "ROOT", 4) == 0);
        const uint32_t formSize = (static_cast<uint32_t>(raw[4]) << 24) | (static_cast<uint32_t>(raw[5]) << 16) | (static_cast<uint32_t>(raw[6]) << 8) | raw[7];
        CHECK_EQ(static_cast<int>(formSize), w.getRawDataSize() - 8);

        // write to disk and read back through the TreeFile
        const std::string path = g_root + "\\roundtrip.iff";
        CHECK(w.write(path.c_str()));
        CHECK_STR(w.getFileName(), path.c_str());
        TreeFile::removeAllSearches();
        CHECK(!Iff::isValid("roundtrip.iff"));              // no search path yet
        TreeFile::addSearchPath(g_root.c_str(), 1);
        CHECK(Iff::isValid("roundtrip.iff"));
        Iff r("roundtrip.iff");
        CHECK_STR(r.getFileName(), "roundtrip.iff");
        CHECK_EQ(r.getRawDataSize(), w.getRawDataSize());
        CHECK(std::memcmp(r.getRawData(), w.getRawData(), static_cast<size_t>(w.getRawDataSize())) == 0);
        CHECK(r.enterForm(T_ROOT));
        CHECK_EQ(r.getNumberOfBlocksLeft(), 3);
        CHECK(r.enterChunk(T_NAME));
        CHECK_EQ(r.getChunkLengthTotal(1), 6 + 8);
        {
            char *s = r.read_string();
            CHECK_STR(s, "hello");
            sfFree(s);
            Unicode::String u = r.read_unicodeString();
            CHECK(u == uni);
            CHECK_EQ(r.getChunkLengthLeft(1), 0);
        }
        r.exitChunk(false);
        CHECK(!r.enterChunk(T_NAME));                              // the next block is a form
        CHECK(!r.enterForm(T_NAME));                               // wrong name: false, nothing consumed
        CHECK(r.enterForm(T_KIDS));
        for (int i = 0; i < 3; ++i)
        {
            CHECK(r.enterChunk(T_DATA));
            CHECK_EQ(r.read_int32(), 100 + i);
            CHECK_EQ(r.read_float(), 0.5f * static_cast<float>(i));
            r.exitChunk(false);
        }
        CHECK(r.atEndOfForm());
        r.exitForm(false);
        CHECK(r.seekChunk(T_FLTS));
        CHECK(r.enterChunk());
        float v[3], a[4], x[12], qq[4];
        r.read_floatVector(v); r.read_floatVectorArgb(a); r.read_floatTransform(x); r.read_floatQuaternion(qq);
        CHECK(std::memcmp(v, vec, sizeof(v)) == 0 && std::memcmp(a, argb, sizeof(a)) == 0 && std::memcmp(x, xf, sizeof(x)) == 0 && std::memcmp(qq, q, sizeof(qq)) == 0);
        r.exitChunk(false);
        r.exitForm(false);
        CHECK_EQ(r.getStackDepth(), 0);
        CHECK(r.atEndOfForm());

        // formatLocation
        Iff loc("roundtrip.iff");
        CHECK(loc.enterForm(T_ROOT));
        CHECK(loc.seekForm(T_KIDS));
        CHECK(loc.enterForm(T_KIDS));
        CHECK(loc.enterChunk(T_DATA));
        char buffer[128];
        loc.formatLocation(buffer, sizeof(buffer));
        CHECK_STR(buffer, "roundtrip.iff/ROOT/KIDS/DATA");
        loc.formatLocation(buffer, 10);                            // too small: filler
        CHECK_STR(buffer, "*********");

        // seeking inside a chunk
        loc.seekWithinChunk(4, Iff::ST_begin);            // the DATA chunk holds an int32 and a float: 8 bytes
        CHECK_EQ(loc.getChunkLengthLeft(1), 4);
        loc.seekWithinChunk(-2, Iff::ST_end);
        CHECK_EQ(loc.getChunkLengthLeft(1), 2);
        loc.seekWithinChunk(1, Iff::ST_current);
        CHECK_EQ(loc.getChunkLengthLeft(1), 1);

        // goForward / seek / goToTopOfForm
        Iff nav("roundtrip.iff");
        nav.enterForm(T_ROOT);
        CHECK(nav.goForward(2, false));
        CHECK(nav.isCurrentChunk());
        CHECK(!nav.goForward(5, false));                           // runs off the end
        nav.goToTopOfForm();
        CHECK(nav.seek(T_KIDS, Iff::BT_form));
        nav.goToTopOfForm();
        CHECK(nav.seekForm(T_KIDS) && nav.getCurrentName() == T_KIDS);
        nav.goToTopOfForm();
        CHECK(!nav.seekChunk(T_KIDS));                             // KIDS is a form, not a chunk

        // deleteChunkData in the middle keeps the enclosing sizes right
        Iff e(64, true, false);
        e.insertForm(T_ROOT);
        e.insertChunk(T_DATA);
        const char payload[] = "0123456789";
        e.insertChunkData(payload, 10);
        e.seekWithinChunk(2, Iff::ST_begin);
        e.deleteChunkData(3);
        e.exitChunk(false);
        e.exitForm(false);
        CHECK(Iff::validateStructure(e.getRawData(), e.getRawDataSize()));
        Iff check(e.getRawDataSize(), e.getRawData(), false);
        check.enterForm(T_ROOT);
        check.enterChunk(T_DATA);
        CHECK_EQ(check.getChunkLengthTotal(1), 7);
        char got[8] = {};
        check.read_misc(got, 7);
        CHECK(std::memcmp(got, "0156789", 7) == 0);

        // deep nesting grows the stack (0x40 entries initially, +0x10 each time)
        Iff deep(64, true, true);
        for (int i = 0; i < 100; ++i)
            deep.insertForm(0x44454550u + static_cast<Tag>(i));
        CHECK_EQ(deep.getStackDepth(), 100);
        CHECK(deep.getMaxStackDepth() >= 101 && (deep.getMaxStackDepth() - 0x40) % 0x10 == 0);
        for (int i = 0; i < 100; ++i)
            deep.exitForm(false);
        CHECK(Iff::validateStructure(deep.getRawData(), deep.getRawDataSize()));

        // insertIff
        Iff outer(32, true, true);
        outer.insertForm(T_ROOT);
        outer.insertIff(&e);
        outer.exitForm(false);
        CHECK(Iff::validateStructure(outer.getRawData(), outer.getRawDataSize()));
        CHECK_EQ(outer.getRawDataSize(), 12 + e.getRawDataSize());

        // validateIff makes a corrupt file fatal on open
        {
            TestConfig cfg;
            cfg.add("validateIff", "true");
            SharedFileConfig::setSource(&cfg);
            ConfigSharedFile::install();
            CHECK(ConfigSharedFile::getValidateIff());
            std::vector<uint8_t> bad(w.getRawData(), w.getRawData() + w.getRawDataSize());
            bad[16] = 0x7f;                                      // inside the NAME chunk header: size now larger than the form
            writeFile(g_root + "\\bad.iff", bad);
            bool threw = false;
            try { Iff broken("bad.iff"); } catch (const FatalException &ex) { threw = std::strstr(ex.what(), "File corruption detected! Iff::isValid failed for bad.iff") != nullptr; }
            CHECK(threw);
            SharedFileConfig::setSource(nullptr);
            ConfigSharedFile::install();
            Iff tolerant("bad.iff");                            // validateIff off: loaded as is
            CHECK_EQ(tolerant.getRawDataSize(), static_cast<int>(bad.size()));
            DeleteFileA((g_root + "\\bad.iff").c_str());
        }
        // optional open of a missing file
        Iff missing("not_there.iff", true);
        CHECK(missing.getRawData() == nullptr);
        CHECK(!missing.open("not_there.iff", true));
        // write failure
        CHECK(!w.write((g_root + "\\no\\such\\dir\\x.iff").c_str(), true));

        TreeFile::removeAllSearches();
        DeleteFileA(path.c_str());
    }

    // ===============================================================================================================
    void testIndentedFileWriter()
    {
        const std::string path = g_root + "\\indent.txt";
        IndentedFileWriter *w = IndentedFileWriter::createWriter(path.c_str());
        CHECK(w != nullptr);
        w->writeLine("top");
        w->indent();
        w->writeLine("one");
        w->indent();
        w->writeLineFormat("two %d %s", 42, "x");
        w->unindent();
        w->unindent();
        const int before = FoundationDebug::getWarningCount();
        w->unindent();                                          // warns, level stays 0
        CHECK_EQ(FoundationDebug::getWarningCount(), before + 1);
        CHECK_EQ(w->getIndentCount(), 0);
        bool threw = false;
        try { w->writeLine(nullptr); } catch (const FatalException &) { threw = true; }
        CHECK(threw);
        delete w;
        FILE *f = std::fopen(path.c_str(), "rb");
        char buffer[128] = {};
        std::fread(buffer, 1, sizeof(buffer) - 1, f);
        std::fclose(f);
        CHECK(std::strstr(buffer, "top\r\n\tone\r\n\t\ttwo 42 x\r\n") != nullptr || std::strstr(buffer, "top\n\tone\n\t\ttwo 42 x\n") != nullptr);
        CHECK(IndentedFileWriter::createWriter((g_root + "\\no\\such\\dir\\f.txt").c_str()) == nullptr);
        DeleteFileA(path.c_str());
    }

    // ===============================================================================================================
    std::atomic<int> g_callbacks(0);
    std::atomic<int> g_fetches(0);
    std::atomic<int> g_releases(0);
    std::string g_callbackSeen;
    void asyncCallback(void *data)
    {
        ++g_callbacks;
        // inside the callback the preloaded files are served from the TreeFile cache
        g_callbackSeen += static_cast<const char *>(data);
        AbstractFile *f = TreeFile::open("async/a.txt", AbstractFile::PriorityData, true);
        g_callbackSeen += text(readAll(f));
    }
    const void *asyncFetch(const char *) { ++g_fetches; return nullptr; }
    void asyncRelease(const void *) { ++g_releases; }

    void testAsynchronousLoader()
    {
        // data file: FORM ASYN { FORM 0001 { NAME, EXTN, LOAD } }
        // the string pool holds the extension "txt" and the file records {alreadyCached, extensionIndex, name...}
        std::vector<uint8_t> pool;
        auto addString = [&](const std::string &s) { const int off = static_cast<int>(pool.size()); pool.insert(pool.end(), s.begin(), s.end()); pool.push_back(0); return off; };
        auto addRecord = [&](const std::string &name) { const int off = static_cast<int>(pool.size()); pool.push_back(0); pool.push_back(0); pool.insert(pool.end(), name.begin(), name.end()); pool.push_back(0); return off; };
        const int extOffset = addString("txt");
        const int recA = addRecord("async/a.txt"), recB = addRecord("async/b.txt");
        const int recBig = addRecord("async/big.bin"), recSmall = addRecord("async/small.txt");

        Iff iff(64, true, true);
        iff.insertForm(0x4153594eu);
        iff.insertForm(0x30303031u);
        iff.insertChunk(0x4e414d45u);
        iff.insertChunkData(pool.data(), static_cast<int>(pool.size()));
        iff.exitChunk(false);
        iff.insertChunk(0x4558544eu);
        iff.insertChunkData(extOffset);
        iff.exitChunk(false);
        iff.insertChunk(0x4c4f4144u);
        auto addLoad = [&](std::vector<int> records) { const int n = static_cast<int>(records.size()); iff.insertChunkData(n); for (size_t i = 0; i < records.size(); ++i) iff.insertChunkData(records[i]); };
        addLoad({ recA, recB });
        addLoad({ recBig });
        addLoad({ recSmall });
        iff.exitChunk(false);
        iff.exitForm(false);
        iff.exitForm(false);
        const std::string dir = g_root + "\\async";
        CreateDirectoryA(dir.c_str(), nullptr);
        CHECK(iff.write((dir + "\\async.iff").c_str()));
        writeFile(dir + "\\a.txt", bytesOf("A body"));
        writeFile(dir + "\\b.txt", bytesOf("B body"));
        writeFile(dir + "\\small.txt", bytesOf("small"));
        writeFile(dir + "\\big.bin", std::vector<uint8_t>(9 * 1024 * 1024, 0x5a));

        TreeFile::removeAllSearches();
        TreeFile::addSearchPath(g_root.c_str(), 1);

        TestConfig cfg;
        cfg.add("asynchronousLoaderPriority", "1");
        SharedFileConfig::setSource(&cfg);
        ConfigSharedFile::install();
        CHECK(!AsynchronousLoader::isInstalled());
        AsynchronousLoader::setFileSystem(&AsynchronousLoaderSharedFile::getFileSystem());   // the loader's file calls are bound per file library
        AsynchronousLoader::install("async/async.iff");
        CHECK(AsynchronousLoader::isInstalled() && AsynchronousLoader::isEnabled() && AsynchronousLoader::isIdle());
        AsynchronousLoader::bindFetchReleaseFunctions("txt", &asyncFetch, &asyncRelease);
        AsynchronousLoader::bindFetchReleaseFunctions("nothing", &asyncFetch, &asyncRelease);   // unknown extension: ignored

        AsynchronousLoader::disable();
        CHECK(!AsynchronousLoader::isEnabled());
        AsynchronousLoader::enable();
        CHECK(AsynchronousLoader::isEnabled());

        // unknown names run the callback immediately
        static const char tag0[] = "[direct]";
        AsynchronousLoader::add("async/unknown.txt", &asyncCallback, const_cast<char *>(tag0));
        CHECK_EQ(g_callbacks.load(), 1);
        g_callbackSeen.clear();

        // known names are loaded by the thread and called back from processCallbacks
        static const char tagA[] = "[A]";
        AsynchronousLoader::add("ASYNC\\a.txt", &asyncCallback, const_cast<char *>(tagA));
        for (int i = 0; i < 200 && g_callbacks.load() < 2; ++i)
        {
            Sleep(10);
            AsynchronousLoader::processCallbacks();
        }
        CHECK_EQ(g_callbacks.load(), 2);
        CHECK_STR(g_callbackSeen.c_str(), "[A]A body");
        CHECK(AsynchronousLoader::isIdle());
        CHECK_EQ(g_fetches.load(), 2);          // one fetch attempt per file of the record list
        CHECK_EQ(AsynchronousLoader::getNumberOfCachedBytes(), 0);

        // remove(callback, data) cancels a pending request
        static const char tagB[] = "[removed]";
        AsynchronousLoader::add("async/a.txt", &asyncCallback, const_cast<char *>(tagB));
        AsynchronousLoader::remove(&asyncCallback, const_cast<char *>(tagB));
        for (int i = 0; i < 100 && !AsynchronousLoader::isIdle(); ++i)
        {
            Sleep(10);
            AsynchronousLoader::processCallbacks();
        }
        CHECK(AsynchronousLoader::isIdle());
        CHECK_EQ(g_callbacks.load(), 2);

        // more than 8 MB cached: the next request is postponed until the cache drains
        g_callbackSeen.clear();
        static const char tagBig[] = "[big]";
        static const char tagSmall[] = "[small]";
        AsynchronousLoader::add("async/big.bin", &asyncCallback, const_cast<char *>(tagBig));
        for (int i = 0; i < 400 && AsynchronousLoader::getNumberOfCachedBytes() < 0x800000; ++i)
            Sleep(10);
        CHECK(AsynchronousLoader::getNumberOfCachedBytes() >= 0x800000);
        AsynchronousLoader::add("async/small.txt", &asyncCallback, const_cast<char *>(tagSmall));
        for (int i = 0; i < 400 && AsynchronousLoader::getNumberOfPostponedRequests() == 0; ++i)
            Sleep(10);
        CHECK_EQ(AsynchronousLoader::getNumberOfPostponedRequests(), 1);
        for (int i = 0; i < 400 && g_callbacks.load() < 4; ++i)
        {
            Sleep(10);
            AsynchronousLoader::processCallbacks();
        }
        CHECK_EQ(g_callbacks.load(), 4);
        CHECK(AsynchronousLoader::isIdle());
        CHECK_EQ(AsynchronousLoader::getNumberOfCachedBytes(), 0);

        AsynchronousLoader::shutdown();
        CHECK(!AsynchronousLoader::isInstalled());
        SharedFileConfig::setSource(nullptr);
        ConfigSharedFile::install();
        TreeFile::removeAllSearches();
        DeleteFileA((dir + "\\async.iff").c_str()); DeleteFileA((dir + "\\a.txt").c_str()); DeleteFileA((dir + "\\b.txt").c_str());
        DeleteFileA((dir + "\\small.txt").c_str()); DeleteFileA((dir + "\\big.bin").c_str()); RemoveDirectoryA(dir.c_str());
    }
}   // namespace

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    char temp[MAX_PATH];
    GetTempPathA(MAX_PATH, temp);
    g_root = std::string(temp) + "sharedfile_unit_" + std::to_string(GetCurrentProcessId());
    CreateDirectoryA(g_root.c_str(), nullptr);

    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    {
        TestConfig cfg;
        SharedFileConfig::setSource(&cfg);
        SetupSharedFile::install(true, 0);        // threaded FileStreamer, no sku bits, empty configuration
        SharedFileConfig::setSource(nullptr);
    }
    CHECK(TreeFile::isInstalled() && FileStreamer::isInstalled());
    TreeFile::removeAllSearches();

    std::printf("testFixUp\n");
    testFixUp();
    std::printf("testSearchTrees\n");
    testSearchTrees();
    std::printf("testSearchPathAndAbsolute\n");
    testSearchPathAndAbsolute();
    std::printf("testInstallFromConfig\n");
    testInstallFromConfig();
    std::printf("testFileStreamerThreaded\n");
    testFileStreamerThreaded();
    std::printf("testFileObjects\n");
    testFileObjects();
    std::printf("testFileNameUtils\n");
    testFileNameUtils();
    std::printf("testIffWriteAndRead\n");
    testIffWriteAndRead();
    std::printf("testIndentedFileWriter\n");
    testIndentedFileWriter();
    std::printf("testAsynchronousLoader\n");
    testAsynchronousLoader();

    ExitChain::run();                              // FileStreamerThread::remove joins the file thread
    CHECK(!FileStreamer::isInstalled() && !TreeFile::isInstalled());
    RemoveDirectoryA(g_root.c_str());
    std::printf("sharedfile_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
