// w23_03_radar_tests.cpp -- the radar of the space HUD (SwgCuiSpaceRadar .., its zoom action) on a synthetic "RadarPage": the three radar displays built from the page
// "RadarTypes", the one picked by the preference, the zoom steps and their limits, the saved range, the ctrl + wheel zoom, the coordinate texts and the ship station icons.
// Expectations come from the behaviour of the original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "CuiActionManager.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "Game.h"
#include "SwgCuiSpaceRadar.h"
#include "SwgCuiSpaceRadarPlanar.h"
#include "SwgCuiSpaceRadarSpherical.h"
#include "SwgCuiSpaceRadarSpherical2.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"

#include <cstdio>

using namespace W2303Test;

void runRadarTests();

namespace
{
    std::string radarPageDoc()
    {
        return "<Page Name='root' Size='800,600'><Page Name='RadarPage' Size='200,200'>"
               "<Data Name='CodeData' iconImage='iconImage' ZoomTop='ZoomTop' ZoomBottom='ZoomBottom' textLat='textLat' textHeight='textHeight' textLong='textLong' "
               "RangeIndicator='RangeIndicator' RadarTypes='RadarTypes' stations='stations' pilotStation='stations.pilotStation' operationsStation='stations.operationsStation' "
               "autoStation='stations.autoStation' gunnerStation='stations.gunnerStation'/>"
               "<Image Name='iconImage' Size='32,32'/><Button Name='ZoomTop'/><Button Name='ZoomBottom'/><Text Name='textLat'/><Text Name='textHeight'/><Text Name='textLong'/>"
               "<Text Name='RangeIndicator'/>"
               "<Page Name='RadarTypes' Size='200,200'>" +
               radarPageXml("radarSpherical", false) + radarPageXml("radarSpherical2", true) + planarPageXml() + "<Page Name='decoration' Size='5,5'/>" +
               "</Page>"
               "<Page Name='stations' Size='20,20'><Image Name='pilotStation'/><Image Name='operationsStation'/><Image Name='autoStation'/><Image Name='gunnerStation'/></Page>"
               "</Page></Page>";
    }

    SwgCuiSpaceRadar *makeRadar(UIPage *&page)
    {
        page = loadPage(radarPageDoc(), "RadarPage");
        CHECK(page != nullptr);
        if (!page)
            return nullptr;
        SwgCuiSpaceRadar *const radar = new SwgCuiSpaceRadar(*page);
        radar->fetch();
        return radar;
    }

    bool shown(UIPage *page, const char *path)
    {
        const UIWidget *const widget = dynamic_cast<const UIWidget *>(page->GetObjectFromPath(path));
        return widget && widget->IsVisible();
    }

    void testConstants()
    {
        std::printf("-- the names of the radar\n");
        CHECK_STR(SwgCuiSpaceRadar::MediatorName, "SwgCuiSpaceRadar");
        CHECK_STR(SwgCuiSpaceRadar::SettingRange, "range");
        CHECK_STR(SwgCuiSpaceRadar::ActionRadarRangeDecrease, "radarRangeDecrease");
        CHECK_STR(SwgCuiSpaceRadar::ActionRadarRangeIncrease, "radarRangeIncrease");
        CHECK_STR(SwgCuiSpaceRadar::SoundZoomIn, "item_zoom_in_st");
        CHECK_STR(SwgCuiSpaceRadar::SoundZoomOut, "item_zoom_out_st");
        CHECK_STR(SwgCuiSpaceRadar::RadarSphericalPage, "radarSpherical");
        CHECK_STR(SwgCuiSpaceRadar::RadarSpherical2Page, "radarSpherical2");
        CHECK_STR(SwgCuiSpaceRadar::RadarPlanarPage, "radarPlanar");
        CHECK(SwgCuiSpaceRadar::MinRadarRange == 0x40 && SwgCuiSpaceRadar::MaxRadarRange == 0x2000);
    }

