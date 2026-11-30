// w23_03_spherical_tests.cpp -- the two spherical space radars (SwgCuiSpaceRadarSpherical and SwgCuiSpaceRadarSpherical2) and their blip panes
// on synthetic "radarSpherical" / "radarSpherical2" pages: the lookups of the constructor, the ellipse vectors (shield and armor arcs), the shield over drive effector,
// the layout of the square, the blinking of damagers.  The gauges of a real ship and the drawing of the blips are in w23_03_ship_test.cpp.  Expectations come from the behaviour
// of the original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "CuiDamageManager.h"
#include "NetworkId.h"
#include "SpaceControlMessages.h"
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceRadarSpherical.h"
#include "SwgCuiSpaceRadarSpherical2.h"
#include "SwgCuiSpaceRadarSpherical2BlipPane.h"
#include "SwgCuiSpaceRadarSphericalBlipPane.h"
#include "Transceiver.h"
#include "UIColorEffector.h"
#include "UIEllipse.h"
#include "UIImage.h"
#include "UIPage.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>

using namespace W2303Test;

void runSphericalTests();

namespace
{
    // the page of a spherical radar: the CodeData names are paths from the page (the real page uses the same names, the assets test proves it)
    std::string radarDoc(const char *name, bool withGauges) { return "<Page Name='root' Size='800,600'>" + radarPageXml(name, withGauges) + "</Page>"; }

    template <class Radar>
    void checkVector(const typename Radar::EllipseVector &v, float percent, bool checkVisible, bool visible, int line)
    {
        for (size_t i = 0; i < v.size(); ++i)
        {
            const bool ok = sameBits(v[i]->GetPercent(), percent) && (!checkVisible || v[i]->IsVisible() == visible);
            ++TestHarness::checks();
            if (!ok)
            {
                ++TestHarness::failures();
                std::printf("FAIL %s:%d  ellipse %zu: percent %g (expected %g) visible %d (expected %d)\n", __FILE__, line, i, v[i]->GetPercent(), percent,
                            v[i]->IsVisible() ? 1 : 0, visible ? 1 : 0);
            }
        }
    }

