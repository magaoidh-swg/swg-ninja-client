// xml_unit_test.cpp -- behaviour tests of sharedXml (XmlTreeNode Fatal texts and rules, XmlTreeDocument / XmlTreeDocumentList caching and
// reference counting, SetupSharedXml / SetupSharedRegex install rules).  libxml2 is replaced by a stub parser that returns a small fixed tree,
// so the document list logic (TreeFile read, cache hit, release, stopTracking) is tested without a real XML parser.
// The messages and rules are the original's.
#include "AbstractFile.h"
#include "ConfigFile.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "Report.h"
#include "SetupSharedFile.h"
#include "SetupSharedRegex.h"
#include "SetupSharedXml.h"
#include "TestHarness.h"
#include "TreeFile.h"
#include "XmlTreeDocument.h"
#include "XmlTreeDocumentList.h"
#include "XmlTreeNode.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace
{
    struct EmptyConfig : SharedFileConfig::Source
    {
        int getKeyInt(const char *, const char *, int, int d) const { return d; }
        bool getKeyBool(const char *, const char *, int, bool d) const { return d; }
        const char *getKeyString(const char *, const char *, int, const char *) const { return 0; }
    };

    int g_memSetupCalls = 0;
    int g_parseCalls = 0;
    int g_freeCalls = 0;
    int g_cleanupCalls = 0;
    int g_memSetupResult = 0;
    std::string g_lastParsed;
    XmlNode g_root;

    int stubMemSetup(XmlBackend::FreeFunction f, XmlBackend::MallocFunction m, XmlBackend::ReallocFunction r, XmlBackend::StrdupFunction s)
    {
        ++g_memSetupCalls;
        // the handlers are a consistent set
        void *p = m(16);
        p = r(p, 64);
        char *d = s("abc");
        CHECK(p != 0 && d != 0 && std::strcmp(d, "abc") == 0);
        CHECK(s(0) == 0);
        f(p);
        f(d);
        return g_memSetupResult;
    }
    void *stubParse(const char *buffer, int size)
    {
        ++g_parseCalls;
        g_lastParsed.assign(buffer, static_cast<size_t>(size));
        if (g_lastParsed.find("BAD") != std::string::npos)
            return 0;
        return &g_root;
    }
    void stubFree(void *) { ++g_freeCalls; }
    XmlNode *stubRoot(void *doc) { return static_cast<XmlNode *>(doc); }
    void stubCleanup() { ++g_cleanupCalls; }

    bool fatalContains(const std::function<void()> &fn, const char *text)
    {
        try { fn(); }
        catch (const FatalException &e) { return std::strstr(e.what(), text) != 0; }
        return false;
    }
}

