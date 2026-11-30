// w23_03_blip_tests.cpp -- unit tests of the radar arithmetic and the blip drawing (SpaceRadarBlip, UIGBuffer, the planar radar's view math and blip pool).  Expectations are hand
// derived from the behaviour of the original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "Game.h"
#include "NetworkId.h"
#include "SpaceRadarBlip.h"
#include "SwgCuiSpaceRadarPlanar.h"
#include "Transform.h"
#include "UIEllipse.h"
#include "UIGBuffer.h"
#include "UIImage.h"
#include "UIPage.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <cstdio>

using namespace W2303Test;

void runBlipTests();

namespace
{
    bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

    // _hypot / acos / the cone radius
    void testCrtMath()
    {
        std::printf("-- CRT hypot, acos and the cone radius\n");
        for (int pass = 0; pass < 2; ++pass)
        {
            setPrecision24(pass == 0);
            const X87::Rounder r;
            CHECK(near(SpaceRadarBlip::crtHypot(r, 3.0, 4.0), 5.0, 1e-6));
            CHECK(near(SpaceRadarBlip::crtHypot(r, -3.0, 4.0), 5.0, 1e-6));
            CHECK(near(SpaceRadarBlip::crtHypot(r, 4.0, -3.0), 5.0, 1e-6));
            CHECK_EQ(SpaceRadarBlip::crtHypot(r, 0.0, 0.0), 0.0);                                    // the larger operand is zero: the result is 0
            CHECK(near(SpaceRadarBlip::crtHypot(r, 0.0, 7.5), 7.5, 1e-6));
            CHECK(near(SpaceRadarBlip::crtHypot(r, 1e-20, 1e-20), 1.4142135623730951e-20, 1e-26));   // the scaling keeps tiny operands from underflowing the squares
            CHECK(near(SpaceRadarBlip::crtHypot(r, 3e20, 4e20), 5e20, 5e14));
            // acos: the x87 model of the retail CRT (|x| == 1 gives 0 / pi)
            CHECK(near(SpaceRadarBlip::crtAcos(r, 0.5), 1.0471975511965976, 1e-6));
            CHECK_EQ(SpaceRadarBlip::crtAcos(r, 1.0), 0.0);
            CHECK(near(SpaceRadarBlip::crtAcos(r, -1.0), 3.14159265358979323846, 1e-12));
            CHECK(std::isnan(SpaceRadarBlip::crtAcos(r, 1.5)));              // |x| > 1: the x87 indefinite
        }
        setPrecision24(true);

        // approximateConeRadius: the (x, y, 0) vector sorted, smallest * 1/4 + middle * 11/32 + largest, minus the 15 pixel ring: (0, 50, 100) -> 17.1875 + 100 - 15
        CHECK(sameBits(SpaceRadarBlip::approximateConeRadius(100.0f, 50.0f), 102.1875f));
        CHECK(sameBits(SpaceRadarBlip::approximateConeRadius(50.0f, 100.0f), 102.1875f));
        CHECK(sameBits(SpaceRadarBlip::approximateConeRadius(-100.0f, -50.0f), 102.1875f));       // fabs of both
        CHECK(sameBits(SpaceRadarBlip::approximateConeRadius(90.0f, 90.0f), 105.9375f));          // 0 / 90 / 90: 30.9375 + 90 - 15
        CHECK(sameBits(SpaceRadarBlip::approximateConeRadius(0.0f, 0.0f), -15.0f));
        CHECK(sameBits(SpaceRadarBlip::OneOverPi, 0.318309873f) && bitsOf(SpaceRadarBlip::OneOverPi) == 0x3ea2f983u);
    }

