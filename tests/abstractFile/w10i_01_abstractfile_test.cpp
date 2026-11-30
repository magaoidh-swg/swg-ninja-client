// w10i_01_abstractfile_test -- the single AbstractFile class and the chat parser hooks.
//   (1) ONE AbstractFile: the class sharedLog (FileLogObserver), the command parser alias files, sharedFile and the localization library all use is the one of
//       src/shared/sharedFile/abstractFile (the vtable order of the original, sizeof AbstractFile 8 / StdioFile 0x10).  The same .stf is loaded through a StdioFile-backed
//       factory (StdioFileFactory) and through the localization library's in-memory file; both must give the identical table.
//   (2) StdioFile behaves like the original through the AbstractFile interface (seek/read/write/length/readEntireFileAndClose).
//   (3) the wiring that needed (1): SwgCuiChatScreensSetup::installParserHooks answers the "chatRoom" and "ui" sub parsers and binds the default parser's
//       gameOptionChanged (Game) to SwgCuiOptExternals::invokeOptionsChangedCallback; a "help" line typed into the default parser is dispatched.
// Expectations follow the behaviour of the original and the layout comments of the headers (no client install needed).
#include "AbstractFile.h"
#include "LocalizedStringTable.h"
#include "NetworkId.h"
#include "StdioFile.h"
#include "SwgCuiChatScreensSetup.h"
#include "SwgCuiCommandParserDefault.h"
#include "SwgCuiOptExternals.h"
#include "TestHarness.h"
#include "TreeFileFactory.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

#if defined(_M_IX86)
static_assert(sizeof(AbstractFile) == 8, "AbstractFile: +0 vptr, +4 priority");
static_assert(sizeof(StdioFile) == 0x10, "StdioFile: +8 FILE *, +0xc bool (allocates 0x10)");
#endif
static_assert(std::is_base_of<AbstractFile, StdioFile>::value, "StdioFile derives from the one AbstractFile");
static_assert(std::is_base_of<AbstractFile, StfMemoryFile>::value, "the localization file derives from the one AbstractFile");
static_assert(std::is_same<decltype(&AbstractFile::read), int (AbstractFile::*)(void *, int)>::value, "slot 5: read(void *, int) -> int");

namespace
{
    const char *kFile = "w10i_01_test.bin";