static void testNodeFatals()
{
    XmlNode elem, attrNode, attrText, textNode;
    std::memset(&elem, 0, sizeof(elem)); std::memset(&attrNode, 0, sizeof(attrNode));
    std::memset(&attrText, 0, sizeof(attrText)); std::memset(&textNode, 0, sizeof(textNode));
    elem.type = XmlNode::NT_Element; elem.name = "Element";
    attrNode.type = XmlNode::NT_Attribute; attrNode.name = "Color"; attrNode.children = &attrText;
    attrText.type = XmlNode::NT_Text; attrText.name = "text"; attrText.content = const_cast<char *>("12");
    elem.properties = &attrNode;
    textNode.type = XmlNode::NT_Text; textNode.name = "text"; textNode.content = const_cast<char *>("hello");

    XmlTreeNode e(&elem), t(&textNode), n(0);
    CHECK(e.isElement() && !e.isText() && !e.isNull());
    CHECK(t.isText() && !t.isElement());
    CHECK(n.isNull());
    CHECK_STR(n.getName(), "<null tree node>");
    CHECK_STR(t.getTextValue(), "hello");
    CHECK(e.getTextValue() == 0);

    // attribute lookups are case-insensitive
    CHECK(e.getElementAttributeValueNode("COLOR", false).getRawNode() == &attrText);
    int value = 0;
    CHECK(e.getElementAttributeAsInt("color", value, false) && value == 12);
    std::string s;
    CHECK(e.getElementAttributeAsString("Color", s, false) && s == "12");

    FoundationDebug::setThrowOnFatal(true);
    bool ok = false;
    try { e.getElementAttributeValueNode("Missing", false); } catch (const FatalException &x) { ok = std::strstr(x.what(), "getElementAttributeValueNode(): failed to find attribute [Missing] on element node [Element].") != 0; }
    CHECK(ok);
    ok = false;
    try { t.getElementAttributeValueNode("x", false); } catch (const FatalException &x) { ok = std::strstr(x.what(), "getElementAttributeValueNode(): node [text] is not an element.") != 0; }
    CHECK(ok);
    ok = false;
    try { n.getElementAttributeValueNode("x", false); } catch (const FatalException &x) { ok = std::strstr(x.what(), "getElementAttributeValueNode(): node [<null node>] is not an element.") != 0; }
    CHECK(ok);
    ok = false;
    try { e.getElementAttributeValueNode(0, false); } catch (const FatalException &x) { ok = std::strstr(x.what(), "getElementAttributeValueNode(): attributeName is NULL.") != 0; }
    CHECK(ok);
    CHECK(e.getElementAttributeValueNode("Missing", true).isNull());   // optional: no Fatal
    ok = false;
    float f = 0;
    attrText.content = const_cast<char *>("zz");
    try { e.getElementAttributeAsFloat("Color", f, false); } catch (const FatalException &x) { ok = std::strstr(x.what(), "could not convert [zz] into a float") != 0; }
    CHECK(ok);
    ok = false;
    try { e.getElementAttributeAsInt("Color", value, false); } catch (const FatalException &x) { ok = std::strstr(x.what(), "could not convert [zz] into an integer") != 0; }
    CHECK(ok);
    CHECK(!e.getElementAttributeAsInt("Color", value, true));
    ok = false;
    try { e.assertIsElement("Other"); } catch (const FatalException &x) { ok = std::strstr(x.what(), "expecting element named [Other], found element named [Element] instead.") != 0; }
    CHECK(ok);
    e.assertIsElement("ELEMENT");   // case-insensitive
    ok = false;
    try { t.assertIsElement(0); } catch (const FatalException &x) { ok = std::strstr(x.what(), "expecting element named [<null element name>], found non-element entity named [text].") != 0; }
    CHECK(ok);
    FoundationDebug::setThrowOnFatal(false);
}