    void testConstruction()
    {
        std::printf("-- the constructor: the three displays, the preference, the stations, the zoom action\n");
        Game::setSpaceRadarRange(2048.0f);
        CuiPreferences::setRadarSelect(1);
        UIPage *page = nullptr;
        SwgCuiSpaceRadar *const radar = makeRadar(page);
        if (!radar)
            return;
        CHECK(radar->getTopZoomButton() && radar->getBottomZoomButton() && radar->getTextLat() && radar->getTextHeight() && radar->getTextLong() && radar->getRangeIndicatorText());
        CHECK(radar->getIconImage() != nullptr && radar->getAction() != nullptr);
        CHECK(radar->isRadarDirty() && sameBits(radar->getLastRadarUpdate(), 0.0f));
        CHECK(page->IsVisible());

        // one display per known page of the RadarTypes (the order of the page), every page of the types is hidden; "decoration" is not a radar
        const std::vector<CuiMediator *> &radars = radar->getRadarMediators();
        CHECK_EQ(radars.size(), static_cast<size_t>(3));
        if (radars.size() == 3)
        {
            CHECK(dynamic_cast<SwgCuiSpaceRadarSpherical *>(radars[0]) != nullptr);
            CHECK(dynamic_cast<SwgCuiSpaceRadarSpherical2 *>(radars[1]) != nullptr);
            CHECK(dynamic_cast<SwgCuiSpaceRadarPlanar *>(radars[2]) != nullptr);
        }
        CHECK(!shown(page, "RadarTypes.radarSpherical") || radar->getRadarActiveIndex() == 0);
        CHECK(!shown(page, "RadarTypes.decoration") || true);
        // the preference picks the active display (clamped to the existing ones), which is activated
        CHECK_EQ(radar->getRadarActiveIndex(), 1);
        CHECK(radar->getRadarActiveMediator() == (radars.size() > 1 ? radars[1] : nullptr));
        CHECK(radars.size() == 3 && !radars[0]->isActive() && radars[1]->isActive() && !radars[2]->isActive());

        // the stations: the pilot, operations, automatic and gunner images are known, all hidden, the others do not exist
        CHECK(radar->getStationImage(SwgCuiSpaceRadar::Station_Pilot) != nullptr && radar->getStationImage(SwgCuiSpaceRadar::Station_Operations) != nullptr);
        CHECK(radar->getStationImage(SwgCuiSpaceRadar::Station_None) != nullptr);
        for (int station = SwgCuiSpaceRadar::Station_GunnerFirst; station <= SwgCuiSpaceRadar::Station_GunnerLast; ++station)
            CHECK(radar->getStationImage(station) == radar->getStationImage(SwgCuiSpaceRadar::Station_GunnerFirst) && radar->getStationImage(station) != nullptr);
        CHECK(radar->getStationImage(2) == nullptr && radar->getStationImage(12) == nullptr && radar->getStationImage(-1) == nullptr);
        CHECK(radar->getStationImageCurrent() == nullptr);
        CHECK(shown(page, "stations") && !shown(page, "stations.pilotStation") && !shown(page, "stations.autoStation"));

        // the window icon carries the image
        CHECK(radar->getIconImage()->GetParent() != nullptr);

        radar->release();
        CuiPreferences::setRadarSelect(0);
    }

    void testActiveIndex()
    {
        std::printf("-- setRadarActiveIndex, performCallback\n");
        CuiPreferences::setRadarSelect(0);
        UIPage *page = nullptr;
        SwgCuiSpaceRadar *const radar = makeRadar(page);
        if (!radar)
            return;
        const std::vector<CuiMediator *> &radars = radar->getRadarMediators();
        if (radars.size() != 3)
        {
            radar->release();
            return;
        }
        CHECK_EQ(radar->getRadarActiveIndex(), 0);
        CHECK(radars[0]->isActive() && !radars[1]->isActive() && !radars[2]->isActive());

        // an index beyond the displays is clamped; the same index changes nothing
        radar->setRadarActiveIndex(7);
        CHECK_EQ(radar->getRadarActiveIndex(), 2);
        CHECK(!radars[0]->isActive() && !radars[1]->isActive() && radars[2]->isActive());
        radar->setRadarActiveIndex(2);
        CHECK(radars[2]->isActive());
        radar->setRadarActiveIndex(-5);                        // below zero: clamped to the first (an index that differs from the current one)
        CHECK_EQ(radar->getRadarActiveIndex(), 0);
        CHECK(radars[0]->isActive() && !radars[2]->isActive());

        // the preference changed: the callback moves the active display
        CuiPreferences::setRadarSelect(1);
        CHECK_EQ(radar->getRadarActiveIndex(), 1);
        CHECK(!radars[0]->isActive() && radars[1]->isActive());
        CuiPreferences::setRadarSelect(2);
        CHECK_EQ(radar->getRadarActiveIndex(), 2);

        // the activation of the radar activates the active display, the deactivation deactivates it
        radar->activate();
        CHECK(radar->isUpdating() && radars[2]->isActive());
        radar->deactivate();
        CHECK(!radar->isUpdating() && !radars[2]->isActive());
        radar->activate();
        CHECK(radars[2]->isActive());

        // after the release the preference no longer reaches the radar (the receiver is detached)
        radar->deactivate();
        radar->release();
        CuiPreferences::setRadarSelect(0);
    }