    // ---- the first spherical radar -----------------------------------------------------------------------------------------------------------------------------------------
    void testSpherical()
    {
        std::printf("-- SwgCuiSpaceRadarSpherical: the constructor, the ellipse vectors, the shield effector, update\n");
        SpaceRadarServices::setShipGetters(nullptr, nullptr);
        CHECK_STR(SwgCuiSpaceRadarSpherical::MediatorName, "SwgCuiSpaceRadarSpherical");
        UIPage *const page = loadPage(radarDoc("radarSpherical", false), "radarSpherical");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceRadarSpherical *const radar = new SwgCuiSpaceRadarSpherical(*page);
        radar->fetch();
        typedef SwgCuiSpaceRadarSpherical R;

        CHECK(radar->getBlipPane() != nullptr && radar->getPageSquare() != nullptr && radar->getShieldPage() != nullptr && radar->getShieldOverDriveEffector() != nullptr);
        CHECK(radar->getFrontShields().size() == 2 && radar->getBackShields().size() == 2 && radar->getFrontArmor().size() == 2 && radar->getBackArmor().size() == 2);
        CHECK(page->IsVisible());
        // the arrows of the page are templates: hidden, and their parent too
        UIWidget *const arrow = dynamic_cast<UIWidget *>(page->GetObjectFromPath("square.blips.arrow"));
        CHECK(arrow && !arrow->IsVisible() && arrow->GetParentWidget() && !arrow->GetParentWidget()->IsVisible());
        // the blip pane sits in the square, right behind the page it replaces, with the rectangle of it
        UIBaseObject *const blipPane = radar->getBlipPane();
        CHECK(blipPane->GetParent() == radar->getPageSquare());
        {
            const UIRect &mine = radar->getBlipPane()->GetRect();
            const UIRect &theirs = arrow->GetParentWidget()->GetRect();
            CHECK(mine.left == theirs.left && mine.top == theirs.top && mine.right == theirs.right && mine.bottom == theirs.bottom);
        }
        CHECK_STR(radar->getBlipPane()->GetName().c_str(), "BlipPane");
        CHECK(!radar->getBlipPane()->getBlipImage().IsVisible() && !radar->getBlipPane()->getBlipImageGroup().IsVisible());
        CHECK(!radar->isShieldEffectorEnabled());
        CHECK(radar->getLastSize().x == 0 && radar->getLastSize().y == 0);

        // updateEllipseVector: visible while both numbers are positive, the percent is num / den clamped to 0 .. 1; a (nearly) empty den is 0
        R::EllipseVector &front = const_cast<R::EllipseVector &>(radar->getFrontShields());
        for (int pass = 0; pass < 2; ++pass)
        {
            setPrecision24(pass == 0);
            R::updateEllipseVector(&front, 50.0f, 100.0f);
            checkVector<R>(front, 0.5f, true, true, __LINE__);
            R::updateEllipseVector(&front, 150.0f, 100.0f);
            checkVector<R>(front, 1.0f, true, true, __LINE__);
            R::updateEllipseVector(&front, -5.0f, 100.0f);
            checkVector<R>(front, 0.0f, true, false, __LINE__);
            R::updateEllipseVector(&front, 50.0f, 0.0f);
            checkVector<R>(front, 0.0f, true, false, __LINE__);
            R::updateEllipseVector(&front, 50.0f, FLT_MIN);                      // `den <= FLT_MIN`: 0, but both are positive: visible
            checkVector<R>(front, 0.0f, true, true, __LINE__);
            R::updateEllipseVector(&front, 0.0f, 0.0f);
            checkVector<R>(front, 0.0f, true, false, __LINE__);
            R::updateEllipseVector(&front, 1.0f, 3.0f);                          // 1/3 rounded to a float
            checkVector<R>(front, 0.33333334f, true, true, __LINE__);
        }
        setPrecision24(true);

        // update without a ship: the square follows the page (the smaller side of the parent), the four vectors are emptied and hidden
        page->SetSize(UISize(200, 100));
        radar->update(0.1f);
        CHECK(radar->getLastSize().x == 200 && radar->getLastSize().y == 100);
        CHECK(radar->getPageSquare()->GetSize().x == 100 && radar->getPageSquare()->GetSize().y == 100);
        checkVector<R>(radar->getFrontShields(), 0.0f, true, false, __LINE__);
        checkVector<R>(radar->getBackShields(), 0.0f, true, false, __LINE__);
        checkVector<R>(radar->getFrontArmor(), 0.0f, true, false, __LINE__);
        checkVector<R>(radar->getBackArmor(), 0.0f, true, false, __LINE__);
        page->SetSize(UISize(80, 150));
        radar->update(0.1f);
        CHECK(radar->getPageSquare()->GetSize().x == 80 && radar->getPageSquare()->GetSize().y == 80);
        CHECK(radar->getLastSize().x == 80 && radar->getLastSize().y == 150);

        // the shield over drive effector: starts and stops only on a change of the state
        radar->enableShieldEffector(false);
        CHECK(!radar->isShieldEffectorEnabled());
        radar->enableShieldEffector(true);
        CHECK(radar->isShieldEffectorEnabled());
        radar->enableShieldEffector(true);
        CHECK(radar->isShieldEffectorEnabled());
        radar->updateShieldEffector();                                          // no ship: off
        CHECK(!radar->isShieldEffectorEnabled());

        // activation: updating on; deactivation stops it and the effector
        radar->activate();
        CHECK(radar->isUpdating());
        radar->enableShieldEffector(true);
        radar->deactivate();
        CHECK(!radar->isUpdating() && !radar->isShieldEffectorEnabled());
        radar->release();
    }