    // convertToWidgetSpace
    void testConvertToWidgetSpace()
    {
        std::printf("-- convertToWidgetSpace (the arithmetic after the environment: the view transform, the ship position, the radar range)\n");
        setPrecision24(true);
        Transform identity;                                       // the ship looks down +z, +x is to its right, +y up
        const UISize pane(200, 100);                              // the radar radius: 0.45 * the size = 90 x 45
        const Vector ship(0.0f, 0.0f, 0.0f);
        float distance = -1.0f;
        Vector p(0.0f, 0.0f, 100.0f);

        // straight ahead: the angle off the axis is 0 and the center is the origin; the zero horizontal distance keeps the radius itself (the corner: x = +r, y = -r)
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(sameBits(distance, 100.0f));
        CHECK(sameBits(p.x, 90.0f) && sameBits(p.y, -45.0f) && sameBits(p.z, 100.0f));

        // 45 degrees to the right: acos(50 / 70.71) = pi / 4 -> a fourth of the radius in x, nothing in y
        p = Vector(50.0f, 0.0f, 50.0f);
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(near(distance, 70.710678, 1e-4));
        CHECK(near(p.x, 90.0 * 0.25, 1e-3));
        CHECK(near(p.y, 0.0, 1e-3) || std::fabs(p.y) < 1e-3);

        // above the nose: y is up in the view and down on the screen (the result negates it)
        p = Vector(0.0f, 50.0f, 50.0f);
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(near(p.x, 0.0, 1e-3));
        CHECK(near(p.y, -45.0 * 0.25, 1e-3));

        // 90 degrees off the axis: half the radius (the fraction of PI), left and right are mirrored
        p = Vector(100.0f, 0.0f, 0.0f);
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(near(p.x, 45.0, 1e-3));
        p = Vector(-100.0f, 0.0f, 0.0f);
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(near(p.x, -45.0, 1e-3));

        // behind the ship the position stays inside the cone of the page (cone radius of (90, 45): 15.46875 + 90 - 15 = 90.46875)
        p = Vector(100.0f, 0.0f, -100.0f);                        // 135 degrees off: 0.75 of the radius = 67.5
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(near(p.x, 90.0 * 0.75, 1e-2));
        p = Vector(1.0f, 0.0f, -100.0f);                          // almost straight behind: ~ the full radius 90, still below the cone radius
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(p.x > 89.0f && p.x < 90.46875f);
        {   // a small pane: the radius (18, 18) is larger than the cone radius 18 * 0.34375 + 18 - 15 = 9.1875, so the position is pulled onto the cone
            const UISize small(40, 40);
            p = Vector(1.0f, 0.0f, -100.0f);                      // almost straight behind: the angle fraction is ~0.997, the position (17.9, 0)
            CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(small, ship, &identity, 2048.0f, p, true, distance));
            CHECK(near(p.x, 9.1875, 1e-3));
            CHECK(near(p.y, 0.0, 1e-3));
            p = Vector(70.0f, 70.0f, -100.0f);                    // the clamp keeps the direction: x == -y of the result (y is negated)
            CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(small, ship, &identity, 2048.0f, p, true, distance));
            CHECK(near(p.x, -p.y, 1e-3));
            CHECK(near(std::sqrt(static_cast<double>(p.x) * p.x + static_cast<double>(p.y) * p.y), 9.1875, 1e-3));
        }

        // out of range: false and the distance is untouched; without the abort flag the object is converted anyway
        distance = -1.0f;
        p = Vector(0.0f, 0.0f, 3000.0f);
        CHECK(!SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));
        CHECK(sameBits(distance, -1.0f));
        CHECK(sameBits(p.z, 3000.0f) && sameBits(p.x, 0.0f));
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, false, distance));
        CHECK(sameBits(distance, 3000.0f));
        // exactly at the range stays inside (the squares compare with `>`)
        p = Vector(0.0f, 0.0f, 2048.0f);
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, &identity, 2048.0f, p, true, distance));

        // no camera and not the piloted ship: the distance is stored, the result is false
        distance = -1.0f;
        p = Vector(0.0f, 0.0f, 100.0f);
        CHECK(!SpaceRadarBlip::convertToWidgetSpaceCore(pane, ship, nullptr, 2048.0f, p, true, distance));
        CHECK(sameBits(distance, 100.0f));

        // the ship is not at the origin and turned: the object is taken into the view of the transform (p2l)
        Transform turned;
        turned.yaw_l(1.5707964f);                                 // looks along +x, its right is world -z
        turned.move_p(Vector(1000.0f, 0.0f, 0.0f));
        const Vector turnedPosition(1000.0f, 0.0f, 0.0f);
        p = Vector(1100.0f, 0.0f, -100.0f);                       // 100 ahead and 100 to the right: 45 degrees
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, turnedPosition, &turned, 2048.0f, p, true, distance));
        CHECK(near(distance, 141.42136, 1e-3));
        CHECK(near(p.x, 22.5, 1e-2) && near(p.y, 0.0, 1e-2));
        p = Vector(1100.0f, 0.0f, 100.0f);                        // to the left
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane, turnedPosition, &turned, 2048.0f, p, true, distance));
        CHECK(near(p.x, -22.5, 1e-2));
    }

    // UIGBuffer: the depth sorted draw list (AddWidget, Render, ClearBuffer)
    void testGBuffer()
    {
        std::printf("-- UIGBuffer\n");
        UIGBuffer *const buffer = new UIGBuffer;
        buffer->Attach(nullptr);
        RecordingImage *const a = new RecordingImage;
        RecordingImage *const b = new RecordingImage;
        RecordingImage *const c = new RecordingImage;
        RecordingImage *const d = new RecordingImage;
        a->Attach(nullptr);
        b->Attach(nullptr);
        c->Attach(nullptr);
        d->Attach(nullptr);
        CHECK_EQ(buffer->GetPrimitiveCount(), static_cast<size_t>(0));
        buffer->AddWidget(nullptr, 1.0f);                                    // a null widget adds nothing
        CHECK_EQ(buffer->GetPrimitiveCount(), static_cast<size_t>(0));
        buffer->AddWidget(a, 5.0f);
        buffer->AddWidget(b, -3.0f);
        buffer->AddWidget(c, 5.0f);                                          // the same depth as a: after it in the tree
        buffer->AddWidget(d, 1.0f);
        CHECK_EQ(buffer->GetPrimitiveCount(), static_cast<size_t>(4));

        // the draw is back to front: the largest depth first, and of two equal depths the one added last
        std::vector<UIWidget *> order;
        buffer->GetDrawOrder(order);
        CHECK_EQ(order.size(), static_cast<size_t>(4));
        CHECK(order.size() == 4 && order[0] == c && order[1] == a && order[2] == d && order[3] == b);

        // Render shows each widget just for its draw, then hides it again
        TestCanvas canvas;
        a->SetVisible(false);
        b->SetVisible(false);
        c->SetVisible(false);
        d->SetVisible(false);
        buffer->SetVisible(true);
        RecordingImage::renderLog().clear();
        canvas.PushState();                                  // UIPage::RenderObjects pushes the state before it draws its children
        buffer->Render(canvas);
        canvas.PopState();
        CHECK(!a->IsVisible() && !b->IsVisible() && !c->IsVisible() && !d->IsVisible());
        CHECK_EQ(RecordingImage::renderLog().size(), static_cast<size_t>(4));
        CHECK(RecordingImage::renderLog().size() == 4 && RecordingImage::renderLog()[0] == c && RecordingImage::renderLog()[1] == a && RecordingImage::renderLog()[2] == d &&
              RecordingImage::renderLog()[3] == b);
        CHECK(buffer->IsA(TUIGBuffer));
        CHECK_STR(buffer->GetTypeName(), "GBuffer");

        // ClearBuffer hides and releases the widgets
        buffer->ClearBuffer();
        CHECK_EQ(buffer->GetPrimitiveCount(), static_cast<size_t>(0));
        a->Detach(nullptr);
        b->Detach(nullptr);
        c->Detach(nullptr);
        d->Detach(nullptr);
        buffer->Detach(nullptr);
    }
}

void runBlipTests()
{
    testCrtMath();
    testConvertToWidgetSpace();
    testGBuffer();
}
