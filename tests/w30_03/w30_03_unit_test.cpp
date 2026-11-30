// w30_03_unit_test -- start-up install steps of the shared and graphics libraries.  No game installation is needed.
//   PooledString: interning identity, reference counts, assignment rules, ordering, the length-prefixed wire form, remove
//   LocationManager: the shared "Node memoryBlockManager" (element size 0x18) and its exit chain removal
//   SetupSharedObject step: the two ObjectTemplate crash text buffers join / leave CrashReportInformation, their text is what the constructor and
//     loadFromIff write
//   ClientObjectConfig::screenShader: a string option (read with getKeyString), NULL when absent
//   TextureList cleanup callback registration helper
// Expectations come from the behaviour of the original (see the headers), not from the implementation.
#include "ClientObjectServices.h"
#include "ConfigFile.h"
#include "CrashReportInformation.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LocationManager.h"
#include "MemoryBlockManager.h"
#include "ObjectTemplate.h"
#include "PerThreadData.h"
#include "PooledString.h"
#include "SetupSharedObjectCore.h"
#include "clientGraphics/TextureList.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    int g_checks = 0;
    int g_failures = 0;

    void check(bool ok, const char *what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL: %s\n", what);
        }
    }

    // a template without assets: a name and an empty load
    class TestTemplate : public ObjectTemplate
    {
    public:
        explicit TestTemplate(const std::string &name) : ObjectTemplate(name) {}
        virtual Tag getId() const { return 0x54455354; }
    protected:
        virtual void load(Iff &) {}
    };

    bool crashLinesContain(const char *pointer)
    {
        for (int i = 0; i < 64; ++i)
        {
            const char *const line = CrashReportInformation::get(i);
            if (!line)
                return false;
            if (line == pointer)
                return true;
        }
        return false;
    }

    void pooledStringTests()
    {
        check(!PooledString::isInstalled(), "PooledString not installed at first");
        PooledString::install();
        check(PooledString::isInstalled(), "PooledString::install sets");
        check(PooledString::getPoolSize() == 0, "the pool starts empty (size 0 at pool + 4)");

        {
            PooledString empty;                                   // the empty string
            check(empty.getString().empty(), "the default PooledString is the empty string");
            check(PooledString::getPoolSize() == 1, "the empty string is pooled");

            PooledString a("alpha");
            PooledString b(std::string("alpha"));
            check(a == b && !(a != b), "equal text -> the same pooled string (compares pointers)");
            check(&a.getString() == &b.getString(), "the interned std::string is shared");
            check(PooledString::getPoolSize() == 2, "two distinct texts are two entries");

            PooledString c(a);
            check(&c.getString() == &a.getString(), "copy shares the string");

            PooledString d("beta");
            check(a != d, "different text -> different pointers");
            check(PooledString::getPoolSize() == 3, "three entries");

            // assignment of equal text keeps the string
            const std::string *const before = &d.getString();
            d = "beta";
            check(&d.getString() == before, "operator=(const char *) with equal text keeps the held string");
            d = std::string("beta");
            check(&d.getString() == before, "operator=(std::string) with equal text keeps the held string");
            d = a;                                                // beta's only reference goes
            check(&d.getString() == &a.getString() && PooledString::getPoolSize() == 3 - 1 + 0, "assigning a PooledString releases the old entry (beta is gone)");
            d = d;                                                // equal pointers: nothing happens
            check(d == a, "self assignment keeps the value");

            // ordering: byte-wise, the shorter text first on a common prefix
            PooledString p("ab"), q("abc"), r("abd"), s("b");
            check(p < q && q < r && r < s && !(q < p) && !(p < p), "operator< orders by bytes, the prefix first");
            PooledString hi(std::string("a\xff")), lo(std::string("ab"));
            check(lo < hi, "bytes compare unsigned (0xff sorts after 'b')");
            PooledString nul(std::string("a\0b", 3)), nul2(std::string("a\0c", 3));
            check(nul < nul2 && nul != nul2 && nul.getString().size() == 3, "embedded zero bytes are part of the text");
        }
        check(PooledString::getPoolSize() == 0, "every string goes with its last reference");

        // the wire form
        {
            std::vector<uint8_t> bytes;
            PooledString("hi").put(bytes);
            check(bytes.size() == 4 && bytes[0] == 2 && bytes[1] == 0 && bytes[2] == 'h' && bytes[3] == 'i', "put: uint16 length, then the bytes");
            PooledString big(std::string(0xffff, 'x'));
            big.put(bytes);
            check(bytes.size() == 4 + 2 + 4 + 0xffff && bytes[4] == 0xff && bytes[5] == 0xff && bytes[6] == 0xff && bytes[7] == 0xff && bytes[8] == 0 && bytes[9] == 0,
                  "put: 0xffff (and more) escapes to a 32 bit length");
            const uint8_t *cursor = &bytes[0];
            PooledString x, y;
            check(x.get(cursor, &bytes[0] + bytes.size()) && x.getString() == "hi", "get reads a short string");
            check(y.get(cursor, &bytes[0] + bytes.size()) && y.getString().size() == 0xffff && cursor == &bytes[0] + bytes.size(), "get reads the escaped length");
            const uint8_t *shortCursor = &bytes[0];
            check(!x.get(shortCursor, &bytes[0] + 3) && shortCursor == &bytes[0] && x.getString() == "hi", "get on a truncated buffer fails and changes nothing");
        }

        // remove: the pool goes, the installed flag is cleared
        PooledString::remove();
        check(!PooledString::isInstalled() && PooledString::getPoolSize() == 0, "remove clears the pool and the flag");
    }

    void locationManagerTests()
    {
        MemoryBlockManager::install(false);
        check(!LocationManager::isInstalled(), "LocationManager not installed at first");
        LocationManager::install();
        MemoryBlockManager *const manager = LocationManager::getNodeMemoryBlockManager();
        check(manager != nullptr, "install creates the Node block manager");
        check(manager && manager->getElementSize() == 0x18, "element size 0x18");
        check(manager && std::strcmp(manager->getName(), "Node memoryBlockManager") == 0, "named \"Node memoryBlockManager\"");
        LocationManager::remove();
        check(!LocationManager::isInstalled() && LocationManager::getNodeMemoryBlockManager() == nullptr, "remove deletes the manager and clears");
    }

    void crashTextTests()
    {
        CrashReportInformation::clear();
        char *const constructorText = ObjectTemplate::getConstructorCrashBuffer();
        char *const iffText = ObjectTemplate::getLoadFromIffCrashBuffer();
        std::strcpy(constructorText, "stale");
        std::strcpy(iffText, "stale");

        SetupSharedObjectCore::installObjectTemplateCrashText();
        check(constructorText[0] == 0 && iffText[0] == 0, "the install clears the first byte of both buffers");
        check(crashLinesContain(constructorText) && crashLinesContain(iffText), "both buffers are crash report lines");

        TestTemplate objectTemplate("object/test/thing.iff");
        check(std::strcmp(constructorText, "ObjectTemplate_Constructor: object/test/thing.iff\n") == 0, "the constructor writes \"ObjectTemplate_Constructor: %s\\n\"");
        check(iffText[0] == 0, "loadFromIff has not run");
        {
            Iff empty;
            objectTemplate.loadFromIff(empty);   // "ObjectTemplate_Iff: %s\n", then preLoad / load / postLoad
            check(std::strcmp(iffText, "ObjectTemplate_Iff: object/test/thing.iff\n") == 0, "loadFromIff writes \"ObjectTemplate_Iff: %s\\n\"");
        }
        {
            // an empty name prints "<NULL>" (the original compares the std::string's begin and end)
            TestTemplate unnamed("");
            check(std::strcmp(constructorText, "ObjectTemplate_Constructor: <NULL>\n") == 0, "an empty name is written as <NULL>");
            // _vsnprintf with count 0x207 keeps 0x207 characters of a longer text, the zero at 0x207 ends it
            const std::string longName(0x300, 'n');
            TestTemplate longOne(longName);
            const std::string expected = ("ObjectTemplate_Constructor: " + longName).substr(0, 0x207);
            check(std::strlen(constructorText) == 0x207 && expected == constructorText, "a long text keeps 0x207 characters (count 0x207, terminator at 0x207)");
        }

        // the exit chain entry "ObjectTemplate" takes both lines out again
        ExitChain::run();
        check(!crashLinesContain(constructorText) && !crashLinesContain(iffText), "the exit chain removes both lines");
    }

    void screenShaderTests()
    {
        {
            ConfigFile none;
            none.loadString("[ClientObject]\nforceLowDetailLevels=1\n", ".");
            ClientObjectConfig::install(none);
            check(ClientObjectConfig::getScreenShader() == nullptr, "no screenShader key -> NULL (default 0)");
        }
        {
            ConfigFile some;
            some.loadString("[ClientObject]\nscreenShader=shader/screen_blur.sht\n", ".");
            ClientObjectConfig::install(some);
            const char *const name = ClientObjectConfig::getScreenShader();
            check(name && std::strcmp(name, "shader/screen_blur.sht") == 0, "screenShader is read as a string");
        }
    }

    void textureListTests()
    {
        TextureList::CleanupCallbackFunction f = []() {};
        check(!TextureList::hasCleanupCallbackFunction(f), "callback not registered at first");
        TextureList::addCleanupCallbackFunction(f);
        check(TextureList::hasCleanupCallbackFunction(f), "callback registered");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();   // ExitChain::add keeps its entries per thread
    std::printf("start\n");
    pooledStringTests();
    std::printf("pooled done\n");
    locationManagerTests();
    crashTextTests();
    screenShaderTests();
    textureListTests();
    std::printf("w30_03_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
