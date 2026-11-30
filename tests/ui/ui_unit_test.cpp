// ui_unit_test -- behaviour of the UI library core with hand-derived expectations.
// These tests pin the documented semantics so that a regression is caught.
#include "TestHarness.h"

#include "UIBaseObject.h"
#include "UILoader.h"
#include "UILowerString.h"
#include "UIClock.h"
#include "UIManager.h"
#include "UINamespace.h"
#include "UIOutputStream.h"
#include "UIOpacityEffector.h"
#include "UIPacking.h"
#include "UIPage.h"
#include "UIRunner.h"
#include "UITypes.h"
#include "UIUnknown.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    UIString W(const char *s);
    std::string N(const UIString &s);
    void testScriptEngineAbsentByDefault()
    {
        // Original UIManager::UIManager starts with no script engine
        // ExecuteScript is a no-op until one is installed.
        UIManager &manager = UIManager::gUIManager();
        UIPage *page = new UIPage;
        page->Attach(nullptr);
        CHECK(page->SetPropertyNarrow(UIWidget::PropertyName::OnEnable, "test_probe=1"));
        page->SetEnabled(false);
        page->SetEnabled(true);
        UIString value;
        CHECK(!page->GetProperty(UILowerString("test_probe"), value));
        manager.SetScriptEngineEnabled(true);
        page->SetEnabled(false);
        page->SetEnabled(true);
        CHECK(page->GetProperty(UILowerString("test_probe"), value));
        CHECK_EQ(N(value), "1");
        manager.SetScriptEngineEnabled(false);
        page->Detach(nullptr);
    }
    void testRunnerClock()
    {
        UIManager &manager = UIManager::gUIManager();
        UIClock &clock = UIClock::gUIClock();
        clock.Reset();
        UIPage *root = new UIPage;
        UIRunner *runner = new UIRunner;
        UIPage *one = new UIPage;
        UIPage *two = new UIPage;
        UIOpacityEffector *on = new UIOpacityEffector;
        UIOpacityEffector *off = new UIOpacityEffector;
        on->SetName("runner_on"); off->SetName("runner_off");
        root->AddChild(on); root->AddChild(off); root->AddChild(runner);
        runner->AddChild(one); runner->AddChild(two);
        manager.SetRootPage(root);
        CHECK(runner->SetProperty(UIRunner::PropertyName::RunEffectorsOn, W("runner_on")));
        CHECK(runner->SetProperty(UIRunner::PropertyName::RunEffectorsOff, W("runner_off")));
        CHECK(runner->SetProperty(UIRunner::PropertyName::RunDelayAdvance, W("17")));
        UIString value;
        CHECK(runner->GetProperty(UIRunner::PropertyName::RunDelayAdvance,value));
        CHECK(N(value)=="16"); // 17 ms truncates to one 60 Hz clock tick, as in the binary
        runner->SetPaused(false);
        clock.Advance(1);
        CHECK(manager.HasEffector(on,one));
        CHECK(!manager.HasEffector(on,two));
        clock.Advance(1); // the original advances only when current time > next time
        CHECK(manager.HasEffector(on,one));
        clock.Advance(1);
        CHECK(!manager.HasEffector(on,one));
        CHECK(manager.HasEffector(off,one));
        CHECK(manager.HasEffector(on,two));
        runner->SetPaused(true);
        clock.Advance(10);
        CHECK(manager.HasEffector(on,two));
        manager.SetRootPage(nullptr);
    }

    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    // bit-by-bit MSB-first CRC-32 (poly 0x04C11DB7, init 0xFFFFFFFF, final NOT) over the lower-cased bytes -- independent of the table-driven library code
    uint32_t referenceHash(const std::string &s)
    {
        if (s.empty())
            return 0;
        uint32_t crc = 0xffffffffu;
        for (size_t i = 0; i < s.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(s[i]);
            if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + 32);
            crc ^= static_cast<uint32_t>(c) << 24;
            for (int b = 0; b < 8; ++b)
                crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : (crc << 1);
        }
        return ~crc;
    }

    void testStrings()
    {
        std::printf("strings\n");
        CHECK(UIUnicode::narrowToWide("abc") == UIString({ 'a', 'b', 'c' }));
        UIString high;
        high.push_back(UIChar(0x141));
        CHECK_EQ(N(high), std::string("A"));   // wide -> narrow keeps the low byte
        CHECK_EQ(UIUnicode::icmp(W("HeLLo"), W("hello")), 0);
        CHECK(UIUnicode::icmp(W("abc"), W("abd")) < 0);
    }

    void testLowerString()
    {
        std::printf("UILowerString\n");
        const char *const names[] = { "Name", "name", "NAME", "BackgroundColor", "x", "A.b-c_D" };
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            CHECK_EQ(UILowerString(names[i]).hash(), referenceHash(names[i]));
        CHECK(UILowerString("Name") == UILowerString("nAME"));
        CHECK(UILowerString("Name") != UILowerString("Names"));
        CHECK(UILowerString("").empty());
        CHECK_EQ(UILowerString("").hash(), 0u);
        // the first spelling registered for a hash is the one reported
        const UILowerString first("FirstSpellingWins");
        const UILowerString second("firstspellingwins");
        CHECK_STR(second.get().c_str(), "FirstSpellingWins");
        CHECK(first == second);
        // ordering is case-insensitive alphabetical
        CHECK(UILowerString("apple") < UILowerString("Banana"));
        CHECK(!(UILowerString("Banana") < UILowerString("apple")));
        CHECK(!(UILowerString("apple") < UILowerString("APPLE")));
        std::map<UILowerString, int> m;
        m[UILowerString("zeta")] = 1; m[UILowerString("Alpha")] = 2; m[UILowerString("beta")] = 3;
        CHECK_STR(m.begin()->first.get().c_str(), "Alpha");
        CHECK_EQ(m.rbegin()->second, 1);
    }

    void testUtils()
    {
        std::printf("UIUtils\n");
        bool b = false;
        CHECK(UIUtils::ParseBoolean(W("true"), b) && b);
        CHECK(UIUtils::ParseBoolean(W("false"), b) && !b);
        CHECK(UIUtils::ParseBoolean(W("TRUE"), b) && b);
        CHECK(!UIUtils::ParseBoolean(W("maybe"), b));
        long l = 0;
        CHECK(UIUtils::ParseLong(W("-123"), l) && l == -123);
        CHECK(UIUtils::ParseLong(W("  42"), l) && l == 42);
        float f = 0;
        CHECK(UIUtils::ParseFloat(W("0.25"), f) && f == 0.25f);
        UIPoint p;
        CHECK(UIUtils::ParsePoint(W("10,-20"), p) && p.x == 10 && p.y == -20);
        CHECK(!UIUtils::ParsePoint(W("10"), p));
        UIRect r;
        CHECK(UIUtils::ParseRect(W("1,2,30,40"), r) && r.left == 1 && r.top == 2 && r.right == 30 && r.bottom == 40);
        UIColor c;
        CHECK(UIUtils::ParseColor(W("#ff8000"), c) && c.r == 255 && c.g == 128 && c.b == 0 && c.a == 255);
        CHECK(UIUtils::ParseColorARGB(W("#80ff8000"), c) && c.a == 0x80 && c.r == 255 && c.g == 128 && c.b == 0);
        CHECK(!UIUtils::ParseColor(W("ff8000"), c));

        UIString s;
        UIUtils::FormatLong(s, -5);
        CHECK_EQ(N(s), std::string("-5"));
        UIUtils::FormatPoint(s, UIPoint(3, 4));
        CHECK_EQ(N(s), std::string("3,4"));
        UIUtils::FormatRect(s, UIRect(1, 2, 3, 4));
        CHECK_EQ(N(s), std::string("1,2,3,4"));
        UIUtils::FormatBoolean(s, true);
        CHECK_EQ(N(s), std::string("true"));
        UIUtils::FormatColor(s, UIColor(255, 128, 0));
        CHECK_EQ(N(s), std::string("#FF8000"));
        UIUtils::FormatColorARGB(s, UIColor(255, 128, 0, 0x8a));
        CHECK_EQ(N(s), std::string("#8aFF8000"));
        UIUtils::FormatFloat(s, 0.5f);
        CHECK_EQ(N(s), std::string("0.50"));
        // the 2005 CRT rounds an exactly representable tie away from zero (the UCRT would print 2.12)
        UIUtils::FormatFloat(s, 2.125f);
        CHECK_EQ(N(s), std::string("2.13"));
        UIUtils::FormatFloat(s, -179.625f);
        CHECK_EQ(N(s), std::string("-179.63"));
        UIUtils::FormatFloatPoint(s, UIFloatPoint(1.5f, -0.25f));
        CHECK_EQ(N(s), std::string("1.50,-0.25"));

        // word movement over "alpha beta.gamma"
        int np = -1;
        const UIString text = W("alpha beta.gamma");
        CHECK(UIUtils::MovePointRightOneWord(text, 0, np));
        CHECK(np > 0 && np <= 6);
        CHECK(UIUtils::MovePointLeftOneWord(text, 16, np));
        CHECK(np < 16);
    }

    void testPacking()
    {
        std::printf("UIPacking\n");
        UIPacking::SizeInfo proportional;
        proportional.m_type = UIPacking::SizeInfo::Proportional;
        proportional.m_proportion.set(2, 3);
        CHECK_EQ(proportional.performPacking(0, 100, 300), 200L);   // 300 * 2 / 3
        UIPacking::SizeInfo user;
        user.m_type = UIPacking::SizeInfo::UserDefined;
        user.m_userProportion = 0.5f;
        CHECK_EQ(user.performPacking(0, 100, 100), 50L);

        UIPacking::LocationInfo loc;
        CHECK(loc.rulesMatch(UIPacking::LocationInfo()));
        UIPacking::LocationInfo other;
        other.m_type = UIPacking::LocationInfo::Proportional;
        CHECK(!loc.rulesMatch(other));
        CHECK_EQ(sizeof(UIPacking::SizeInfo), static_cast<size_t>(0x10));
        CHECK_EQ(sizeof(UIPacking::LocationInfo), static_cast<size_t>(0x18));

        UIPacking::Manager manager;
        CHECK(manager.getSizeInfo("Fixed") != nullptr);
        CHECK(manager.getSizeInfo("fixed") == manager.getSizeInfo("FIXED"));   // case-insensitive
        CHECK(manager.getSizeInfo("NoSuchPreset") == nullptr);
        CHECK(manager.getLocationInfo("NoSuchPreset") == nullptr);
    }

    UIPage *newPage(const char *name)
    {
        UIPage *p = new UIPage;
        p->SetName(name);
        return p;
    }

    void testObjects()
    {
        std::printf("UIBaseObject / UINamespace / UIPage\n");
        UIPage *root = new UIPage;   // (a Namespace holds no widgets, see below)
        root->SetName("root");
        UIPage *a = newPage("a");
        UIPage *b = newPage("b");
        UIPage *c = newPage("c");
        CHECK(root->AddChild(a));
        CHECK(a->AddChild(b));
        CHECK(a->AddChild(c));
        CHECK(a->GetParent() == root && b->GetParent() == a);
        CHECK(b->GetRoot() == root);
        CHECK(root->GetChild("a") == a);
        CHECK(root->GetChild("A") == a);   // case-insensitive
        CHECK(root->GetChild("missing") == nullptr);
        CHECK_EQ(root->GetChildCount(), 1ul);
        CHECK_EQ(a->GetChildCount(), 2ul);

        // type queries: Page is a Widget is an Object, but not a Namespace
        CHECK(a->IsA(TUIPage) && a->IsA(TUIWidget) && a->IsA(TUIObject) && !a->IsA(TUINamespace));
        UINamespace *nsObject = new UINamespace;
        CHECK(nsObject->IsA(TUINamespace) && !nsObject->IsA(TUIWidget) && nsObject->IsA(TUIObject));
        CHECK_STR(a->GetTypeName(), "Page");
        CHECK_STR(nsObject->GetTypeName(), "Namespace");

        // paths
        CHECK_EQ(b->GetFullPath(), std::string("/a.b"));   // absolute path: the root object itself is not part of it
        CHECK(root->GetObjectFromPath("a.b") == b);
        CHECK(root->GetObjectFromPath("a.b", TUIPage) == b);
        CHECK(root->GetObjectFromPath("a.b", TUINamespace) == nullptr);
        CHECK(root->GetObjectFromPath("/a.b") == b);   // absolute lookups start at the root
        CHECK(b->GetObjectFromPath("c") == c);        // relative lookups climb the parents until a child matches
        CHECK(b->GetObjectFromPath("this") == b);
        CHECK(root->GetObjectFromPath("a.zzz") == nullptr);
        UINarrowString rel;
        b->GetPathTo(rel, root);
        CHECK(!rel.empty());

        // a Namespace holds no widgets
        UIPage *w = newPage("w");
        UINamespace *inner = new UINamespace;
        inner->SetName("inner");
        CHECK(!nsObject->AddChild(w));
        CHECK(nsObject->AddChild(inner));
        CHECK(inner->AddChild(new UINamespace));
        CHECK(root->AddChild(inner));   // a Page accepts non-widget children

        // child order and movement
        UIBaseObject::UIObjectList kids;
        a->GetChildren(kids);
        CHECK(kids.size() == 2 && kids.front() == b && kids.back() == c);
        CHECK(a->CanChildMove(b, UIBaseObject::Down));
        CHECK(!a->CanChildMove(b, UIBaseObject::Up));
        CHECK(a->MoveChild(b, UIBaseObject::Down));
        kids.clear();
        a->GetChildren(kids);
        CHECK(kids.front() == c && kids.back() == b);
        CHECK(a->MoveChild(b, UIBaseObject::Top));
        kids.clear();
        a->GetChildren(kids);
        CHECK(kids.front() == b);

        UIPage *d = newPage("d");
        CHECK(a->InsertChildBefore(d, c));
        kids.clear();
        a->GetChildren(kids);
        std::vector<UIBaseObject *> v(kids.begin(), kids.end());
        CHECK(v.size() == 3 && v[0] == b && v[1] == d && v[2] == c);
        UIPage *e = newPage("e");
        CHECK(a->InsertChildAfter(e, b));
        kids.clear();
        a->GetChildren(kids);
        v.assign(kids.begin(), kids.end());
        CHECK(v.size() == 4 && v[1] == e);
        e->Attach(nullptr);   // keep e alive: RemoveChild drops the page's reference (Detach -> Destroy at 0), as the original does
        CHECK(a->RemoveChild(e));
        CHECK(e->GetParent() == nullptr);
        CHECK(!a->RemoveChild(e));
        e->Detach(nullptr);   // last reference: destroyed here

        // properties: the base map keeps unknown names verbatim; names are case-insensitive
        CHECK(a->SetProperty(UILowerString("Whatever"), W("v1")));
        UIString val;
        CHECK(a->GetProperty(UILowerString("whatever"), val) && N(val) == "v1");
        CHECK(!a->GetProperty(UILowerString("NotThere"), val));

        // widget properties and geometry
        CHECK(a->SetProperty(UILowerString("Location"), W("10,20")));
        CHECK(a->SetProperty(UILowerString("Size"), W("200,100")));
        CHECK(a->GetLocation() == UIPoint(10, 20) && a->GetSize() == UISize(200, 100));
        CHECK(a->GetProperty(UILowerString("Location"), val) && N(val) == "10,20");
        CHECK(a->GetProperty(UILowerString("Size"), val) && N(val) == "200,100");
        CHECK(b->SetProperty(UILowerString("Location"), W("5,5")));
        CHECK(b->SetProperty(UILowerString("Size"), W("50,50")));
        CHECK(b->GetWorldLocation() == UIPoint(15, 25));
        CHECK(a->SetProperty(UILowerString("Visible"), W("false")) && !a->IsVisible());
        CHECK(a->SetProperty(UILowerString("Visible"), W("true")) && a->IsVisible());
        CHECK(!a->SetProperty(UILowerString("Size"), W("garbage")));
        CHECK(a->GetSize() == UISize(200, 100));
        CHECK(a->SetProperty(UILowerString("Opacity"), W("0.5")));
        CHECK(a->GetProperty(UILowerString("Opacity"), val) && N(val) == "0.50");
        CHECK(a->SetProperty(UILowerString("BackgroundColor"), W("#102030")));
        CHECK(a->GetProperty(UILowerString("BackgroundColor"), val) && N(val) == "#102030");

        // hit testing: b at (15,25)-(65,75) in a's parent space; a's own children are tested in a's space
        a->SetPackDirty(false);
        UIWidget *hit = a->GetWidgetFromPoint(UIPoint(20, 30), false);
        CHECK(hit == b || hit == a);
        CHECK(b->HitTest(UIPoint(1, 1)));
        CHECK(!b->HitTest(UIPoint(500, 500)));

        // default attribute bits of a fresh widget (recovered from the constructor)
        UIPage *fresh = newPage("fresh");
        CHECK(fresh->IsVisible() && fresh->IsEnabled());
        CHECK_EQ(fresh->GetSize().x, 0);
        CHECK_EQ(fresh->GetOpacity(), 1.0f);

        // clone copies properties; duplicating copies children as well
        UIBaseObject *dup = a->DuplicateObject();
        CHECK(dup != nullptr && dup != a);
        CHECK_EQ(dup->GetChildCount(), a->GetChildCount());
        CHECK(a->Clone() != nullptr);
    }

    void testUnknown()
    {
        std::printf("UIUnknown\n");
        UIUnknown *u = new UIUnknown;
        CHECK_STR(u->GetTypeName(), "Unknown");
        u->SetTypeName("Button");
        CHECK_STR(u->GetTypeName(), "Button");
        CHECK(u->IsA(TUIWidget) && u->IsA(TUIUnknown) && !u->IsA(TUIPage));
        UIString v;
        CHECK(u->GetProperty(UILowerString("Type"), v) && N(v) == "Button");
        CHECK(u->SetProperty(UILowerString("Type"), W("Image")));
        CHECK_STR(u->GetTypeName(), "Image");
    }

    class MemoryLoader : public UILoader
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool LoadStringFromResource(const UINarrowString &name, UINarrowString &out)
        {
            std::map<std::string, std::string>::const_iterator it = files.find(name);
            if (it == files.end()) return false;
            out = it->second;
            return true;
        }
    };

    void testLoader()
    {
        std::printf("UILoader\n");
        std::string log;
        UIOutputStream::setSink([&log](const std::string &s) { log += s; });

        MemoryLoader loader;
        UILoader::UIObjectList tops;
        const bool ok = loader.LoadFromString("<Page Name=\"ns\"><Page Name=\"p\" Size=\"3,4\" Location=\"1,2\"><Page Name=\"q\"/></Page></Page>", tops);
        CHECK(ok);
        CHECK_EQ(tops.size(), static_cast<size_t>(1));
        UIBaseObject *ns = tops.front();
        CHECK_STR(ns->GetTypeName(), "Page");
        CHECK(ns->GetName() == "ns");
        UIBaseObject *p = ns->GetChild("p");
        CHECK(p != nullptr && p->IsA(TUIPage));
        CHECK(static_cast<UIPage *>(p)->GetSize() == UISize(3, 4));
        CHECK(static_cast<UIPage *>(p)->GetLocation() == UIPoint(1, 2));
        CHECK(p->GetChild("q") != nullptr);
        CHECK(log.empty());

        // unregistered tags become UIUnknown carrying the tag name, and take the attributes as properties
        tops.clear();
        MemoryLoader l2;
        CHECK(l2.LoadFromString("<Page Name=\"x\"><Frobnicator Name=\"f\" Mode=\"fast\"/></Page>", tops));
        UIBaseObject *f = tops.front()->GetChild("f");
        CHECK(f != nullptr);
        CHECK_STR(f->GetTypeName(), "Frobnicator");
        UIString mode;
        CHECK(f->GetProperty(UILowerString("Mode"), mode) && N(mode) == "fast");

        // includes: resolved through LoadStringFromResource, loaded once per loader, circular includes reported
        MemoryLoader l3;
        l3.files["ui/a.inc"] = "<Page Name=\"fromA\"/>";
        l3.files["ui/loop1.inc"] = "<include>ui/loop2.inc</include>";
        l3.files["ui/loop2.inc"] = "<include>ui/loop1.inc</include>";
        tops.clear();
        log.clear();
        CHECK(l3.LoadFromString("<include>ui/a.inc</include><include>ui/a.inc</include><Page Name=\"top\"/>", tops));
        CHECK_EQ(tops.size(), static_cast<size_t>(2));   // the second include of the same resource is skipped
        CHECK(log.find("UI_LOAD_TIME") != std::string::npos);
        tops.clear();
        log.clear();
        CHECK(!l3.LoadFromResource("ui/loop1.inc", tops));
        CHECK(log.find("Circular include") != std::string::npos);
        tops.clear();
        log.clear();
        MemoryLoader l4;
        CHECK(!l4.LoadFromResource("ui/absent.inc", tops));
        CHECK(log.find("Could not access resource ui/absent.inc") != std::string::npos);

        // structure errors are logged, never fatal
        MemoryLoader l5;
        tops.clear();
        log.clear();
        l5.LoadFromString("<Namespace Name=\"n\"><Page Name=\"w\"/></Page>", tops);
        CHECK(!log.empty());
        tops.clear();
        log.clear();
        MemoryLoader l6;
        l6.LoadFromString("<Page Name=\"unclosed\"><Page Name=\"inner\">", tops);
        CHECK(log.find("unclosed") != std::string::npos || log.find("inner") != std::string::npos);

        UIOutputStream::setSink(nullptr);
    }
}