    // ---- the second spherical radar ----------------------------------------------------------------------------------------------------------------------------------------
    void testSpherical2()
    {
        std::printf("-- SwgCuiSpaceRadarSpherical2: the constructor, the ellipse vectors, the gauges without a ship, update\n");
        SpaceRadarServices::setShipGetters(nullptr, nullptr);
        CHECK_STR(SwgCuiSpaceRadarSpherical2::MediatorName, "SwgCuiSpaceRadarSpherical2");
        UIPage *const page = loadPage(radarDoc("radarSpherical2", true), "radarSpherical2");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceRadarSpherical2 *const radar = new SwgCuiSpaceRadarSpherical2(*page);
        radar->fetch();
        typedef SwgCuiSpaceRadarSpherical2 R;

        CHECK(radar->getBlipPane() != nullptr && radar->getPageSquare() != nullptr && radar->getShieldPage() != nullptr && radar->getShieldOverDriveEffector() != nullptr);
        CHECK(radar->getSpeedCurrent() && radar->getSpeedMax() && radar->getSpeedOverdrive() && radar->getSpeedBoost() && radar->getWeaponCurrent());
        CHECK(radar->getFrontShields().size() == 2 && radar->getBackShields().size() == 2 && radar->getFrontArmor().size() == 2 && radar->getBackArmor().size() == 2);
        CHECK(radar->getBlipPane()->GetParent() == radar->getPageSquare());

        // the vectors of this radar only set the percent (the arcs stay visible)
        R::EllipseVector &back = const_cast<R::EllipseVector &>(radar->getBackArmor());
        for (int pass = 0; pass < 2; ++pass)
        {
            setPrecision24(pass == 0);
            R::updateEllipseVector(&back, 25.0f, 100.0f);
            checkVector<R>(back, 0.25f, false, false, __LINE__);
            R::updateEllipseVector(&back, 500.0f, 100.0f);
            checkVector<R>(back, 1.0f, false, false, __LINE__);
            R::updateEllipseVector(&back, -5.0f, 100.0f);
            checkVector<R>(back, 0.0f, false, false, __LINE__);
            R::updateEllipseVector(&back, 50.0f, 0.0f);
            checkVector<R>(back, 0.0f, false, false, __LINE__);
            R::updateEllipseVector(&back, 2.0f, 3.0f);
            checkVector<R>(back, 0.6666667f, false, false, __LINE__);
        }
        setPrecision24(true);
        R::updateEllipseVector(&back, 50.0f, 100.0f);
        CHECK(back[0]->IsVisible());                                            // the visibility is not touched

        // without a ship the gauges read zero
        radar->getSpeedCurrent()->SetPercent(0.7f);
        radar->getSpeedBoost()->SetPercent(0.7f);
        radar->getWeaponCurrent()->SetPercent(0.7f);
        radar->updateSpeedGauge();
        radar->updateWeaponGauge();
        CHECK(sameBits(radar->getSpeedCurrent()->GetPercent(), 0.0f) && sameBits(radar->getSpeedBoost()->GetPercent(), 0.0f) && sameBits(radar->getWeaponCurrent()->GetPercent(), 0.0f));

        // update: the square follows the page; the front shield arcs keep what they had (no ship: not touched)
        radar->getFrontShields()[0]->SetPercent(0.4f);
        page->SetSize(UISize(200, 100));
        radar->update(0.1f);
        CHECK(radar->getLastSize().x == 200 && radar->getLastSize().y == 100);
        CHECK(radar->getPageSquare()->GetSize().x == 100 && radar->getPageSquare()->GetSize().y == 100);
        CHECK(sameBits(radar->getFrontShields()[0]->GetPercent(), 0.4f));

        // the shield effector as in the first radar; deactivate stops it
        radar->enableShieldEffector(true);
        CHECK(radar->isShieldEffectorEnabled());
        radar->updateShieldEffector();
        CHECK(!radar->isShieldEffectorEnabled());
        radar->activate();
        CHECK(radar->isUpdating());
        radar->enableShieldEffector(true);
        radar->deactivate();
        CHECK(!radar->isUpdating() && !radar->isShieldEffectorEnabled());
        radar->release();
    }

