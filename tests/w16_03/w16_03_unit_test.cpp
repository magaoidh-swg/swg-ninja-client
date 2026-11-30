// w16_03_unit_test -- behaviour of the widget classes with hand-derived values: UIEllipse geometry and alphas,
// UIProgressbar bar positions, UIBoundaryPolygon, the UIButton margin hot spot, UIVolumePage arrow keys, UIGrid, the template tooltip and the <Template> container of
// the loader.
#include "TestHarness.h"
#include "W1603Record.h"

#include "UIBoundaryPolygon.h"
#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIEllipse.h"
#include "UIGrid.h"
#include "UILoader.h"
#include "UIMenuSetup.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIProgressbar.h"
#include "UIProgressbarStyle.h"
#include "UITemplate.h"
#include "UITooltipStyle.h"
#include "UIUnknown.h"
#include "UIUtils.h"
#include "UIVolumePage.h"

#include <cctype>
#include <cmath>
#include <map>

using namespace W16;

namespace
{
    // the widgets and styles have protected destructors: they live on the heap under their reference count
    template <class T> struct Owned
    {
        T *p;
        Owned() : p(new T) { p->Attach(nullptr); }
        ~Owned() { p->Detach(nullptr); }
        T *operator->() const { return p; }
        T &operator*() const { return *p; }
    };

    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    bool nameIs(const UILowerString &n, const char *s) { return n == UILowerString(s); }
    bool hasName(const UIBaseObject::UIPropertyNameVector &names, const char *s)
    {
        for (size_t i = 0; i < names.size(); ++i)
            if (nameIs(names[i], s))
                return true;
        return false;
    }
    bool sameText(const UIString &v, const char *s)
    {
        std::string a = UIUnicode::wideToNarrow(v), b = s;
        for (size_t i = 0; i < a.size(); ++i)
            a[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(a[i])));
        for (size_t i = 0; i < b.size(); ++i)
            b[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(b[i])));
        return a == b;
    }
    std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    UIPage *loadPage(const std::string &doc)
    {
        MemoryLoader *loader = new MemoryLoader;
        UILoader::UIObjectList tops;
        const bool ok = loader->LoadFromString(doc, tops);
        CHECK(ok);
        if (!ok || tops.empty())
            return nullptr;
        UIPage *page = dynamic_cast<UIPage *>(tops.front());
        CHECK(page != nullptr);
        if (page)
            page->Link();
        return page;
    }

    size_t countPrefix(const RecLog &log, const char *prefix)
    {
        size_t n = 0;
        for (size_t i = 0; i < log.size(); ++i)
            if (log[i].text.compare(0, std::strlen(prefix), prefix) == 0)
                ++n;
        return n;
    }

    std::vector<size_t> indicesOf(const RecLog &log, const char *prefix)
    {
        std::vector<size_t> r;
        for (size_t i = 0; i < log.size(); ++i)
            if (log[i].text.compare(0, std::strlen(prefix), prefix) == 0)
                r.push_back(i);
        return r;
    }

    bool near(float a, float b, float tolerance = 2e-3f) { return std::fabs(a - b) <= tolerance; }

    RecLog render(UIPage &page)
    {
        Recorder rec(UISize(1024, 768));
        rec.SetName("TARGET");
        page.Render(rec);
        return rec.log;
    }

    // a BLT of `source` drawn with the canvas translated to (x, y)
    bool bltAt(const RecLog &log, const char *source, int x, int y)
    {
        const std::string want = std::string("BLT ") + source + " ";
        char t[40];
        std::snprintf(t, sizeof(t), " tr=%d,%d ", x, y);
        for (size_t i = 0; i < log.size(); ++i)
            if (log[i].text.compare(0, want.size(), want) == 0 && log[i].text.find(t) != std::string::npos)
                return true;
        return false;
    }

    const char *const kStyles =
        "<Namespace Name='styles'>\n"
        "<ImageStyle Name='tile' Source='tex:tile' SourceRect='0,0,8,6'/>\n"
        "<ImageStyle Name='capl' Source='tex:capl' SourceRect='0,0,6,12'/>\n"
        "<ImageStyle Name='capr' Source='tex:capr' SourceRect='0,0,7,12'/>\n"
        "<ImageStyle Name='barl' Source='tex:barl' SourceRect='0,0,3,12'/>\n"
        "<ImageStyle Name='barm' Source='tex:barm' SourceRect='0,0,4,12'/>\n"
        "<ImageStyle Name='barr' Source='tex:barr' SourceRect='0,0,5,12'/>\n"
        "<ImageStyle Name='logo' Source='tex:logo' SourceRect='0,0,64,32'/>\n"
        "</Namespace>\n";

    // ================================================================================================================================ ellipse
    void testEllipseBasics()
    {
        std::printf("[1] UIEllipse basics\n");
        Owned<UIEllipse> e;
        CHECK_STR(e->GetTypeName(), "Ellipse");
        CHECK(e->IsA(TUIEllipse) && e->IsA(TUIImage) && e->IsA(TUIWidget) && e->IsA(TUIObject) && !e->IsA(TUIPage) && !e->IsA(TUIProgressbar));
        CHECK(!e->CanSelect());
        UIMessage msg;
        CHECK(!e->WantsMessage(msg));
        CHECK(e->ProcessMessage(msg));
        CHECK(e->GetArcBegin() == 0.0f && e->GetArcEnd() == 1.0f && e->GetThickness() == 1.0f && e->GetOuterThickness() == 0.0f);
        CHECK(e->GetPercent() == 1.0f && e->GetLineSegments() == 0 && e->GetCircleSegments() == 48 && e->GetInnerRadiusOpacity() == 1.0f);
        UIString v;
        CHECK(e->GetProperty(UILowerString("CircleSegments"), v) && N(v) == "48");
        CHECK(e->GetProperty(UILowerString("ArcEnd"), v) && N(v) == "1.00");
        CHECK(e->SetProperty(UILowerString("ArcBegin"), W("0.25")));
        CHECK(e->GetArcBegin() == 0.25f);
        CHECK(!e->SetProperty(UILowerString("ArcBegin"), W("abc")));
        CHECK(e->GetArcBegin() == 0.25f);
        CHECK(e->SetProperty(UILowerString("InnerRadiusColor"), W("#102030")));
        CHECK(e->GetInnerRadiusColor() == UIColor(0x10, 0x20, 0x30, 255));
        CHECK(!e->SetProperty(UILowerString("InnerRadiusColor"), W("nope")));
        CHECK(e->GetProperty(UILowerString("ThicknessOuter"), v) && N(v) == "0.00");
        CHECK(e->SetProperty(UILowerString("LineSegments"), W("7")) && e->GetLineSegments() == 7);
        CHECK(!e->SetProperty(UILowerString("LineSegments"), W("x")) && e->GetLineSegments() == 7);
        CHECK(e->GetArcLength() == 0.75f);
        e->SetAllOpacity(0.5f);
        CHECK(e->GetOpacity() == 0.5f && e->GetInnerRadiusOpacity() == 0.5f);
        e->SetAllColors(UIColor(1, 2, 3, 255));
        CHECK(e->GetColor() == UIColor(1, 2, 3, 255) && e->GetInnerRadiusColor() == UIColor(1, 2, 3, 255));
        UIBaseObject::UIPropertyNameVector names;
        e->GetPropertyNames(names, false);
        // the list is sorted by name (the widget's own properties and the image's follow)
        CHECK(names.size() > 8 && hasName(names, "ArcBegin") && hasName(names, "ArcEnd") && hasName(names, "ThicknessOuter") && hasName(names, "CircleSegments") &&
              hasName(names, "LineSegments") && hasName(names, "InnerRadiusColor") && hasName(names, "InnerRadiusOpacity") && hasName(names, "Thickness") && hasName(names, "Style") &&
              hasName(names, "Opacity"));
        UIBaseObject *clone = e->Clone();
        CHECK(clone && std::strcmp(clone->GetTypeName(), "Ellipse") == 0);
        if (clone)
        {
            clone->Attach(nullptr);
            clone->Detach(nullptr);
        }
    }

    void testEllipseGeometry()
    {
        std::printf("[2] UIEllipse geometry\n");
        // a 100 x 100 ring, 10 pixels thick, four segments: the points lie on the axes
        UIPage *page = loadPage("<Page Name='root' Size='400,400' Location='0,0'>\n<Ellipse Name='e' Location='0,0' Size='100,100' Thickness='10' CircleSegments='4'/>\n</Page>\n");
        if (!page)
            return;
        RecLog log = render(*page);
        const std::vector<size_t> quads = indicesOf(log, "QUADC");
        CHECK_EQ(quads.size(), static_cast<size_t>(4));
        if (quads.size() == 4)
        {
            // quad 0: inner (theta 0) = (90, 50), outer (theta 0) = (100, 50), inner (pi/2) = (50, 90), outer (pi/2) = (50, 100)
            const std::vector<float> &f = log[quads[0]].f;
            const float want[8] = { 90, 50, 100, 50, 50, 90, 50, 100 };
            for (int i = 0; i < 8; ++i)
                CHECK(near(f[i], want[i]));
            // quad 3 closes the ring: inner (3 pi / 2) = (50, 10), outer = (50, 0), inner (2 pi) = (90, 50), outer = (100, 50)
            const std::vector<float> &g = log[quads[3]].f;
            const float want3[8] = { 50, 10, 50, 0, 90, 50, 100, 50 };
            for (int i = 0; i < 8; ++i)
                CHECK(near(g[i], want3[i]));
            // the texture coordinates are the null UVs (0,0) (1,0) (0,1) (1,1)
            const float uv[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
            for (int i = 0; i < 8; ++i)
                CHECK(f[8 + i] == uv[i]);
        }
        // the colours: white at full canvas opacity, inner and outer alpha 255 (ftol(1.0 * 255.5))
        CHECK(!quads.empty() && log[quads[0]].text.find(" ffffffff,ffffffff,ffffffff,ffffffff, ") != std::string::npos);

        // widget opacity 0.5: the outer alpha is ftol(0.5 * 255.5) = 127, the inner alpha cancels the widget opacity: ftol(0.5 * 1 * (1 / 0.5) * 255.5) = 255
        page = loadPage("<Page Name='root' Size='400,400' Location='0,0'>\n<Ellipse Name='e' Location='0,0' Size='100,100' Opacity='0.5' CircleSegments='4'/>\n</Page>\n");
        if (page)
        {
            log = render(*page);
            const std::vector<size_t> q = indicesOf(log, "QUADC");
            CHECK(!q.empty() && log[q[0]].text.find(" ffffffff,ffffff7f,ffffffff,ffffff7f, ") != std::string::npos);
        }

        // the inner colour and opacity: InnerRadiusColor replaces the colour of the inner vertices, InnerRadiusOpacity scales their alpha
        page = loadPage("<Page Name='root' Size='400,400' Location='0,0'>\n<Ellipse Name='e' Size='100,100' CircleSegments='4' InnerRadiusColor='#ff0000' InnerRadiusOpacity='0.5'/>\n</Page>\n");
        if (page)
        {
            log = render(*page);
            const std::vector<size_t> q = indicesOf(log, "QUADC");
            CHECK(!q.empty() && log[q[0]].text.find(" ff00007f,ffffffff,ff00007f,ffffffff, ") != std::string::npos);
        }

        // half of the circle: arc 0.25 .. 0.75 at percent 0.5 is one quarter turn (theta pi/2 .. pi) with one quad: inner (50,90) outer (50,100) inner (10,50) outer (0,50)
        page = loadPage("<Page Name='root' Size='400,400' Location='0,0'>\n<Ellipse Name='e' Size='100,100' Thickness='10' CircleSegments='4' ArcBegin='0.25' ArcEnd='0.75'/>\n</Page>\n");
        if (page)
        {
            UIEllipse *e = dynamic_cast<UIEllipse *>(page->GetChild("e"));
            CHECK(e != nullptr);
            if (e)
            {
                e->SetPercent(0.5f);
                log = render(*page);
                const std::vector<size_t> q = indicesOf(log, "QUADC");
                CHECK_EQ(q.size(), static_cast<size_t>(1));
                if (q.size() == 1)
                {
                    const float want[8] = { 50, 90, 50, 100, 10, 50, 0, 50 };
                    for (int i = 0; i < 8; ++i)
                        CHECK(near(log[q[0]].f[i], want[i]));
                }
                // a reversed arc (begin > end) with percent 1 draws the same half circle
                e->SetArcBegin(0.75f);
                e->SetArcEnd(0.25f);
                e->SetPercent(1.0f);
                log = render(*page);
                CHECK_EQ(indicesOf(log, "QUADC").size(), static_cast<size_t>(2));
            }
        }

        // line mode: CircleSegments 4 and LineSegments 2 give 8 border lines (two per quad) and 5 spokes
        page = loadPage("<Page Name='root' Size='400,400' Location='0,0'>\n<Ellipse Name='e' Size='100,100' Thickness='10' CircleSegments='4' LineSegments='2'/>\n</Page>\n");
        if (page)
        {
            log = render(*page);
            const std::vector<size_t> l = indicesOf(log, "LINESC");
            CHECK_EQ(countPrefix(log, "QUADC"), static_cast<size_t>(0));
            CHECK_EQ(l.size(), static_cast<size_t>(13));
            if (l.size() == 13)
            {
                // the first border line runs inner(theta 0) -> inner(pi/2): (90,50) -> (50,90); the colours are the outer pair (the widget colour)
                const std::vector<float> &f = log[l[0]].f;
                CHECK(near(f[0], 90) && near(f[1], 50) && near(f[2], 50) && near(f[3], 90));
                CHECK(log[l[0]].text.find("n=1 uv ffffffff,ffffffff, ") != std::string::npos);
                // the first spoke (after the 8 border lines): inner(0) -> outer(0) = (90,50) -> (100,50)
                const std::vector<float> &s = log[l[8]].f;
                CHECK(near(s[0], 90) && near(s[1], 50) && near(s[2], 100) && near(s[3], 50));
            }
        }
    }

    // ================================================================================================================================ progress bar
    std::string progressDoc(const std::string &barAttributes, const std::string &styleAttributes)
    {
        return std::string("<Page Name='root' Size='400,300' Location='0,0'>\n") + kStyles +
               "<Namespace Name='ps'><ProgressbarStyle Name='s' StartCap='/styles.capl' Background='/styles.tile' EndCap='/styles.capr' Bar.StartCap='/styles.barl' "
               "Bar.Background='/styles.barm' Bar.EndCap='/styles.barr' " + styleAttributes + "/></Namespace>\n"
               "<Progressbar Name='p' Location='0,0' Size='100,12' Style='/ps.s' " + barAttributes + "/>\n</Page>\n";
    }

    void testProgressbar()
    {
        std::printf("[3] UIProgressbar\n");
        {
            Owned<UIProgressbar> p;
            UIString v;
            CHECK_STR(p->GetTypeName(), "Progressbar");
            CHECK(p->IsA(TUIProgressbar) && p->IsA(TUIWidget) && !p->IsA(TUIEllipse));
            CHECK(p->GetProgress() == 0.0f && p->GetProgressbarStyle() == nullptr && p->GetStyle() == nullptr);
            CHECK(p->SetProperty(UILowerString("Progress"), W("1.5")) && p->GetProgress() == 1.0f);
            CHECK(p->SetProperty(UILowerString("Progress"), W("-3")) && p->GetProgress() == 0.0f);
            CHECK(p->SetProperty(UILowerString("Progress"), W("0.25")) && p->GetProgress() == 0.25f);
            CHECK(!p->SetProperty(UILowerString("Progress"), W("half")) && p->GetProgress() == 0.25f);
            CHECK(p->GetProperty(UILowerString("Progress"), v) && N(v) == "0.25");
            CHECK(p->SetProperty(UILowerString("Style"), UIString()));   // an empty value clears the style
            Owned<UIProgressbarStyle> s;
            CHECK_STR(s->GetTypeName(), "ProgressbarStyle");
            CHECK(s->IsA(TUIProgressbarStyle) && s->IsA(TUIWidgetStyle) && s->IsA(TUIStyle) && !s->IsA(TUIGridStyle));
            CHECK(s->GetStepSize() == 1 && s->GetLayout() == UIUtils::L_horizontal && !s->IsInverted());
            CHECK(s->SetProperty(UILowerString("StepSize"), W("4")) && s->GetStepSize() == 4);
            CHECK(s->SetProperty(UILowerString("Layout"), W("vertical")) && s->GetLayout() == UIUtils::L_vertical);
            CHECK(!s->SetProperty(UILowerString("Layout"), W("diagonal")));
            CHECK(s->SetProperty(UILowerString("Inverted"), W("true")) && s->IsInverted());
            CHECK(s->GetProperty(UILowerString("Layout"), v) && sameText(v, "vertical"));
            s->SetProperty(UILowerString("StartCap"), W("/nowhere.none"));   // an unresolvable image path leaves the image empty (the value is kept as a plain property)
            CHECK(s->GetImage(UIProgressbarStyle::StartCap) == nullptr);
            UIBaseObject::UIPropertyNameVector names;
            s->GetPropertyNames(names, false);
            CHECK(names.size() >= 9 && hasName(names, "StepSize") && hasName(names, "Layout") && hasName(names, "Inverted") && hasName(names, "Bar.StartCap") && hasName(names, "Bar.Background") &&
              hasName(names, "Bar.EndCap") && hasName(names, "StartCap") && hasName(names, "Background") && hasName(names, "EndCap"));
        }

        // horizontal, progress 0.5, step 1: range 100 - (6 + 7) = 87, bar 43 (ftol(87 * 0.5)); the track is 13 background tiles (offsets 0, 8, .. 96) and two caps,
        // the filled part 43 + 13 = 56 pixels: 14 tiles of 4 pixels and two caps
        UIPage *page = loadPage(progressDoc("Progress='0.5'", ""));
        if (page)
        {
            const RecLog log = render(*page);
            CHECK_EQ(countPrefix(log, "BLT tex:tile"), static_cast<size_t>(13));
            CHECK_EQ(countPrefix(log, "BLT tex:capl"), static_cast<size_t>(1));
            CHECK_EQ(countPrefix(log, "BLT tex:capr"), static_cast<size_t>(1));
            CHECK_EQ(countPrefix(log, "BLT tex:barm"), static_cast<size_t>(14));
            CHECK_EQ(countPrefix(log, "BLT tex:barl"), static_cast<size_t>(1));
            CHECK_EQ(countPrefix(log, "BLT tex:barr"), static_cast<size_t>(1));
            CHECK(bltAt(log, "tex:capr", 93, 0));   // the track's end cap: width 100 - 7
            CHECK(bltAt(log, "tex:barr", 51, 0));   // the filled part's end cap: 56 - 5
        }
        // step size 10: 43 is rounded up to 50, the filled part is 63 pixels wide
        page = loadPage(progressDoc("Progress='0.5'", "StepSize='10'"));
        if (page)
        {
            const RecLog log = render(*page);
            CHECK(bltAt(log, "tex:barr", 58, 0));   // 63 - 5
        }
        // progress 1 fills the whole bar
        page = loadPage(progressDoc("Progress='1'", ""));
        if (page)
        {
            const RecLog log = render(*page);
            CHECK(bltAt(log, "tex:barr", 95, 0));   // the filled part is the whole bar: 100 - 5
            CHECK(bltAt(log, "tex:capr", 93, 0));
        }
        // an inverted horizontal bar draws nothing
        page = loadPage(progressDoc("Progress='0.5'", "Inverted='true'"));
        if (page)
            CHECK_EQ(countPrefix(render(*page), "BLT"), static_cast<size_t>(0));
        // no style: nothing at all
        page = loadPage(std::string("<Page Name='root' Size='400,300'>\n<Progressbar Name='p' Size='100,12' Progress='0.5'/>\n</Page>\n"));
        if (page)
            CHECK_EQ(countPrefix(render(*page), "BLT"), static_cast<size_t>(0));
        // vertical: the arithmetic runs over the height (60): range 60 - 24 = 36, progress 0.5 -> 18, the filled part is 42 pixels high
        const std::string doc = std::string("<Page Name='root' Size='400,300' Location='0,0'>\n") + kStyles +
                                "<Namespace Name='ps'><ProgressbarStyle Name='s' StartCap='/styles.capl' Background='/styles.tile' EndCap='/styles.capr' Bar.StartCap='/styles.barl' "
                                "Bar.Background='/styles.barm' Bar.EndCap='/styles.barr' Layout='vertical'/></Namespace>\n"
                                "<Progressbar Name='p' Location='0,0' Size='12,60' Style='/ps.s' Progress='0.5'/>\n</Page>\n";
        page = loadPage(doc);
        if (page)
        {
            const RecLog log = render(*page);
            CHECK_EQ(countPrefix(log, "BLT tex:capl"), static_cast<size_t>(1));
            CHECK_EQ(countPrefix(log, "BLT tex:capr"), static_cast<size_t>(1));
            CHECK_EQ(countPrefix(log, "BLT tex:barl"), static_cast<size_t>(1));
            CHECK_EQ(countPrefix(log, "BLT tex:barr"), static_cast<size_t>(1));
            // the track is drawn from the far end: tiles of 6 pixels cover 60: ten of them
            CHECK_EQ(countPrefix(log, "BLT tex:tile"), static_cast<size_t>(10));
        }
    }

    // ================================================================================================================================ boundaries
    void testPolygon()
    {
        std::printf("[4] UIBoundaryPolygon\n");
        UIBoundaryPolygon poly("UIButton::Boundary");
        CHECK(poly.getName() == "UIButton::Boundary" && poly.getLowerName() == "uibutton::boundary");
        CHECK(poly.hitTest(UIPoint(500, 500)));   // fewer than three points: everything hits
        poly.makeMarginBoundary(UISize(100, 50), UIRect(4, 3, 5, 6));
        CHECK_EQ(poly.getPoints().size(), static_cast<size_t>(4));
        // (4,3) (4,44) (95,44) (95,3): the bottom and right points are packed from the far edge
        const UIBoundaryPolygon::PointVector &pts = poly.getPoints();
        CHECK(pts[0].pt == UIPoint(4, 3) && pts[1].pt == UIPoint(4, 44) && pts[2].pt == UIPoint(95, 44) && pts[3].pt == UIPoint(95, 3));
        CHECK(pts[0].pack[0].type == UIBoundaryPolygon::PT_fn && pts[0].pack[1].type == UIBoundaryPolygon::PT_fn);
        CHECK(pts[1].pack[0].type == UIBoundaryPolygon::PT_fn && pts[1].pack[1].type == UIBoundaryPolygon::PT_ff);
        CHECK(pts[2].pack[0].type == UIBoundaryPolygon::PT_ff && pts[2].pack[1].type == UIBoundaryPolygon::PT_ff);
        CHECK(pts[3].pack[0].type == UIBoundaryPolygon::PT_ff && pts[3].pack[1].type == UIBoundaryPolygon::PT_fn);
        CHECK(poly.hitTest(UIPoint(50, 20)));
        CHECK(poly.hitTest(UIPoint(4, 20)) && !poly.hitTest(UIPoint(3, 20)));       // the left edge belongs to the polygon
        CHECK(poly.hitTest(UIPoint(94, 20)) && !poly.hitTest(UIPoint(95, 20)));     // the right edge does not
        CHECK(poly.hitTest(UIPoint(50, 3)) && !poly.hitTest(UIPoint(50, 2)));       // the top edge does
        CHECK(poly.hitTest(UIPoint(50, 43)) && !poly.hitTest(UIPoint(50, 44)));     // the bottom edge does not
        // the widget grows to 200 x 80: the far points follow
        poly.onSizeChange(UISize(100, 50), UISize(200, 80));
        CHECK(pts[1].pt == UIPoint(4, 74) && pts[2].pt == UIPoint(195, 74) && pts[3].pt == UIPoint(195, 3) && pts[0].pt == UIPoint(4, 3));
        CHECK(poly.hitTest(UIPoint(150, 60)) && !poly.hitTest(UIPoint(150, 75)) && !poly.hitTest(UIPoint(196, 20)));
    }

    void testButtonHotSpot()
    {
        std::printf("[5] UIButton margin hot spot\n");
        UIPage *page = loadPage("<Page Name='root' Size='400,300'>\n<Namespace Name='st'><ButtonStyle Name='hot' MarginHotSpot='4,3,5,6'/><ButtonStyle Name='plain'/></Namespace>\n"
                                "<Button Name='b' Location='10,10' Size='80,40' Style='/st.hot'/>\n</Page>\n");
        if (!page)
            return;
        UIButton *b = dynamic_cast<UIButton *>(page->GetChild("b"));
        CHECK(b != nullptr);
        if (!b)
            return;
        CHECK(b->findBoundary("UIButton::Boundary") != nullptr);
        CHECK(b->HitTest(UIPoint(40, 20)) && !b->HitTest(UIPoint(2, 20)) && !b->HitTest(UIPoint(75, 20)) && b->HitTest(UIPoint(74, 20)));
        CHECK(!b->HitTest(UIPoint(40, 34)) && b->HitTest(UIPoint(40, 33)) && !b->HitTest(UIPoint(40, 2)));
        // widgets answer GetWidgetFromPoint through the same test
        CHECK(b->GetWidgetFromPoint(UIPoint(40, 20), false) == b && b->GetWidgetFromPoint(UIPoint(2, 20), false) == nullptr);
        b->SetSize(UISize(100, 50));
        CHECK(b->HitTest(UIPoint(94, 20)) && !b->HitTest(UIPoint(95, 20)) && b->HitTest(UIPoint(40, 43)) && !b->HitTest(UIPoint(40, 44)));
        // a style without margin removes the boundary again; no style at all as well
        UIBaseObject *plain = page->GetObjectFromPath("/st.plain");
        CHECK(plain != nullptr && plain->IsA(TUIButtonStyle));
        b->SetStyle(static_cast<UIButtonStyle *>(plain));
        CHECK(b->findBoundary("UIButton::Boundary") == nullptr);
        CHECK(b->HitTest(UIPoint(2, 20)));
        b->SetStyle(static_cast<UIButtonStyle *>(page->GetObjectFromPath("/st.hot")));
        CHECK(b->findBoundary("UIButton::Boundary") != nullptr && !b->HitTest(UIPoint(2, 20)));
        b->SetStyle(nullptr);
        CHECK(b->findBoundary("UIButton::Boundary") == nullptr && b->HitTest(UIPoint(2, 20)));
    }

    // ================================================================================================================================ volume page
    bool sendKey(UIVolumePage &page, unsigned short key, bool control = false, bool shift = false, UIMessage::MessageType type = UIMessage::KeyDown)
    {
        UIMessage m;
        m.Type = type;
        m.Keystroke = key;
        m.Modifiers.LeftControl = control;
        m.Modifiers.LeftShift = shift;
        return page.ProcessMessage(m);
    }

    void testVolumePage()
    {
        std::printf("[6] UIVolumePage arrow keys\n");
        std::string doc = "<Page Name='root' Size='400,300'>\n<VolumePage Name='v' Location='0,0' Size='100,60' CellSize='20,20' CellPadding='0,0'>\n";
        for (int i = 0; i < 10; ++i)
            doc += "<Page Name='c" + std::to_string(i) + "' Size='20,20'/>\n";
        doc += "</VolumePage>\n</Page>\n";
        UIPage *root = loadPage(doc);
        if (!root)
            return;
        UIVolumePage *v = dynamic_cast<UIVolumePage *>(root->GetChild("v"));
        CHECK(v != nullptr);
        if (!v)
            return;
        v->Pack();
        const int columns = v->GetCellCount().x;
        CHECK(columns >= 2 && v->GetCellCount().y >= 2);
        CHECK_EQ(v->GetLastSelectedIndex(), -1);
        // with nothing selected any key selects the first cell
        sendKey(*v, UIMessage::RightArrow);
        CHECK_EQ(v->GetLastSelectedIndex(), 0);
        sendKey(*v, UIMessage::RightArrow);
        CHECK_EQ(v->GetLastSelectedIndex(), 1);
        sendKey(*v, UIMessage::LeftArrow);
        sendKey(*v, UIMessage::LeftArrow);                      // clamped at the first cell
        CHECK_EQ(v->GetLastSelectedIndex(), 0);
        sendKey(*v, UIMessage::UpArrow);                         // on the first row: stays
        CHECK_EQ(v->GetLastSelectedIndex(), 0);
        sendKey(*v, UIMessage::DownArrow, false, false, UIMessage::KeyRepeat);
        CHECK_EQ(v->GetLastSelectedIndex(), columns);
        sendKey(*v, UIMessage::UpArrow);
        CHECK_EQ(v->GetLastSelectedIndex(), 0);
        for (int i = 0; i < 20; ++i)
            sendKey(*v, UIMessage::RightArrow);
        CHECK_EQ(v->GetLastSelectedIndex(), 9);                  // index 10 is no cell: the selection stays on the last one
        // only the selected cell is activated
        UIWidget *last = v->FindCell(9);
        CHECK(last && last->IsActivated() && !v->FindCell(8)->IsActivated() && v->GetLastSelectedChild() == last);
        // a key that is no arrow is refused while a cell is selected
        CHECK(!sendKey(*v, 'a'));
        // control toggles the cell the arrow reaches without losing the others; shift adds
        sendKey(*v, UIMessage::LeftArrow, true);
        CHECK(v->FindCell(8)->IsActivated() && v->FindCell(9)->IsActivated() && v->FindCell(8) == v->GetLastSelectedChild());
        sendKey(*v, UIMessage::LeftArrow, false, true);
        CHECK(v->FindCell(7)->IsActivated() && v->FindCell(8)->IsActivated() && v->FindCell(9)->IsActivated());
        // a mouse press selects the cell under the pointer alone
        UIMessage press;
        press.Type = UIMessage::LeftMouseDown;
        press.MouseCoords = UIPoint(25, 5);   // the second cell of the first row
        v->ProcessMessage(press);
        CHECK_EQ(v->GetLastSelectedIndex(), 1);
        CHECK(v->FindCell(1)->IsActivated() && !v->FindCell(7)->IsActivated() && !v->FindCell(9)->IsActivated());
        // dragging over the cells with the button held selects the cell under the pointer; a release ends it
        UIMessage move;
        move.Type = UIMessage::MouseMove;
        move.MouseCoords = UIPoint(45, 5);
        CHECK(v->ProcessMessage(move));
        CHECK_EQ(v->GetLastSelectedIndex(), 2);
        UIMessage up;
        up.Type = UIMessage::LeftMouseUp;
        v->ProcessMessage(up);
        move.MouseCoords = UIPoint(5, 5);
        v->ProcessMessage(move);
        CHECK_EQ(v->GetLastSelectedIndex(), 2);
    }

    // ================================================================================================================================ template container, grid, tooltip
    void testTemplateContainer()
    {
        std::printf("[7] the <Template> container of the loader\n");
        UIPage *page = loadPage("<Page Name='root' Size='400,300'>\n<Namespace Name='t'><Template Name='tpl' Size='10,12'>\n<Page Name='a$X$'><Image Name='b'/></Page>\n<Text Name='c'>hello</Text>\n</Template></Namespace>\n"
                                "<Page Name='after' Size='5,5'/>\n</Page>\n");
        if (!page)
            return;
        UIBaseObject *ns = page->GetChild("t");
        CHECK(ns != nullptr);
        UITemplate *tpl = ns ? dynamic_cast<UITemplate *>(ns->GetChild("tpl")) : nullptr;
        CHECK(tpl != nullptr);
        if (tpl)
        {
            UITemplate::UILoaderTokenList tokens;
            tpl->GetTokens(tokens);
            CHECK_EQ(tokens.size(), static_cast<size_t>(6));   // <Page>, <Image/>, </Page>, <Text>, hello, </Text>: the raw tokens in order
            CHECK(tpl->GetSize() == UISize(10, 12));
            CHECK(ns->GetChild("a$X$") == nullptr);           // nothing of the template body was loaded
        }
        CHECK(page->GetChild("after") != nullptr);            // the end tag closed the container: later tags load normally
    }

    void testGridAndTooltip()
    {
        std::printf("[8] UIGrid and the template tooltip\n");
        {
            Owned<UIGrid> grid;
            UIString v;
            CHECK_STR(grid->GetTypeName(), "Grid");
            CHECK(grid->IsA(TUIGrid) && grid->IsA(TUIWidget) && !grid->IsA(TUIListbox));
            CHECK(grid->GetCellCount() == UISize(0, 0) && grid->GetCellSize() == UISize(0, 0) && grid->GetCellSelectedState() == nullptr);
            CHECK(grid->SetProperty(UILowerString("CellCount"), W("3,2")));
            CHECK(grid->GetCellCount() == UISize(3, 2) && grid->GetCellSelectedState() != nullptr);
            bool allClear = true;
            for (int i = 0; i < 6; ++i)
                allClear = allClear && !grid->GetCellSelectedState()[i];
            CHECK(allClear);
            CHECK(grid->SetProperty(UILowerString("CellSize"), W("10,12")) && grid->GetCellSize() == UISize(10, 12));
            CHECK(!grid->SetProperty(UILowerString("CellSize"), W("wide")));
            CHECK(grid->GetProperty(UILowerString("CellCount"), v) && N(v) == "3,2");
            CHECK(grid->SetProperty(UILowerString("SelectedItem.Anything"), W("x")));    // no selected record: accepted and ignored
            CHECK(grid->GetProperty(UILowerString("SelectedItem.Anything"), v));
            CHECK(grid->SetProperty(UILowerString("Sel.x"), W("x")));                     // any prefix of "SelectedItem" counts (memcmp of the registered text)
            grid->SetProperty(UILowerString("DataSource"), W("/nowhere.none"));          // unresolvable paths attach nothing
            grid->SetProperty(UILowerString("Style"), W("/nowhere.none"));
            CHECK(grid->GetDataSource() == nullptr && grid->GetGridStyle() == nullptr);
            CHECK(grid->SetProperty(UILowerString("DataSource"), UIString()) && grid->GetDataSource() == nullptr);
        }

        const std::string tpl = "<Template Name='cell' Size='16,12'><Image Name='face$Id$' Location='1,1' Size='14,10' Style='/styles.logo'/></Template>\n";
        UIPage *page = loadPage(std::string("<Page Name='root' Size='400,300'>\n") + kStyles + "<Namespace Name='g'>\n" + tpl +
                                "<GridStyle Name='gs' Normal.Background='/styles.tile'/>\n"
                                "<DataSource Name='ds'><Data Name='d0' Id='0' L='1,1' E='2,1' T='/g.cell'/><Data Name='d1' Id='1' L='0,0' E='1,1' T='/g.cell'/><Data Name='d2' Id='2' E='1,1' T='/g.cell'/></DataSource>\n"
                                "<TooltipStyle Name='tt' Template='/g.cell' DataSource='/g.ds' GridStyle='/g.gs'/>\n</Namespace>\n"
                                "<Grid Name='grid' Location='20,30' Size='80,60' CellCount='5,4' CellSize='16,12' DataSource='/g.ds' Style='/g.gs'/>\n</Page>\n");
        if (!page)
            return;
        UIGrid *g = dynamic_cast<UIGrid *>(page->GetChild("grid"));
        CHECK(g != nullptr);
        if (!g)
            return;
        CHECK(g->GetDataSource() != nullptr && g->GetGridStyle() != nullptr);
        const RecLog log = render(*page);
        // the grid style draws its cells; the two records that have a location draw their face (d2 has none: reported and skipped)
        CHECK(countPrefix(log, "BLT tex:tile") > 0);
        CHECK_EQ(countPrefix(log, "BLT tex:logo"), static_cast<size_t>(2));
        CHECK_EQ(g->GetAttachedTemplates().size(), static_cast<size_t>(1));
        // d1 sits in the first cell: its face widget covers (1,1)..(15,11) of the cell
        UIWidget *w = g->GetWidgetFromPoint(UIPoint(8, 6), false);
        CHECK(w != nullptr && w->GetName() == "face1");
        w = g->GetWidgetFromPoint(UIPoint(16 + 8, 12 + 6), false);   // the first record starts at cell (1,1)
        CHECK(w != nullptr && w->GetName() == "face0");

        // the template tooltip draws the instance of record `item` in the template's size
        UIBaseObject *ns = page->GetChild("g");
        UITooltipStyle *tt = ns ? dynamic_cast<UITooltipStyle *>(ns->GetChild("tt")) : nullptr;
        CHECK(tt != nullptr);
        if (tt)
        {
            CHECK(tt->Measure() == UISize(16, 12));
            Recorder rec(UISize(256, 256));
            rec.SetName("TARGET");
            tt->SetItemInDataSource(0);
            tt->Render(rec, 0);
            CHECK_EQ(countPrefix(rec.log, "BLT tex:logo"), static_cast<size_t>(1));
            CHECK(countPrefix(rec.log, "BLT tex:tile") >= 1);       // the grid style frames the template: one cell of its size
            tt->SetItemInDataSource(2);
            Recorder rec2(UISize(256, 256));
            tt->Render(rec2, 0);
            CHECK_EQ(countPrefix(rec2.log, "BLT tex:logo"), static_cast<size_t>(1));
            tt->SetItemInDataSource(3);                              // past the last record
            Recorder rec3(UISize(256, 256));
            tt->Render(rec3, 0);
            CHECK_EQ(countPrefix(rec3.log, "BLT tex:logo"), static_cast<size_t>(0));
            tt->SetItemInDataSource(-1);
            Recorder rec4(UISize(256, 256));
            tt->Render(rec4, 0);
            CHECK_EQ(countPrefix(rec4.log, "BLT tex:logo"), static_cast<size_t>(0));
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static ReconFactory factory;
    UIManager::gUIManager().AddCanvasFactory(&factory);
    UIMenuSetup::installDependencyStandIns();
    UIMenuSetup::install();
    UIVolumePage::registerLoader();

    testEllipseBasics();
    testEllipseGeometry();
    testProgressbar();
    testPolygon();
    testButtonHotSpot();
    testVolumePage();
    testTemplateContainer();
    testGridAndTooltip();

    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
