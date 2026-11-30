// w23_03_planar_tests.cpp -- the planar space radar (SwgCuiSpaceRadarPlanar, Blip ..) on a synthetic "radarPlanar" page: the view math, the blip pool, the
// decay of blips and the depth buffer.  Expectations are derived by hand from the behaviour of the original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "Game.h"
#include "NetworkId.h"
#include "Object.h"
#include "SwgCuiSpaceRadarPlanar.h"
#include "Transform.h"
#include "UIGBuffer.h"
#include "UIImage.h"
#include "UIPage.h"
#include "Vector.h"

#include <cmath>
#include <cstdio>

using namespace W2303Test;

void runPlanarTests();

namespace
{
    const char *const kPlanarDoc =
        "<Page Name='root' Size='800,600'><Page Name='radarPlanar' Size='200,100'>"
        "<Data Name='CodeData' blipHead='blipHead' blipTail='blipTail'/>"
        "<Image Name='blipHead' Size='6,6'/><Image Name='blipTail' Size='1,10'/>"
        "</Page></Page>";

    SwgCuiSpaceRadarPlanar *makeRadar(UIPage *&page)
    {
        page = loadPage(kPlanarDoc, "radarPlanar");
        CHECK(page != nullptr);
        if (!page)
            return nullptr;
        SwgCuiSpaceRadarPlanar *const radar = new SwgCuiSpaceRadarPlanar(*page);
        radar->fetch();
        return radar;
    }

    void testViewMath()
    {
        std::printf("-- planar view offset, resetViewInfo\n");
        UIPage *page = nullptr;
        SwgCuiSpaceRadarPlanar *const radar = makeRadar(page);
        if (!radar)
            return;
        Game::setSpaceRadarRange(2048.0f);

        // the constructor: the template images are hidden and disabled, the buffer is a child of the page, the view is yawed and pitched by 30 degrees
        CHECK(radar->getHeadTemplate() != nullptr && radar->getTailTemplate() != nullptr);
        CHECK(radar->getHeadTemplate() && !radar->getHeadTemplate()->IsVisible() && !radar->getHeadTemplate()->IsEnabled());
        CHECK(radar->getTailTemplate() && !radar->getTailTemplate()->IsVisible() && !radar->getTailTemplate()->IsEnabled());
        CHECK(radar->getGBuffer() != nullptr && radar->getGBuffer()->GetParent() == page);
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(0));
        {
            Transform expected;
            expected.yaw_l(SwgCuiSpaceRadarPlanar::ViewAngle);
            expected.pitch_l(SwgCuiSpaceRadarPlanar::ViewAngle);
            bool same = true;
            for (int row = 0; row < 3; ++row)
                for (int column = 0; column < 4; ++column)
                    same = same && sameBits(expected.matrix[row][column], radar->getViewTransform().matrix[row][column]);
            CHECK(same);
        }
        CHECK(bitsOf(SwgCuiSpaceRadarPlanar::ViewAngle) == 0x3f060a92u);       // 30 degrees as a float
        CHECK(sameBits(SwgCuiSpaceRadarPlanar::DecayTime, 3.0f));

        // resetViewInfo: offset (1, 1, 0), scale (width / 2, height / 2, 1)
        radar->resetViewInfo();
        CHECK(sameBits(radar->getViewOffsetX(), 1.0f));
        CHECK(sameBits(radar->getViewScaleX(), 100.0f));

        for (int pass = 0; pass < 2; ++pass)
        {
            setPrecision24(pass == 0);
            UIPoint out(-1, -1);
            radar->getViewOffset(Vector(0.0f, 0.0f, 0.0f), out);                 // the center of the page
            CHECK_EQ(out.x, 100);
            CHECK_EQ(out.y, 50);
            radar->getViewOffset(Vector(1024.0f, 512.0f, 777.0f), out);          // z is not used: px = (0.5 + 1) * 100, py = 100 - 1.25 * 50 = 37.5
            CHECK_EQ(out.x, 150);
            CHECK_EQ(out.y, 37);
            radar->getViewOffset(Vector(-2048.0f, -2048.0f, 0.0f), out);         // the lower left corner of the range: (0, 100)
            CHECK_EQ(out.x, 0);
            CHECK_EQ(out.y, 100);
            radar->getViewOffset(Vector(-100.0f, 100.0f, 0.0f), out);            // 95.117 -> 95, 47.558 -> 47: __ftol truncates
            CHECK_EQ(out.x, 95);
            CHECK_EQ(out.y, 47);
            radar->getViewOffset(Vector(2048.0f, 2048.0f, 0.0f), out);           // (200, 0)
            CHECK_EQ(out.x, 200);
            CHECK_EQ(out.y, 0);
        }
        setPrecision24(true);