namespace
{
    // UIManager::Update (clock part): ticks = _ftol(floor(elapsed_ms * 0.06f)) with the product rounded to single precision, the time base
    // moves on by _ftol(ticks * 16.666666f) only. Expected values worked out by hand from those constants (0.06f = 0.059999998658895f,
    // 16.666666f = 16.666666030884f = 8738133 * 2^-19):
    //   50 ms: 2.99999993 -> rounds to 3.0f -> 3 ticks; 3 * 16.666666f = 26214399 * 2^-19 is a tie at 50's spacing 2^-18 -> even -> 50.0f: base += 50
    //   16 ms: 0.96 -> 0 ticks;  17 ms: 1.02 -> 1 tick, base += _ftol(16.666666f) = 16, so 1 ms carries into the next frame
    void testManagerClock()
    {
        unsigned long now = 1000;
        UIManager::SetTimeSource([&now]() { return now; });
        UIManager &m = UIManager::gUIManager();
        UIClock &clock = UIClock::gUIClock();
        CHECK_EQ(static_cast<int>(m.Update()), 0);   // no root page: nothing happens
        UIPage *root = new UIPage;
        m.SetRootPage(root);                         // resets the time base to 1000
        const UITime t0 = clock.GetTime();
        now = 1050;
        CHECK_EQ(static_cast<int>(m.Update()), 3);   // base 1050
        CHECK_EQ(static_cast<int>(clock.GetTime() - t0), 3);
        now = 1066;                                  // 16 ms
        CHECK_EQ(static_cast<int>(m.Update()), 0);
        now = 1067;                                  // 17 ms -> 1 tick, base 1066
        CHECK_EQ(static_cast<int>(m.Update()), 1);
        now = 1083;                                  // 17 ms since 1066 (16 since the last call) -> 1 tick, base 1082
        CHECK_EQ(static_cast<int>(m.Update()), 1);
        now = 1098;                                  // 16 ms
        CHECK_EQ(static_cast<int>(m.Update()), 0);
        CHECK_EQ(static_cast<int>(clock.GetTime() - t0), 5);
        m.SetRootPage(nullptr);
        UIManager::SetTimeSource([]() { return 0ul; });
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testScriptEngineAbsentByDefault();
    // The original UILoaderSetup registers Runner as a UIPage-derived widget.
    UILoader runnerLoader;
    CHECK(runnerLoader.HasToken("Runner"));
    UIBaseObject *runner = runnerLoader.CreateObject("Runner");
    CHECK(runner != nullptr && runner->IsA(TUIRunner) && runner->IsA(TUIPage));
    if (runner) { runner->Attach(nullptr); runner->Detach(nullptr); }
    testStrings();
    testLowerString();
    testUtils();
    testPacking();
    testObjects();
    testUnknown();
    testLoader();
    testRunnerClock();
    testManagerClock();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