    void put32(std::vector<uint8_t> &v, uint32_t x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<uint8_t>(x >> (8 * i)));
    }

    // a version 1 .stf with two entries
    std::vector<uint8_t> makeStf()
    {
        static const char *const names[2] = { "alpha", "beta" };
        static const char *const texts[2] = { "Hello", "World!" };
        std::vector<uint8_t> v;
        put32(v, 0xabcd);
        v.push_back(1);
        put32(v, 3);
        put32(v, 2);
        for (uint32_t i = 0; i < 2; ++i)
        {
            put32(v, i + 1);
            put32(v, 0x1000 + i);
            const size_t n = std::strlen(texts[i]);
            put32(v, static_cast<uint32_t>(n));
            for (size_t k = 0; k < n; ++k)
            {
                v.push_back(static_cast<uint8_t>(texts[i][k]));
                v.push_back(0);
            }
        }
        for (uint32_t i = 0; i < 2; ++i)
        {
            put32(v, i + 1);
            const size_t n = std::strlen(names[i]);
            put32(v, static_cast<uint32_t>(n));
            for (size_t k = 0; k < n; ++k)
                v.push_back(static_cast<uint8_t>(names[i][k]));
        }
        return v;
    }

    std::string describe(LocalizedStringTable *table)
    {
        if (!table)
            return "<null>";
        const LocalizedString *a = table->getLocalizedString(std::string("alpha"));
        const LocalizedString *b = table->getLocalizedString(std::string("beta"));
        std::string out = a ? Unicode::wideToNarrow(a->getString()) : "<no alpha>";
        out += "|";
        out += b ? Unicode::wideToNarrow(b->getString()) : "<no beta>";
        return out;
    }

    void writeFile(const std::vector<uint8_t> &bytes, size_t count)
    {
        std::FILE *f = std::fopen(kFile, "wb");
        CHECK(f != nullptr);
        if (f)
        {
            std::fwrite(&bytes[0], 1, count, f);
            std::fclose(f);
        }
    }

    void testStfThroughBothFiles()
    {
        std::printf("-- one .stf through StdioFile and through the localization file\n");
        const std::vector<uint8_t> bytes = makeStf();
        writeFile(bytes, bytes.size());

        StdioFileFactory stdioFactory;
        LocalizedStringTable *viaStdio = LocalizedStringTable::load(stdioFactory, kFile);
        MemoryFileFactory memoryFactory;
        memoryFactory.add(kFile, bytes);
        LocalizedStringTable *viaMemory = LocalizedStringTable::load(memoryFactory, kFile);
        CHECK(viaStdio != nullptr);
        CHECK(viaMemory != nullptr);
        CHECK_EQ(describe(viaStdio), std::string("Hello|World!"));
        CHECK_EQ(describe(viaMemory), describe(viaStdio));
        delete viaStdio;
        delete viaMemory;

        // the StdioFile of the sharedLog header is the same type
        {
            StdioFile f(kFile, "rb");
            AbstractFile &base = f;
            CHECK(base.isOpen());
            CHECK_EQ(base.length(), static_cast<int>(bytes.size()));
        }

        // a truncated file (the last name "beta" lacks 3 bytes) is rejected through both paths: the loaders here need the full count (readExact).
        // The original only tests read() != 0 and would keep the short read with an uninitialised tail; see readExact in LocalizedStringTable.cpp.
        writeFile(bytes, bytes.size() - 3);
        LocalizedStringTable *cut = LocalizedStringTable::load(stdioFactory, kFile);
        MemoryFileFactory cutFactory;
        cutFactory.add(kFile, std::vector<uint8_t>(bytes.begin(), bytes.end() - 3));
        LocalizedStringTable *cutMemory = LocalizedStringTable::load(cutFactory, kFile);
        CHECK(cut == nullptr);
        CHECK(cutMemory == nullptr);
        delete cut;
        delete cutMemory;
        std::remove(kFile);
    }

    void testStdioFileInterface()
    {
        std::printf("-- StdioFile through the AbstractFile interface\n");
        {
            StdioFile w(kFile, "wb");
            AbstractFile &a = w;
            CHECK_EQ(a.write(5, "hello"), 5);
            CHECK_EQ(a.tell(), 5);
            a.flush();
            CHECK(a.seek(AbstractFile::SeekBegin, 1));
            CHECK_EQ(a.tell(), 1);
        }
        {
            StdioFile r(kFile, "rb");
            AbstractFile &a = r;
            CHECK_EQ(a.length(), 5);
            CHECK_EQ(a.tell(), 0);                           // length() restores the position
            char buffer[8] = {};
            CHECK_EQ(a.read(buffer, 3), 3);
            CHECK(std::strncmp(buffer, "hel", 3) == 0);
            CHECK(a.seek(AbstractFile::SeekEnd, -1));
            CHECK_EQ(a.read(buffer, 4), 1);                  // short read: the byte count
            CHECK(a.seek(static_cast<AbstractFile::SeekType>(7), 0));   // unknown seek type: fseek skipped, true
            unsigned char *all = a.readEntireFileAndClose();
            CHECK(all != nullptr);
            CHECK(all && std::memcmp(all, "hello", 5) == 0);
            ::operator delete(all);                          // allocated with operator new (sfAlloc)
            CHECK(!a.isOpen());
        }
        StdioFile missing("no/such/dir/w10i.bin", "rb");
        CHECK(!missing.isOpen());
        CHECK_EQ(missing.tell(), 0);
        StdioFileFactory factory;
        CHECK(factory.createFile(nullptr, "rb") == nullptr);
        CHECK(factory.createFile("x", "") == nullptr);
        std::remove(kFile);
    }