        // the view scale follows the page size
        page->SetSize(UISize(64, 40));
        radar->resetViewInfo();
        UIPoint out(0, 0);
        radar->getViewOffset(Vector(0.0f, 0.0f, 0.0f), out);
        CHECK_EQ(out.x, 32);
        CHECK_EQ(out.y, 20);
        page->SetSize(UISize(200, 100));
        radar->release();
    }

    Object *makeObject(int64_t id, const Vector &position)
    {
        Object *const object = new Object();
        object->setNetworkId(NetworkId(id));
        object->setPosition_p(position);
        return object;
    }

    void testBlipPool()
    {
        std::printf("-- blips: updateBlipFor, decayBlips, the pool\n");
        UIPage *page = nullptr;
        SwgCuiSpaceRadarPlanar *const radar = makeRadar(page);
        if (!radar)
            return;
        Game::setSpaceRadarRange(2048.0f);
        radar->resetViewInfo();
        setPrecision24(true);

        Transform player;                                      // the player's ship at the origin looking down +z
        Object *const object = makeObject(4001, Vector(300.0f, 120.0f, 700.0f));

        radar->getGBuffer()->ClearBuffer();
        radar->updateBlipFor(object, player);
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(1));
        SwgCuiSpaceRadarPlanar::Blip *const blip = radar->findBlip(NetworkId(4001));
        CHECK(blip != nullptr);
        if (!blip)
        {
            delete object;
            radar->release();
            return;
        }
        CHECK(sameBits(blip->m_decayTimer, 3.0f));
        CHECK(sameBits(blip->m_blipvert.x, 300.0f) && sameBits(blip->m_blipvert.y, 120.0f) && sameBits(blip->m_blipvert.z, 700.0f));
        CHECK(blip->m_imageHead != nullptr && blip->m_imageTail != nullptr);
        CHECK(blip->m_imageHead != radar->getHeadTemplate() && blip->m_imageTail != radar->getTailTemplate());      // duplicates of the templates
        CHECK_EQ(radar->getGBuffer()->GetPrimitiveCount(), static_cast<size_t>(2));       // head and tail went into the depth buffer
        CHECK_EQ(radar->getBlipCacheCount(), static_cast<size_t>(1));                     // a new blip is entered into the cache as well (the original never takes it out again)

        // the head sits where getViewOffset puts the rotated local position; the tail is one pixel wide and as high as the distance to the plane
        Vector rotated(0.0f, 0.0f, 0.0f);
        const Vector local = blip->m_blipvert;
        radar->getViewTransform().rotate_p2l(&local, &rotated, 1);
        UIPoint head(0, 0);
        radar->getViewOffset(rotated, head);
        CHECK(blip->m_imageHead->GetLocation().x == head.x && blip->m_imageHead->GetLocation().y == head.y);
        CHECK_EQ(blip->m_imageTail->GetWidth(), 1);
        Vector flat(local.x, 0.0f, local.z);
        Vector rotatedFlat(0.0f, 0.0f, 0.0f);
        radar->getViewTransform().rotate_p2l(&flat, &rotatedFlat, 1);
        UIPoint tail(0, 0);
        radar->getViewOffset(rotatedFlat, tail);
        long height = tail.y - head.y;
        if (height < 0)
            height = -height;
        CHECK_EQ(blip->m_imageTail->GetHeight(), height);
        // the object is above the plane (y >= 0): the tail starts at the head (plus half the head width), else at the plane point
        CHECK_EQ(blip->m_imageTail->GetLocation().x, head.x + blip->m_imageHead->GetWidth() / 2);
        CHECK_EQ(blip->m_imageTail->GetLocation().y, head.y);

        // the same object again reuses its blip and re-arms the timer
        blip->m_decayTimer = 1.0f;
        radar->updateBlipFor(object, player);
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(1));
        CHECK(sameBits(blip->m_decayTimer, 3.0f));

        // a null object does nothing
        radar->updateBlipFor(nullptr, player);
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(1));

        // the decay: 3.0 s of life; a blip whose timer goes below zero is hidden and forgotten
        radar->decayBlips(1.0f);
        CHECK(sameBits(blip->m_decayTimer, 2.0f));
        radar->decayBlips(2.0f);                               // exactly 0.0 stays (the test is `>= 0`)
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(1));
        radar->decayBlips(0.5f);
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(0));
        CHECK(!blip->m_imageHead->IsVisible() && !blip->m_imageTail->IsVisible());
        CHECK_EQ(radar->getBlipCacheCount(), static_cast<size_t>(1));   // the relinquish puts the blip into the cache only when the cache holds it already: no change

        // the blip is acquired again from the cache; an empty cache makes a new blip, which is entered into the cache as well
        radar->updateBlipFor(object, player);
        CHECK(radar->findBlip(NetworkId(4001)) == blip);
        CHECK_EQ(radar->getBlipCacheCount(), static_cast<size_t>(0));

        // below the plane: the tail is placed at the plane point
        Object *const below = makeObject(4002, Vector(-200.0f, -300.0f, 500.0f));
        radar->updateBlipFor(below, player);
        SwgCuiSpaceRadarPlanar::Blip *const belowBlip = radar->findBlip(NetworkId(4002));
        CHECK(belowBlip != nullptr && belowBlip != blip);
        CHECK_EQ(radar->getBlipCacheCount(), static_cast<size_t>(1));
        if (belowBlip)
        {
            Vector bRotated(0.0f, 0.0f, 0.0f), bFlatRotated(0.0f, 0.0f, 0.0f);
            const Vector bLocal = belowBlip->m_blipvert;
            Vector bFlat(bLocal.x, 0.0f, bLocal.z);
            radar->getViewTransform().rotate_p2l(&bLocal, &bRotated, 1);
            radar->getViewTransform().rotate_p2l(&bFlat, &bFlatRotated, 1);
            UIPoint bHead(0, 0), bTail(0, 0);
            radar->getViewOffset(bRotated, bHead);
            radar->getViewOffset(bFlatRotated, bTail);
            CHECK_EQ(belowBlip->m_imageTail->GetLocation().x, bTail.x + belowBlip->m_imageHead->GetWidth() / 2);
            CHECK_EQ(belowBlip->m_imageTail->GetLocation().y, bTail.y);
        }

        // the quirk of the original: the new blip of 4002 is still in the cache, so the third object takes the SAME blip (the cache hands it out and forgets it); both ids map to it
        // and the decay loop takes the time off it once per id
        Object *const third = makeObject(4003, Vector(10.0f, 20.0f, 30.0f));
        radar->updateBlipFor(third, player);
        CHECK(radar->findBlip(NetworkId(4003)) == belowBlip);
        CHECK_EQ(radar->getBlipCacheCount(), static_cast<size_t>(0));
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(3));
        blip->m_decayTimer = 3.0f;
        belowBlip->m_decayTimer = 3.0f;
        radar->decayBlips(1.0f);
        CHECK(sameBits(blip->m_decayTimer, 2.0f));
        CHECK(sameBits(belowBlip->m_decayTimer, 1.0f));
        radar->decayBlips(1.0f);                               // 4002: 1 -> 0 stays, 4003: 0 -> -1 goes
        CHECK(radar->findBlip(NetworkId(4003)) == nullptr && radar->findBlip(NetworkId(4002)) == belowBlip);
        CHECK(radar->findBlip(NetworkId(4001)) == blip && sameBits(blip->m_decayTimer, 1.0f));
        CHECK_EQ(radar->getBlipCount(), static_cast<size_t>(2));

        delete object;
        delete below;
        delete third;
        radar->release();
    }

    void testLifecycle()
    {
        std::printf("-- activation\n");
        UIPage *page = nullptr;
        SwgCuiSpaceRadarPlanar *const radar = makeRadar(page);
        if (!radar)
            return;
        CHECK(!radar->isUpdating());
        radar->activate();
        CHECK(radar->isUpdating());
        radar->deactivate();
        CHECK(!radar->isUpdating());
        radar->release();
    }
}

void runPlanarTests()
{
    testViewMath();
    testBlipPool();
    testLifecycle();
}