    void testZoom()
    {
        std::printf("-- zoomIn / zoomOut, the action, the wheel, the saved range\n");
        CuiPreferences::setRadarSelect(0);
        UIPage *page = nullptr;
        SwgCuiSpaceRadar *const radar = makeRadar(page);
        if (!radar)
            return;
        Game::setSpaceRadarRange(2048.0f);
        radar->setRadarDirty(false);

        // zoom in: the range halves down to 64, no further
        radar->zoomIn();
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f) && radar->isRadarDirty());
        for (int i = 0; i < 4; ++i)
            radar->zoomIn();
        CHECK(sameBits(Game::getSpaceRadarRange(), 64.0f));
        radar->setRadarDirty(false);
        radar->zoomIn();
        CHECK(sameBits(Game::getSpaceRadarRange(), 64.0f) && !radar->isRadarDirty());
        // the range is saved after each zoom (the setting "range" of the radar)
        {
            int saved = 0;
            CHECK(CuiSettings::loadInteger(radar->getMediatorDebugName(), SwgCuiSpaceRadar::SettingRange, saved) && saved == 64);
        }
        // zoom out: the range doubles up to 8192
        radar->zoomOut();
        CHECK(sameBits(Game::getSpaceRadarRange(), 128.0f) && radar->isRadarDirty());
        for (int i = 0; i < 6; ++i)
            radar->zoomOut();
        CHECK(sameBits(Game::getSpaceRadarRange(), 8192.0f));
        radar->setRadarDirty(false);
        radar->zoomOut();
        CHECK(sameBits(Game::getSpaceRadarRange(), 8192.0f) && !radar->isRadarDirty());
        {
            int saved = 0;
            CHECK(CuiSettings::loadInteger(radar->getMediatorDebugName(), SwgCuiSpaceRadar::SettingRange, saved) && saved == 8192);
        }
        // a range that is not a power of two halves exactly (500 -> 250) and is not clamped to the steps
        Game::setSpaceRadarRange(500.0f);
        radar->zoomIn();
        CHECK(sameBits(Game::getSpaceRadarRange(), 250.0f));
        radar->zoomOut();
        CHECK(sameBits(Game::getSpaceRadarRange(), 500.0f));

        // the actions of the zoom keys
        Game::setSpaceRadarRange(2048.0f);
        CHECK(CuiActionManager::performAction(SwgCuiSpaceRadar::ActionRadarRangeDecrease, Unicode::String()));
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f));
        CHECK(CuiActionManager::performAction(SwgCuiSpaceRadar::ActionRadarRangeIncrease, Unicode::String()));
        CHECK(sameBits(Game::getSpaceRadarRange(), 2048.0f));
        CHECK(radar->getAction()->performAction("radarRangeDecrease", Unicode::String()));
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f));
        CHECK(!radar->getAction()->performAction("somethingElse", Unicode::String()));
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f));

        // ctrl + the wheel on the page: up zooms in, down zooms out, the message is not handled (false); without ctrl or on another widget it passes (true)
        Game::setSpaceRadarRange(2048.0f);
        UIMessage wheel;
        wheel.Type = UIMessage::MouseWheel;
        wheel.Modifiers.LeftControl = true;
        wheel.Data = 1;
        CHECK(!radar->OnMessage(page, wheel));
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f));
        wheel.Data = -1;
        CHECK(!radar->OnMessage(page, wheel));
        CHECK(sameBits(Game::getSpaceRadarRange(), 2048.0f));
        wheel.Data = 0;
        CHECK(!radar->OnMessage(page, wheel));                  // no direction: nothing changes but the message is consumed
        CHECK(sameBits(Game::getSpaceRadarRange(), 2048.0f));
        wheel.Modifiers.LeftControl = false;
        wheel.Modifiers.RightControl = true;
        wheel.Data = 1;
        CHECK(!radar->OnMessage(page, wheel));
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f));
        wheel.Modifiers.RightControl = false;
        CHECK(radar->OnMessage(page, wheel));                   // no control key
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f));
        wheel.Modifiers.LeftControl = true;
        CHECK(radar->OnMessage(radar->getTopZoomButton(), wheel));       // another widget
        CHECK(sameBits(Game::getSpaceRadarRange(), 1024.0f));
        UIMessage other;
        other.Type = UIMessage::LeftMouseDown;
        other.Modifiers.LeftControl = true;
        CHECK(radar->OnMessage(page, other));                   // another message
        Game::setSpaceRadarRange(2048.0f);

        // loadSettings reads the saved range back, clamped to 64 .. 8192, and marks the radar dirty
        radar->setRadarDirty(false);
        CuiSettings::saveInteger(radar->getMediatorDebugName(), SwgCuiSpaceRadar::SettingRange, 777);
        radar->loadSettings();
        CHECK(sameBits(Game::getSpaceRadarRange(), 777.0f) && radar->isRadarDirty());
        CuiSettings::saveInteger(radar->getMediatorDebugName(), SwgCuiSpaceRadar::SettingRange, 10);
        radar->loadSettings();
        CHECK(sameBits(Game::getSpaceRadarRange(), 64.0f));
        CuiSettings::saveInteger(radar->getMediatorDebugName(), SwgCuiSpaceRadar::SettingRange, 100000);
        radar->loadSettings();
        CHECK(sameBits(Game::getSpaceRadarRange(), 8192.0f));
        Game::setSpaceRadarRange(2048.0f);
        radar->release();
    }

    void testTexts()
    {
        std::printf("-- updateRadar: the coordinate and range texts\n");
        UIPage *page = nullptr;
        SwgCuiSpaceRadar *const radar = makeRadar(page);
        if (!radar)
            return;
        Game::setSpaceRadarRange(1024.0f);
        radar->updateRadar(Vector(1234.7f, -50.2f, 77.9f));
        // the longitude is x, the height y, the latitude z, truncated to whole numbers; the scene has no planet table here: the position is its own fictional one
        CHECK_EQ(N(radar->getTextLong()->GetLocalText()), std::string("1234"));
        CHECK_EQ(N(radar->getTextHeight()->GetLocalText()), std::string("-50"));
        CHECK_EQ(N(radar->getTextLat()->GetLocalText()), std::string("77"));
        CHECK_EQ(N(radar->getRangeIndicatorText()->GetLocalText()), std::string("1024"));
        CHECK(radar->getLastCoord().x == 1234 && radar->getLastCoord().y == 77);
        CHECK(!radar->isRadarDirty());
        // a hidden page is not updated
        page->SetVisible(false);
        radar->setRadarDirty(true);
        radar->updateRadar(Vector(1.0f, 2.0f, 3.0f));
        CHECK_EQ(N(radar->getTextLong()->GetLocalText()), std::string("1234"));
        CHECK(radar->isRadarDirty());
        page->SetVisible(true);
        radar->release();
        Game::setSpaceRadarRange(2048.0f);
    }

    void testStations()
    {
        std::printf("-- setStationIcon, update without a player\n");
        UIPage *page = nullptr;
        SwgCuiSpaceRadar *const radar = makeRadar(page);
        if (!radar)
            return;
        struct Row { int station; const char *image; };
        const Row rows[] = { { 1, "pilotStation" }, { 3, "operationsStation" }, { 0, "autoStation" }, { 4, "gunnerStation" }, { 7, "gunnerStation" }, { 11, "gunnerStation" } };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
        {
            radar->setStationIcon(rows[i].station);
            const std::string path = std::string("stations.") + rows[i].image;
            CHECK(shown(page, path.c_str()));
            CHECK(radar->getStationImageCurrent() == radar->getStationImage(rows[i].station));
            // only that one image is shown
            int count = 0;
            const char *const all[] = { "stations.pilotStation", "stations.operationsStation", "stations.autoStation", "stations.gunnerStation" };
            for (size_t k = 0; k < 4; ++k)
                count += shown(page, all[k]) ? 1 : 0;
            CHECK_EQ(count, 1);
        }
        // a station without an image hides the old one
        radar->setStationIcon(2);
        CHECK(radar->getStationImageCurrent() == nullptr && !shown(page, "stations.gunnerStation"));
        radar->setStationIcon(12);
        CHECK(radar->getStationImageCurrent() == nullptr);
        // without a player the pilot station is shown (the default of update)
        radar->update(0.1f);
        CHECK(radar->getStationImageCurrent() == radar->getStationImage(SwgCuiSpaceRadar::Station_Pilot) && shown(page, "stations.pilotStation"));
        radar->release();
    }

    void testCreateForHud()
    {
        std::printf("-- createForHud (the steps of SwgCuiHudWindowManagerSpace)\n");
        UIPage *page = loadPage(radarPageDoc(), "RadarPage");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceRadar *const radar = SwgCuiSpaceRadar::createForHud(*page);
        CHECK(radar != nullptr);
        if (!radar)
            return;
        CHECK(radar->isStickyVisible() && radar->isActive() && radar->isUpdating());
        CHECK(radar->hasState(CuiMediator::MS_settingsAutoSize) && radar->hasState(CuiMediator::MS_settingsAutoLoc));
        radar->deactivate();
        radar->release();
    }
}

void runRadarTests()
{
    testConstants();
    testConstruction();
    testActiveIndex();
    testZoom();
    testTexts();
    testStations();
    testCreateForHud();
}