#if defined(_M_IX86) && defined(_MSC_VER)
    // The graphics plugin (Direct3d9Shader.cpp include handler) and the original exe use the AbstractFile of TreeFile::open through raw vtable slots:
    // 0 scalar deleting dtor, 2 (+8) length, 3 (+0xc) tell, 4 (+0x10) seek(type, offset), 5 (+0x14) read(buffer, n), 9 (+0x24) readEntireFileAndClose.
    // The one AbstractFile class must keep that order (ClientGraphicsSetup's PluginTreeFile relies on it).
    void testOriginalVtableSlots()
    {
        std::printf("-- original vtable slots of the one AbstractFile\n");
        typedef void *(__thiscall *DeleteFn)(void *, unsigned);
        typedef int   (__thiscall *IntFn)(const void *);
        typedef bool  (__thiscall *SeekFn)(void *, int, int);
        typedef int   (__thiscall *ReadFn)(void *, void *, int);
        typedef unsigned char *(__thiscall *ReadAllFn)(void *);
        const uint8_t data[5] = { 'a', 'b', 'c', 'd', 'e' };
        AbstractFile *file = new StfMemoryFile(data, sizeof(data));
        void **vtable = *reinterpret_cast<void ***>(file);
        CHECK_EQ(reinterpret_cast<IntFn>(vtable[2])(file), 5);                          // length
        CHECK(reinterpret_cast<SeekFn>(vtable[4])(file, AbstractFile::SeekBegin, 1));  // seek
        CHECK_EQ(reinterpret_cast<IntFn>(vtable[3])(file), 1);                          // tell
        char two[2] = {};
        CHECK_EQ(reinterpret_cast<ReadFn>(vtable[5])(file, two, 2), 2);                 // read
        CHECK(two[0] == 'b' && two[1] == 'c');
        unsigned char *all = reinterpret_cast<ReadAllFn>(vtable[9])(file);             // readEntireFileAndClose (seeks to 0 first)
        CHECK(all && std::memcmp(all, data, sizeof(data)) == 0);
        ::operator delete(all);
        reinterpret_cast<DeleteFn>(vtable[0])(file, 1);                                 // scalar deleting destructor
    }
#endif

    typedef SwgCuiCommandParserDefault P;
    int s_optionsChanged = 0;
    void onOptionsChanged() { ++s_optionsChanged; }

    void testParserWiring()
    {
        std::printf("-- chat parser hooks\n");
        P::resetHost();
        SwgCuiChatScreensSetup::resetParserHookForTests();
        SwgCuiChatScreensSetup::installParserHooks();
        CHECK(static_cast<bool>(P::host().createSubParsers));
        CHECK(static_cast<bool>(P::host().gameOptionChanged));

        // an option change reaches the callback the options window registered
        SwgCuiOptExternals::hooks().setOptionsChangedCallback(&onOptionsChanged);
        P::host().gameOptionChanged();
        CHECK_EQ(s_optionsChanged, 1);

        // the sub parsers the constructors add
        const std::vector<CommandParser *> parsers = P::host().createSubParsers();
        CHECK_EQ(parsers.size(), static_cast<size_t>(2));
        if (parsers.size() == 2)
        {
            CHECK_EQ(Unicode::wideToNarrow(parsers[0]->getCmd()), std::string("chatRoom"));
            CHECK_EQ(Unicode::wideToNarrow(parsers[1]->getCmd()), std::string("ui"));
        }
        for (size_t i = 0; i < parsers.size(); ++i)
            delete parsers[i];

        // a scripted "help <command>" line typed in the chat window reaches the parser and is answered
        P parser(nullptr);
        Unicode::String result;
        const CommandParser::ErrorType error = parser.parse(NetworkId::cms_invalid, Unicode::narrowToWide("help version"), result);
        CHECK(error != CommandParser::ERR_NO_NODES);
        CHECK(Unicode::wideToNarrow(result).find("Show version info.") != std::string::npos);

        P::resetHost();
        SwgCuiChatScreensSetup::resetParserHookForTests();
    }
}

int main()
{
    testStfThroughBothFiles();
    testStdioFileInterface();
#if defined(_M_IX86) && defined(_MSC_VER)
    testOriginalVtableSlots();
#endif
    testParserWiring();
    std::printf("w10i_01_abstractfile_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
