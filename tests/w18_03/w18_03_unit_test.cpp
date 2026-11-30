// w18_03_unit_test -- hand-derived expectations (no client install) for the locations file and the widget tooltips:
//   * CuiLocationManager, the "locations.txt" reader of the Locations dialog: planet / location / snapshot / camera path lines, the include line, the
//     comment line, the end of the file at an unknown line type, the x / z only location, the malformed line Warning, the underscore to space rule, bad indices;
//   * the UIWidget tooltip callback slot (+0xfc, GetLocalTooltipAt) and the radar's default store of it (SwgCuiGroundRadarHost::setTooltipCallback),
//     and the UIManager tooltip walk asking the callback.
// The expected values are written down in this file; nothing here calls the code under test to compute an expectation.
#include "TestHarness.h"

#include "CuiLocationManager.h"
#include "Fatal.h"
#include "SwgCuiGroundRadarHost.h"
#include "UIButton.h"
#include "UIManager.h"
#include "UIMenuSetup.h"
#include "UIPage.h"
#include "UITooltipStyle.h"
#include "UIString.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> g_warnings;
    void sink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_warning)
            g_warnings.push_back(text);
    }

    void writeFile(const char *name, const char *text)
    {
        std::FILE *const f = std::fopen(name, "wb");
        if (f)
        {
            std::fwrite(text, 1, std::strlen(text), f);
            std::fclose(f);
        }
    }

    bool approx(float a, float b) { return a - b < 0.0001f && b - a < 0.0001f; }

    // ---- CuiLocationManager ------------------------------------------------------------------------------------------------------------------------------------------
    void testLocations()
    {
        std::printf("-- CuiLocationManager (locations.txt)\n");

        // the included file first: its planet goes in where the include line stands
        writeFile("w18_03_locations_b.txt",
                  "P corellia Corellia_Prime\n"
                  "L Coronet 10 20 30\n"
                  "\n"
                  "   \t  \n"
                  "l Tyrena 5 6\n"          // x and z only
                  "C camera_tyrena\n"
                  "S snap_tyrena\n");
        writeFile("w18_03_locations_a.txt",
                  "/ a comment line\n"
                  "   \n"
                  "p tatooine Tatooine_Outposts_Display\n"
                  "l Mos_Eisley -3000.5 7.0 3200.25\n"
                  "s snapshot_moseisley\n"
                  "c camera_moseisley\n"
                  "  l Bestine 100 200   \n"        // surrounding white space is trimmed; x and z only: z := y, y := 0
                  "l Wayfar 1 2 3 4\n"             // a fourth number is ignored
                  "l Broken\n"                     // malformed: Warning, the position stays 0, 0, 0
                  ". w18_03_locations_b.txt\n"
                  "p naboo Naboo\n"
                  "l Theed 1.5 2.5 3.5\n"
                  "x this line ends the reading of the file\n"
                  "p never Never\n"
                  "l Never 9 9 9\n");

        g_warnings.clear();
        {
            CuiLocationManager locations("w18_03_locations_a.txt");
            CHECK_EQ(locations.getNumberOfPlanets(), 3);                                       // tatooine, corellia (the include), naboo
            CHECK(locations.getPlanetName(0) == "tatooine");
            CHECK(locations.getPlanetDisplayName(0) == "Tatooine Outposts Display");           // underscores of the display name become spaces; the name keeps them
            CHECK(locations.getPlanetName(1) == "corellia");
            CHECK(locations.getPlanetDisplayName(1) == "Corellia Prime");
            CHECK(locations.getPlanetName(2) == "naboo");
            CHECK(locations.getPlanetDisplayName(2) == "Naboo");

            CHECK_EQ(locations.getNumberOfLocations(0), 4);
            CHECK(locations.getLocationName(0, 0) == "Mos Eisley");                            // underscores of a location name become spaces
            CHECK(approx(locations.getLocationPosition(0, 0).x, -3000.5f) && approx(locations.getLocationPosition(0, 0).y, 7.0f) && approx(locations.getLocationPosition(0, 0).z, 3200.25f));
            CHECK(locations.getLocationSnapshotName(0, 0) == "snapshot_moseisley");
            CHECK(locations.getLocationCameraPathName(0, 0) == "camera_moseisley");
            CHECK(locations.getLocationName(0, 1) == "Bestine");
            CHECK(approx(locations.getLocationPosition(0, 1).x, 100.0f) && approx(locations.getLocationPosition(0, 1).y, 0.0f) && approx(locations.getLocationPosition(0, 1).z, 200.0f));
            CHECK(locations.getLocationSnapshotName(0, 1).empty() && locations.getLocationCameraPathName(0, 1).empty());
            CHECK(locations.getLocationName(0, 2) == "Wayfar");
            CHECK(approx(locations.getLocationPosition(0, 2).x, 1.0f) && approx(locations.getLocationPosition(0, 2).y, 2.0f) && approx(locations.getLocationPosition(0, 2).z, 3.0f));
            CHECK(locations.getLocationName(0, 3) == "Broken");
            CHECK(approx(locations.getLocationPosition(0, 3).x, 0.0f) && approx(locations.getLocationPosition(0, 3).y, 0.0f) && approx(locations.getLocationPosition(0, 3).z, 0.0f));

            CHECK_EQ(locations.getNumberOfLocations(1), 2);
            CHECK(locations.getLocationName(1, 0) == "Coronet");
            CHECK(approx(locations.getLocationPosition(1, 0).x, 10.0f) && approx(locations.getLocationPosition(1, 0).y, 20.0f) && approx(locations.getLocationPosition(1, 0).z, 30.0f));
            CHECK(locations.getLocationName(1, 1) == "Tyrena");
            CHECK(approx(locations.getLocationPosition(1, 1).x, 5.0f) && approx(locations.getLocationPosition(1, 1).y, 0.0f) && approx(locations.getLocationPosition(1, 1).z, 6.0f));
            CHECK(locations.getLocationCameraPathName(1, 1) == "camera_tyrena" && locations.getLocationSnapshotName(1, 1) == "snap_tyrena");
            CHECK(locations.getLocationCameraPathName(1, 0).empty());                          // the lines set only the last location

            CHECK_EQ(locations.getNumberOfLocations(2), 1);
            CHECK(locations.getLocationName(2, 0) == "Theed");
            CHECK(approx(locations.getLocationPosition(2, 0).x, 1.5f) && approx(locations.getLocationPosition(2, 0).y, 2.5f) && approx(locations.getLocationPosition(2, 0).z, 3.5f));

            // indices out of range: nothing (the original dereferences garbage)
            CHECK(locations.getPlanetName(3).empty() && locations.getPlanetDisplayName(-1).empty());
            CHECK_EQ(locations.getNumberOfLocations(3), 0);
            CHECK(locations.getLocationName(0, 4).empty() && locations.getLocationName(5, 0).empty());
        }
        bool malformed = false;
        for (size_t i = 0; i < g_warnings.size(); ++i)
            if (g_warnings[i].find("Malformed location line 'l Broken'") != std::string::npos)
                malformed = true;
        CHECK(malformed);
        CHECK_EQ(g_warnings.size(), static_cast<size_t>(1));                                   // only that line is malformed

        // a missing file is an empty list; an empty file too
        {
            CuiLocationManager missing("w18_03_no_such_locations.txt");
            CHECK_EQ(missing.getNumberOfPlanets(), 0);
            writeFile("w18_03_locations_empty.txt", "");
            CuiLocationManager empty("w18_03_locations_empty.txt");
            CHECK_EQ(empty.getNumberOfPlanets(), 0);
        }

        // a location line before the first planet is not a crash here (the original dereferences a null planet): the line is dropped with a Warning
        writeFile("w18_03_locations_c.txt", "l Orphan 1 2 3\np dantooine Dantooine\nl Home 4 5 6\n");
        g_warnings.clear();
        {
            CuiLocationManager orphan("w18_03_locations_c.txt");
            CHECK_EQ(orphan.getNumberOfPlanets(), 1);
            CHECK_EQ(orphan.getNumberOfLocations(0), 1);
            CHECK(orphan.getLocationName(0, 0) == "Home");
        }
        CHECK_EQ(g_warnings.size(), static_cast<size_t>(1));

        // an included file starts without a planet of its own: its location lines before its first planet line are dropped, not attached to the planet of the including file
        writeFile("w18_03_locations_d.txt", "l Stray 1 2 3\n");
        writeFile("w18_03_locations_e.txt", "p yavin Yavin\n. w18_03_locations_d.txt\nl Temple 7 8 9\n");
        g_warnings.clear();
        {
            CuiLocationManager nested("w18_03_locations_e.txt");
            CHECK_EQ(nested.getNumberOfPlanets(), 1);
            CHECK_EQ(nested.getNumberOfLocations(0), 1);                                       // "Temple" only
            CHECK(nested.getLocationName(0, 0) == "Temple");
        }

        std::remove("w18_03_locations_a.txt");
        std::remove("w18_03_locations_b.txt");
        std::remove("w18_03_locations_c.txt");
        std::remove("w18_03_locations_d.txt");
        std::remove("w18_03_locations_e.txt");
        std::remove("w18_03_locations_empty.txt");
    }

    // ---- the tooltip callback slot -----------------------------------------------------------------------------------------------------------------------------------
    struct Provider : public UIWidget::TooltipCallback
    {
        Provider() : text(), calls(0), last(-1, -1), answerOwnString(0) {}
        virtual const UIString &getTooltip(const UIPoint &point)
        {
            ++calls;
            last = point;
            if (answerOwnString)
                return answerOwnString->GetLocalTooltip();
            return text;
        }
        UIString text;
        int calls;
        UIPoint last;
        UIWidget *answerOwnString;
    };

    UIString U(const char *s) { return UIUnicode::narrowToWide(s); }

    void testTooltipCallbackSlot()
    {
        std::printf("-- UIWidget tooltip callback slot (+0xfc)\n");
        UIPage *const page = new UIPage;
        page->Attach(0);
        CHECK(page->GetTooltipCallback() == 0);                                                // the constructor clears it
        page->SetLocalTooltip(U("local"));
        CHECK(page->GetLocalTooltipAt(UIPoint(3, 4)) == U("local"));                            // no callback: the local tooltip as it is

        Provider provider;
        provider.text = U("from the callback");
        page->SetTooltipCallback(&provider);
        CHECK(page->GetTooltipCallback() == &provider);
        const UIString &answer = page->GetLocalTooltipAt(UIPoint(11, 12));
        CHECK(answer == U("from the callback"));
        CHECK_EQ(provider.calls, 1);
        CHECK(provider.last.x == 11 && provider.last.y == 12);                                  // the point is handed on as it is
        CHECK(page->GetLocalTooltip() == U("from the callback"));                               // the answer is kept as the local tooltip
        CHECK(&answer == &page->GetLocalTooltip());                                             // and the local tooltip itself is returned

        // a callback that hands out the widget's own string: no self assignment, the string stays
        provider.answerOwnString = page;
        CHECK(page->GetLocalTooltipAt(UIPoint(0, 0)) == U("from the callback"));
        CHECK_EQ(provider.calls, 2);

        // a callback that answers the empty string clears the local tooltip
        provider.answerOwnString = 0;
        provider.text.clear();
        CHECK(page->GetLocalTooltipAt(UIPoint(0, 0)).empty());
        CHECK(page->GetLocalTooltip().empty());

        // the radar mediator's store of the slot: with no service installed it is the widget slot itself
        SwgCuiGroundRadarHost::reset();
        provider.text = U("radar text");
        SwgCuiGroundRadarHost::setTooltipCallback(*page, &provider);
        CHECK(page->GetTooltipCallback() == &provider);
        CHECK(SwgCuiGroundRadarHost::unimplementedReports().empty());                          // the "no tooltip callback slot yet" report is gone
        CHECK(page->GetLocalTooltipAt(UIPoint(1, 1)) == U("radar text"));
        SwgCuiGroundRadarHost::setTooltipCallback(*page, 0);                                    // performDeactivate / ~SwgCuiGroundRadar: *(page + 0xfc) = 0
        CHECK(page->GetTooltipCallback() == 0);
        const int callsBefore = provider.calls;
        CHECK(page->GetLocalTooltipAt(UIPoint(1, 1)) == U("radar text"));                       // the last answer stays as the local tooltip
        CHECK_EQ(provider.calls, callsBefore);                                                  // and the provider is not asked any more

        // a service that is installed still wins (the tests and the host owners can intercept it)
        bool serviceCalled = false;
        SwgCuiGroundRadarHost::services().setTooltipCallback = [&](UIPage &, SwgCuiGroundRadarHost::TooltipProvider *) { serviceCalled = true; };
        SwgCuiGroundRadarHost::setTooltipCallback(*page, &provider);
        CHECK(serviceCalled && page->GetTooltipCallback() == 0);
        SwgCuiGroundRadarHost::reset();

        page->Detach(0);
    }

    // the tooltip walk of UIManager: the widget under the pointer is asked with the point relative to the walk start
    void testTooltipWalk()
    {
        std::printf("-- UIManager tooltip walk with a tooltip callback\n");
        UIMenuSetup::install();                                                                  // the tooltip hooks
        UIPage *const root = new UIPage;
        root->Attach(0);
        root->SetName("root");
        root->SetSize(UISize(800, 600));
        root->SetVisible(true);
        root->SetEnabled(true);
        UITooltipStyle *const style = new UITooltipStyle;
        style->SetName("tts");
        root->AddChild(style);
        UIPage *const panel = new UIPage;
        panel->SetName("panel");
        panel->SetSize(UISize(200, 200));
        panel->SetLocation(UIPoint(10, 10), false);
        panel->SetVisible(true);
        panel->SetEnabled(true);
        root->AddChild(panel);
        UIButton *const button = new UIButton;
        button->SetName("button");
        button->SetSize(UISize(50, 20));
        button->SetLocation(UIPoint(5, 5), false);
        button->SetVisible(true);
        button->SetEnabled(true);
        panel->AddChild(button);
        UIManager &manager = UIManager::gUIManager();
        manager.SetRootPage(root);
        CHECK(panel->SetProperty(UILowerString("TooltipStyle"), U("/tts")));

        UIString text;
        const UIBaseObject *foundStyle = 0;
        CHECK(!manager.GetTooltipAt(UIPoint(20, 20), text, foundStyle) || text.empty());         // no text anywhere

        Provider provider;
        provider.text = U("radar blip");
        button->SetTooltipCallback(&provider);
        CHECK(manager.GetTooltipAt(UIPoint(20, 20), text, foundStyle));
        CHECK(text == U("radar blip"));
        CHECK(foundStyle == style);                                                              // the style of the parent
        CHECK_EQ(provider.calls, 1);
        CHECK(button->GetLocalTooltip() == U("radar blip"));
        // the point is relative to the widget the walk starts at (point - start.GetWorldLocation()): the pointer at (20, 20), the button at (10, 10) + (5, 5)
        CHECK(provider.last.x == 5 && provider.last.y == 5);

        // a callback with an empty answer falls through to the action listener / the parent (no text, the style only when the parent has one: it has)
        provider.text.clear();
        text.clear();
        manager.GetTooltipAt(UIPoint(20, 20), text, foundStyle);
        CHECK(text.empty());

        button->SetTooltipCallback(0);
        manager.SetRootPage(0);
        root->Detach(0);
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    FoundationDebug::setReportSink(&sink);
    testLocations();
    testTooltipCallbackSlot();
    testTooltipWalk();
    std::printf("w18_03_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
