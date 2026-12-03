// ui_scale_unit_test.cpp -- [ClientImprovements] uiScale (src/client/userInterface/UiScale.h; docs/improvements.md "Interface scale").
//
//   * the exe's reader ClientImprovements::getUiScale: default 100, enabled=0 (not read), 0 / negative / a word (100), the clamps to 50 .. 200, strtol base 0; and the
//     setup page's VisualQuality reading of the same text gives the same percent for every case (the page writes what the client reads)
//   * UiScale::effectivePercent: the interface's screen stays at 800 x 600 or more above 100 %; below 100 % and at 100 % the request as it is
//   * UiScale::interfaceLength and the conversions: identity at 100 %; the pixel under a pixel's centre; round trips over a whole window width
//   * apply: the applied percent, the factor, the log line
//   * the vertex writer's conversion (CuiLayerRenderer::writeVertex multiplies by UiScale::toPixels(float)): the corners of a full-screen interface quad land on the
//     window's corners
//   * the mouse through the real CuiIoWin: a cursor warp in window pixels reaches the UI in interface pixels (the UI's mouse location, the widget under it), the
//     io window's own test seam gets interface pixels, the root page's centre warps the cursor to the window's centre, and the pointer put back into the dead
//     zone is clamped in window pixels; at 100 % the v1.0 positions
#include "TestHarness.h"

#include "ClientImprovements.h"
#include "ConfigFile.h"
#include "CuiIoWin.h"
#include "UIManager.h"
#include "UIPage.h"
#include "PerThreadData.h"
#include "UiScale.h"