static void testSetupAndList()
{
    XmlBackend backend;
    backend.memSetup = &stubMemSetup;
    backend.parseMemory = &stubParse;
    backend.freeDoc = &stubFree;
    backend.getRootElement = &stubRoot;
    backend.cleanupParser = &stubCleanup;

    FoundationDebug::setThrowOnFatal(true);
    CHECK(!SetupSharedXml::isInstalled());
    CHECK(fatalContains([] { SetupSharedXml::remove(); }, "SetupSharedXml not installed."));
    CHECK(fatalContains([] { XmlTreeDocumentList::remove(); }, "XmlTreeDocumentList not installed."));

    g_memSetupResult = 5;
    bool ok = false;
    try { SetupSharedXml::install(&backend); } catch (const FatalException &x) { ok = std::strstr(x.what(), "sharedXml failed to install memory handlers with error code [5].") != 0; }
    CHECK(ok);
    CHECK(!SetupSharedXml::isInstalled());
    g_memSetupResult = 0;

    SetupSharedXml::install(&backend);
    CHECK(SetupSharedXml::isInstalled() && XmlTreeDocumentList::isInstalled());
    CHECK_EQ(g_memSetupCalls, 2);
    ok = false;
    try { SetupSharedXml::install(&backend); } catch (const FatalException &x) { ok = std::strstr(x.what(), "SetupSharedXml already installed.") != 0; }
    CHECK(ok);
    CHECK(fatalContains([] { XmlTreeDocumentList::install(); }, "XmlTreeDocumentList already installed."));

    // a file in the TreeFile search path
    std::string fileName = "xml_unit_test_doc.xml";
    {
        FILE *fp = std::fopen(fileName.c_str(), "wb");
        CHECK(fp != 0);
        if (fp) { std::fputs("<root/>", fp); std::fclose(fp); }
    }
    TreeFile::addSearchPath(".", 1);

    PersistentCrcString name(fileName.c_str(), true);
    XmlTreeDocument *a = XmlTreeDocumentList::fetch(name);
    CHECK(a != 0);
    CHECK_EQ(g_parseCalls, 1);
    CHECK_EQ(g_lastParsed, std::string("<root/>"));
    CHECK_EQ(a->getReferenceCount(), 1);
    CHECK_EQ(XmlTreeDocumentList::getTrackedCount(), 1);
    CHECK(a->getRootNode().getRawNode() == &g_root);

    // a second fetch of the same name (different spelling, same CRC) is a cache hit
    PersistentCrcString upper("XML_UNIT_TEST_DOC.XML", true);
    XmlTreeDocument *b = XmlTreeDocumentList::fetch(upper);
    CHECK(b == a);
    CHECK_EQ(g_parseCalls, 1);
    CHECK_EQ(a->getReferenceCount(), 2);

    a->release();
    CHECK_EQ(g_freeCalls, 0);
    CHECK_EQ(XmlTreeDocumentList::getTrackedCount(), 1);
    b->release();   // last reference: stopTracking + destroy + xmlFreeDoc
    CHECK_EQ(g_freeCalls, 1);
    CHECK_EQ(XmlTreeDocumentList::getTrackedCount(), 0);

    // parse failure
    {
        FILE *fp = std::fopen("xml_unit_test_bad.xml", "wb");
        if (fp) { std::fputs("BAD", fp); std::fclose(fp); }
        PersistentCrcString bad("xml_unit_test_bad.xml", true);
        ok = false;
        try { XmlTreeDocumentList::fetch(bad); } catch (const FatalException &x) { ok = std::strstr(x.what(), "xmlParseMemory() returned NULL when parsing contents of file [xml_unit_test_bad.xml].") != 0; }
        CHECK(ok);
        std::remove("xml_unit_test_bad.xml");
    }

    // reference count rules
    {
        XmlTreeDocument *d = new XmlTreeDocument(name, &g_root);
        CHECK(fatalContains([d] { d->release(); }, "XmlTreeDocument::release(): invalid reference count handling, reference count=[0]."));
        delete d;
        ok = false;
        try { XmlTreeDocument(name, 0); } catch (const FatalException &x) { ok = std::strstr(x.what(), "XmlTreeDocument(): tried to tconstruct") == 0 && std::strstr(x.what(), "tried to construct with a NULL xmlDocument.") != 0; }
        CHECK(ok);
        CHECK(fatalContains([] { XmlTreeDocumentList::stopTracking(0); }, "XmlTreeDocumentList::stopTracking(): null document passed in."));
        XmlTreeDocument *d2 = new XmlTreeDocument(name, &g_root);
        CHECK(fatalContains([d2] { XmlTreeDocumentList::stopTracking(d2); }, "not tracked."));
        delete d2;
    }
    std::remove(fileName.c_str());

    SetupSharedXml::remove();
    CHECK(!SetupSharedXml::isInstalled());
    CHECK_EQ(g_cleanupCalls, 1);
    XmlTreeDocumentList::remove();
    FoundationDebug::setThrowOnFatal(false);
}

static void testRegex()
{
    ConfigFile config;
    config.loadString("[SharedRegex]\n\tsample=1\n", ".");
    SetupSharedRegex::AllocateFunction const oldMalloc = SetupSharedRegex::pcreMalloc();
    SetupSharedRegex::install(&config);
    CHECK(SetupSharedRegex::isInstalled());
    CHECK(SetupSharedRegex::getSample());
    CHECK(SetupSharedRegex::pcreMalloc() == &SetupSharedRegex::allocate);
    CHECK(SetupSharedRegex::pcreFree() == &SetupSharedRegex::release);
    void *p = SetupSharedRegex::pcreMalloc()(32);
    CHECK(p != 0);
    SetupSharedRegex::pcreFree()(p);
    SetupSharedRegex::remove();
    CHECK(!SetupSharedRegex::isInstalled());
    CHECK(SetupSharedRegex::pcreMalloc() == oldMalloc);
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    {
        EmptyConfig cfg;
        SharedFileConfig::setSource(&cfg);
        SetupSharedFile::install(false, 0);
        SharedFileConfig::setSource(0);
    }
    PersistentCrcString::install();
    testNodeFatals();
    testSetupAndList();
    testRegex();
    std::printf("xml_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