    // ---- the blip panes: the blinking of damagers and the search timer ---------------------------------------------------------------------------------------------------
    void testBlipPanes()
    {
        std::printf("-- the blip panes: damagers, update, the blink timer\n");
        {
            UIImage *images[6];
            for (int i = 0; i < 6; ++i)
            {
                images[i] = new UIImage;
                images[i]->Attach(nullptr);
                images[i]->SetVisible(true);
            }
            SwgCuiSpaceRadarSpherical::BlipPane::clearStaticStateForTest();
            SwgCuiSpaceRadarSpherical::BlipPane *const pane = new SwgCuiSpaceRadarSpherical::BlipPane(*images[0], *images[1], *images[2], *images[3], *images[4], *images[5]);
            pane->Attach(nullptr);
            for (int i = 0; i < 6; ++i)
                CHECK(!images[i]->IsVisible());                                  // the constructor hides the image templates
            CHECK(&pane->getBlipImage() == images[0] && &pane->getBlipImageCorpse() == images[1] && &pane->getBlipImageWaypoint() == images[2] &&
                  &pane->getBlipImageStructure() == images[3] && &pane->getBlipImageTargetBracket() == images[4] && &pane->getBlipImageGroup() == images[5]);
            CHECK(sameBits(SwgCuiSpaceRadarSpherical::BlipPane::SearchInterval, 0.5f));
            CHECK(sameBits(SwgCuiSpaceRadarSpherical::BlipPane::getSearchTimer(), 0.0f));

            // the damagers and the blinking
            const NetworkId a(901), b(902);
            pane->damagerAdd(a);
            CHECK(pane->isDamager(a) && sameBits(pane->getDamagers().find(a)->second, 3.0f));
            pane->damagerAdd(a);
            CHECK(sameBits(pane->getDamagers().find(a)->second, 6.0f));
            for (int i = 0; i < 5; ++i)
                pane->damagerAdd(a);
            CHECK(sameBits(pane->getDamagers().find(a)->second, 15.0f));
            ShipDamageMessage message;
            message.attacker = b;
            pane->onShipDamaged(message);
            CHECK(pane->isDamager(b) && sameBits(pane->getDamagers().find(b)->second, 3.0f));

            pane->update(2.0f);
            CHECK(sameBits(pane->getDamagers().find(b)->second, 1.0f) && sameBits(pane->getDamagers().find(a)->second, 13.0f));
            pane->update(1.0f);
            CHECK(pane->isDamager(b) && sameBits(pane->getDamagers().find(b)->second, 0.0f));     // exactly zero stays
            pane->update(0.5f);
            CHECK(!pane->isDamager(b) && pane->isDamager(a));

            // the search timer of the first radar's pane is the sum of the frame times (a static of the translation unit)
            CHECK(std::fabs(SwgCuiSpaceRadarSpherical::BlipPane::getSearchTimer() - 3.5f) < 1e-6f);

            // the blink: a fresh pane toggles after 0.2 seconds of frames
            pane->Detach(nullptr);
            SwgCuiSpaceRadarSpherical::BlipPane *const fresh = new SwgCuiSpaceRadarSpherical::BlipPane(*images[0], *images[1], *images[2], *images[3], *images[4], *images[5]);
            fresh->Attach(nullptr);
            CHECK(!fresh->isBlinkEnabled() && sameBits(fresh->getBlinkTime(), 0.0f));
            fresh->update(0.1f);
            CHECK(!fresh->isBlinkEnabled() && sameBits(fresh->getBlinkTime(), 0.1f));
            fresh->update(0.1f);                                                 // 0.1 + 0.1 == 0.2 (0x3e4ccccd): the interval is reached
            CHECK(fresh->isBlinkEnabled() && sameBits(fresh->getBlinkTime(), 0.0f));
            fresh->update(0.15f);
            CHECK(fresh->isBlinkEnabled());
            fresh->update(0.1f);                                                 // 0.25 >= 0.2
            CHECK(!fresh->isBlinkEnabled() && sameBits(fresh->getBlinkTime(), 0.0f));
            fresh->update(0.5f);                                                 // a long frame toggles once only
            CHECK(fresh->isBlinkEnabled());
            fresh->Detach(nullptr);
            for (int i = 0; i < 6; ++i)
                images[i]->Detach(nullptr);
        }
        {
            UIImage *images[6];
            for (int i = 0; i < 6; ++i)
            {
                images[i] = new UIImage;
                images[i]->Attach(nullptr);
            }
            SwgCuiSpaceRadarSpherical2::BlipPane *const pane = new SwgCuiSpaceRadarSpherical2::BlipPane(*images[0], *images[1], *images[2], *images[3], *images[4], *images[5]);
            pane->Attach(nullptr);
            const NetworkId a(911), b(912);
            pane->damagerAdd(a);
            pane->damagerAdd(a);
            CHECK(sameBits(pane->getDamagers().find(a)->second, 6.0f));
            ShipDamageMessage message;
            message.attacker = b;
            pane->onShipDamaged(message);
            CHECK(pane->isDamager(b));
            for (int i = 0; i < 10; ++i)
                pane->damagerAdd(b);
            CHECK(sameBits(pane->getDamagers().find(b)->second, 15.0f));
            pane->update(7.0f);
            CHECK(!pane->isDamager(a) && pane->isDamager(b) && sameBits(pane->getDamagers().find(b)->second, 8.0f));
            CHECK(pane->isBlinkEnabled());                                       // the long frame toggled once
            pane->update(0.1f);
            pane->update(0.1f);
            CHECK(!pane->isBlinkEnabled());
            for (int i = 0; i < 6; ++i)
                CHECK(!images[i]->IsVisible());
            pane->Detach(nullptr);
            for (int i = 0; i < 6; ++i)
                images[i]->Detach(nullptr);
        }
    }
}

void runSphericalTests()
{
    testSpherical();
    testSpherical2();
    testBlipPanes();
}