#ifdef UI_SCALE_TEST_HAS_SETUP
#include "VisualQuality.h"
#endif

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    ConfigFile configFrom(const std::string &text)
    {
        ConfigFile config;
        config.loadString(text, ".", "<ui_scale_unit_test>");
        return config;
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testReader()
    {
        std::printf("-- the reader (ClientImprovements::getUiScale) and the setup page's reading\n");
        CHECK_EQ(ClientImprovements::getUiScale(configFrom("")), 100);
        CHECK_EQ(ClientImprovements::getUiScale(configFrom("[ClientImprovements]\nenabled=0\nuiScale=150\n")), 100);   // enabled=0: not read

        struct Case
        {
            const char *text;
            int expected;
        };
        const Case cases[] = {
            { "100", 100 }, { "125", 125 }, { "150", 150 }, { "75", 75 }, { "50", 50 }, { "200", 200 }, { "110", 110 },
            { "0", 100 }, { "-20", 100 }, { "abc", 100 }, { "", 100 }, { "49", 50 }, { "1", 50 }, { "201", 200 }, { "1000", 200 },
            { "0x96", 150 }, { "0175", 125 },   // strtol base 0, as ConfigFile::getKeyInt: hexadecimal, and octal 0175 = 125
            { " 150 ", 150 }, { "\"150\"", 150 },
        };
        for (const Case &c : cases)
        {
            const std::string text = std::string("[ClientImprovements]\nuiScale=") + c.text + "\n";
            const int got = ClientImprovements::getUiScale(configFrom(text));
            if (got != c.expected)
                std::printf("  uiScale=%s: %d, expected %d\n", c.text, got, c.expected);
            CHECK_EQ(got, c.expected);
#ifdef UI_SCALE_TEST_HAS_SETUP
            // the setup page reads the file like the client and stores what normalize gives; it writes that number back
            std::wstring wide;
            for (const char *p = c.text; *p; ++p)
                wide.push_back(static_cast<wchar_t>(*p));
            const int page = VisualQuality::fromFileValue(VisualQuality::K_uiScale, wide);
            if (page != got)
                std::printf("  uiScale=%s: the setup page reads %d, the client %d\n", c.text, page, got);
            CHECK_EQ(page, got);
            const std::wstring written = VisualQuality::toFileValue(VisualQuality::K_uiScale, page);
            char narrow[32] = {};
            for (size_t i = 0; i < written.size() && i + 1 < sizeof(narrow); ++i)
                narrow[i] = static_cast<char>(written[i]);
            CHECK_EQ(ClientImprovements::getUiScale(configFrom(std::string("[ClientImprovements]\nuiScale=") + narrow + "\n")), got);
#endif
        }
#ifdef UI_SCALE_TEST_HAS_SETUP
        // every value the page offers is one the client applies as it is
        for (const VisualQuality::Choice &choice : VisualQuality::choices(VisualQuality::K_uiScale, 100))
            CHECK_EQ(ClientImprovements::getUiScale(configFrom("[ClientImprovements]\nuiScale=" + std::to_string(choice.value) + "\n")), choice.value);
        CHECK_EQ(VisualQuality::defaultValue(VisualQuality::K_uiScale), ClientImprovements::cms_defaultUiScale);
#endif
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testEffectivePercent()
    {
        std::printf("-- the applied percent and the interface's screen\n");
        CHECK_EQ(UiScale::effectivePercent(100, 1920, 1080), 100);
        CHECK_EQ(UiScale::effectivePercent(150, 1920, 1080), 150);      // 1280 x 720
        CHECK_EQ(UiScale::effectivePercent(175, 1920, 1080), 175);      // 1097 x 617
        CHECK_EQ(UiScale::effectivePercent(200, 1920, 1080), 180);      // 1080 / 1.8 = 600; 181 % would give 597 lines
        CHECK_EQ(UiScale::effectivePercent(200, 2560, 1440), 200);      // 1280 x 720
        CHECK_EQ(UiScale::effectivePercent(200, 3840, 2160), 200);
        CHECK_EQ(UiScale::effectivePercent(150, 1024, 768), 128);       // 768 / 1.28 = 600
        CHECK_EQ(UiScale::effectivePercent(125, 800, 600), 100);        // the original's smallest screen: no room above 100 %
        CHECK_EQ(UiScale::effectivePercent(150, 640, 480), 100);        // smaller than 800 x 600 already: never below 100 % for a larger request
        CHECK_EQ(UiScale::effectivePercent(75, 800, 600), 75);          // smaller: as requested (the screen grows)
        CHECK_EQ(UiScale::effectivePercent(50, 1280, 720), 50);
        CHECK_EQ(UiScale::effectivePercent(150, 0, 0), 150);            // no size known
        for (int requested = 101; requested <= 200; ++requested)
            for (int w = 800; w <= 3840; w += 160)
            {
                const int h = w * 9 / 16 < 600 ? 600 : w * 9 / 16;
                const int p = UiScale::effectivePercent(requested, w, h);
                CHECK(p >= 100 && p <= requested);
                if (p > 100)
                    CHECK(UiScale::interfaceLength(w, p) >= 800 && UiScale::interfaceLength(h, p) >= 600);
                if (p < requested)   // the largest percent that keeps the floor
                    CHECK(UiScale::interfaceLength(w, p + 1) < 800 || UiScale::interfaceLength(h, p + 1) < 600);
            }

        CHECK_EQ(UiScale::interfaceLength(1920, 100), 1920);
        CHECK_EQ(UiScale::interfaceLength(1920, 150), 1280);
        CHECK_EQ(UiScale::interfaceLength(1080, 150), 720);
        CHECK_EQ(UiScale::interfaceLength(1920, 125), 1536);
        CHECK_EQ(UiScale::interfaceLength(1080, 125), 864);
        CHECK_EQ(UiScale::interfaceLength(1920, 110), 1745);            // 1745.45
        CHECK_EQ(UiScale::interfaceLength(1080, 175), 617);             // 617.14
        CHECK_EQ(UiScale::interfaceLength(1920, 75), 2560);
        CHECK_EQ(UiScale::interfaceLength(1, 200), 1);                  // never 0
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testConversions()
    {
        std::printf("-- the conversions and apply\n");
        UiScale::reset();
        CHECK(!UiScale::isActive());
        CHECK_EQ(UiScale::getAppliedPercent(), 100);
        CHECK(UiScale::getFactor() == 1.0f);
        for (int v = -5; v < 2000; ++v)
        {
            CHECK_EQ(UiScale::toPixels(v), v);
            CHECK_EQ(UiScale::toInterface(v), v);
        }
        CHECK(UiScale::toPixels(123.25f) == 123.25f && UiScale::toInterface(123.25f) == 123.25f);
        CHECK(UiScale::describe().empty());
        CHECK_EQ(UiScale::apply(1920, 1080), 100);                     // the default: no line, nothing active
        CHECK(UiScale::describe().empty() && !UiScale::isActive());

        UiScale::setRequestedPercent(150);
        CHECK_EQ(UiScale::getRequestedPercent(), 150);
        CHECK_EQ(UiScale::apply(1920, 1080), 150);
        CHECK(UiScale::isActive() && UiScale::getFactor() == 1.5f);
        CHECK_STR(UiScale::describe().c_str(), "150 % for the 1920x1080 render target: the interface's screen is 1280x720");
        CHECK_EQ(UiScale::toInterface(0), 0);
        CHECK_EQ(UiScale::toInterface(1), 1);                          // the centre 1.5 / 1.5 = 1.0
        CHECK_EQ(UiScale::toInterface(959), 639);                      // 959.5 / 1.5 = 639.67
        CHECK_EQ(UiScale::toInterface(960), 640);
        CHECK_EQ(UiScale::toInterface(1919), 1279);                    // the last window pixel is the last interface pixel
        CHECK_EQ(UiScale::toInterface(-1), -1);                        // outside the window stays outside
        CHECK_EQ(UiScale::toPixels(640), 960);                         // 640.5 * 1.5 = 960.75
        CHECK_EQ(UiScale::toPixels(1279), 1919);
        // a window pixel's interface pixel contains it: every interface pixel maps back to itself through its window pixel (s >= 1), and every window pixel
        // maps to an interface pixel whose span covers it
        for (int i = 0; i < 1280; ++i)
            CHECK_EQ(UiScale::toInterface(UiScale::toPixels(i)), i);
        for (int p = 0; p < 1920; ++p)
        {
            const int i = UiScale::toInterface(p);
            CHECK(i >= 0 && i < 1280);
            CHECK(static_cast<double>(i) * 1.5 <= p + 0.5 && p + 0.5 < static_cast<double>(i + 1) * 1.5);
        }
        CHECK(UiScale::toInterface(UiScale::toPixels(1279.0f)) == 1279.0f);

        // the vertex writer (CuiLayerRenderer::writeVertex): a quad covering the interface's screen covers the window
        CHECK(UiScale::toPixels(0.0f) == 0.0f && UiScale::toPixels(1280.0f) == 1920.0f && UiScale::toPixels(720.0f) == 1080.0f);

        UiScale::setRequestedPercent(75);
        CHECK_EQ(UiScale::apply(1280, 720), 75);
        CHECK_STR(UiScale::describe().c_str(), "75 % for the 1280x720 render target: the interface's screen is 1707x960");
        for (int p = 0; p < 1280; ++p)                                  // s < 1: every window pixel maps back to itself
            CHECK_EQ(UiScale::toPixels(UiScale::toInterface(p)), p);

        UiScale::setRequestedPercent(200);
        CHECK_EQ(UiScale::apply(1920, 1080), 180);
        CHECK_STR(UiScale::describe().c_str(),
                  "200 % requested, 180 % applied for the 1920x1080 render target (the interface's screen stays at 800x600 or more): 1067x600");
        UiScale::setRequestedPercent(0);                                // not a percent: 100
        CHECK_EQ(UiScale::getRequestedPercent(), 100);
        UiScale::reset();
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // the real CuiIoWin, its services seams (no input map, no graphics): the cursor in window pixels, the UI in interface pixels
    struct MouseRun
    {
        UIPoint uiLocation;          // UIManager::GetMouseLocation after the warp
        bool cornerUnderMouse = false;
        UIPoint startCursor;         // where the constructor's warp to the root page's centre put the cursor
        UIPoint seamMove;            // what the uiSendMouseMove seam got
        UIPoint clamped;             // the cursor after the pointer was put back into the dead zone
        UIRect deadZone;
    };

    MouseRun runMouse(int percent)
    {
        UiScale::reset();
        UiScale::setRequestedPercent(percent);
        const int applied = UiScale::apply(1920, 1080);
        const UISize root(UiScale::interfaceLength(1920, applied), UiScale::interfaceLength(1080, applied));

        UIPage *page = new UIPage;
        page->SetSize(root);
        page->SetVisible(true);
        UIPage *corner = new UIPage;                                   // the interface's bottom right corner, 100 x 100 interface pixels
        corner->SetLocation(root.x - 100, root.y - 100);
        corner->SetSize(UISize(100, 100));
        corner->SetVisible(true);
        page->AddChild(corner);
        UIManager::gUIManager().SetRootPage(page);

        MouseRun run;
        UIPoint cursor(0, 0);
        bool seam = false;
        CuiIoWin::Services &s = CuiIoWin::services();
        s = CuiIoWin::Services();
        s.getRenderTargetSize = []() { return UISize(1920, 1080); };
        s.getUiRootSize = [root]() { return root; };
        s.mouseCursorSetPosition = [&cursor](int x, int y) { cursor = UIPoint(x, y); };
        s.mouseCursorGetPosition = [&cursor]() { return cursor; };
        s.isGameSceneActive = []() { return true; };
        s.isHudSceneTypeSpace = []() { return false; };
        s.getUseModelessInterface = []() { return true; };
        s.getMouseModeDefault = []() { return false; };
        s.isScreenCenterFixed = []() { return false; };

        CuiIoWin::setConfiguredDeadZone(101);                          // a 102 pixel dead zone (cui_core_unit_test: the odd size rounded up)
        CuiIoWin *w = new CuiIoWin;                                    // warps to the root page's centre
        run.startCursor = cursor;
        w->warpCursor(1850, 1030);                                     // window pixels, inside the corner at every scale (70 / 50 window pixels from the edges)
        run.uiLocation = UIManager::gUIManager().GetMouseLocation();
        run.cornerUnderMouse = page->GetWidgetFromPoint(run.uiLocation, false) == corner;

        s.uiSendMouseMove = [&run, &seam](int x, int y) { run.seamMove = UIPoint(x, y); seam = true; };
        w->warpCursor(1200, 600);
        CHECK(seam);
        s.uiSendMouseMove = nullptr;

        // the pointer is released right of the dead zone, at window (1050, 570): it is put back into the dead zone in window pixels -- x to its right edge, y as it
        // is (read as interface pixels, (700, 380) at 150 %, it would land on the left edge and the top)
        const UIPoint uiPointer(UiScale::toInterface(1050), UiScale::toInterface(570));
        s.getUiMouseLocation = [uiPointer]() { return uiPointer; };
        w->setPointerInputActive(true);
        w->setPointerInputActive(false);
        run.clamped = cursor;
        run.deadZone = w->getDeadZone();

        delete w;
        s = CuiIoWin::Services();
        UIManager::gUIManager().SetRootPage(nullptr);
        UiScale::reset();
        return run;
    }

    void testMouse()
    {
        std::printf("-- the mouse through CuiIoWin\n");
        const MouseRun v1 = runMouse(100);
        CHECK(v1.startCursor == UIPoint(960, 540));
        CHECK(v1.uiLocation == UIPoint(1850, 1030));
        CHECK(v1.cornerUnderMouse);
        CHECK(v1.seamMove == UIPoint(1200, 600));
        CHECK(v1.deadZone == UIRect(960 - 51, 540 - 51, 960 + 51, 540 + 51));
        CHECK(v1.clamped == UIPoint(v1.deadZone.right, 570));

        const MouseRun s150 = runMouse(150);
        CHECK(s150.startCursor == UIPoint(960, 540));                  // the root page's centre (640, 360) is the window's centre
        CHECK(s150.uiLocation == UIPoint(1233, 687));                  // 1850.5 / 1.5 = 1233.7, 1030.5 / 1.5 = 687
        CHECK(s150.cornerUnderMouse);                                  // the corner spans interface 1180 .. 1279 x 620 .. 719
        CHECK(s150.seamMove == UIPoint(800, 400));
        CHECK(s150.deadZone == v1.deadZone);                           // the dead zone is the window's (its centre, its size)
        CHECK(s150.clamped == UIPoint(s150.deadZone.right, 570));

        const MouseRun s75 = runMouse(75);
        CHECK(s75.uiLocation == UIPoint(2467, 1374));                  // 1850.5 / 0.75, 1030.5 / 0.75
        CHECK(s75.cornerUnderMouse);                                   // interface 2460 .. 2559 x 1340 .. 1439
        CHECK(s75.startCursor == UIPoint(960, 540));
        CHECK(s75.seamMove == UIPoint(1600, 800));
        CHECK(s75.clamped == UIPoint(s75.deadZone.right, 570));
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    testReader();
    testEffectivePercent();
    testConversions();
    testMouse();
    std::printf("ui_scale_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
