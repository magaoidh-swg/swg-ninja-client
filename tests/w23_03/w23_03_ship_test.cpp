// w23_03_ship_test -- the parts of the space radars that read the player's ship: the gauges of the second spherical radar (speed, boost, capacitor), the shield and armor arcs of both
// radars, the shield over drive effector, the world to widget conversion for the piloted ship (SpaceRadarBlip::convertToWidgetSpace) and the blip drawing
// (renderBlip) and the fly out damage flow (triggerDamageInformation, with a registered synthetic chassis) on real ShipObjects (ClientShipObjectTemplate::createObject) with synthetic pages.  The ship members that the client fills from the server's baselines
// (the shield, capacitor and engine values, the efficiencies) are set directly (the access of ShipObject.h is opened for this translation unit only).  Expectations are derived by hand
// from the behaviour of the original client.
#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>


#include <windows.h>
#include <float.h>

#include "TestHarness.h"

// everything ShipObject.h includes comes first, so that only the class ShipObject itself is compiled with open access (the access is part of the decorated name of the members of the
// other classes, which must stay as the libraries have them)
#include "AutoDeltaMap.h"
#include "AutoDeltaPackedMap.h"
#include "AutoDeltaVariableCallback.h"
#include "CachedNetworkId.h"
#include "CreatureArchive.h"
#include "CreatureObject.h"
#include "Plane.h"
#include "ShipBitArray.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentDataSource.h"
#include "ShipTimer.h"
#include "ShipWeaponStatus.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "Vector.h"

#define private public
#define protected public
#include "ShipObject.h"
#undef private
#undef protected

#include "W2303Support.h"

#include "AbstractFile.h"
#include "CellProperty.h"
#include "ClientShipObjectTemplate.h"
#include "CrcStrings.h"
#include "LocalizationManager.h"
#include "NetworkIdManager.h"
#include "ShipChassis.h"
#include "ShipChassisSlot.h"
#include "ShipChassisWritable.h"
#include "ShipComponentFlags.h"
#include "StringId.h"
#include "SwgCuiSpaceFlyOutPage.h"
#include "UIButton.h"
#include "UIText.h"
#include "Controller.h"
#include "Fatal.h"
#include "Game.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ShipChassisSlotType.h"
#include "ShipObjectExternals.h"
#include "ShipObjectInstall.h"
#include "SlotIdManager.h"
#include "SpaceRadarBlip.h"
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceRadarSpherical.h"
#include "SwgCuiSpaceRadarSpherical2.h"
#include "Transform.h"
#include "UIEllipse.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIWidget.h"

using namespace W2303Test;

namespace
{
    // ---- the environment of the ship tests (as ship_object_unit_test) ------------------------------------------------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
    MemoryProvider s_provider;

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        Object::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "ship_pilot", "");
        addSlot(slots, "ship_droid", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        Random::install(12345);
        ShipObjectInstall::installShipObject();                                    // the object factory of the ship class
    }

    ShipObject *makeShip(ClientShipObjectTemplate *&t)
    {
        t = new ClientShipObjectTemplate("object/ship/test/shared_ship.iff");
        return dynamic_cast<ShipObject *>(t->createObject());
    }

    ShipObject *g_containing = nullptr;
    ShipObject *g_piloted = nullptr;
    ShipObject *containingShip() { return g_containing; }
    ShipObject *pilotedShip() { return g_piloted; }
    float g_currentSpeed = 0.0f;
    float currentSpeed(const Controller &) { return g_currentSpeed; }

    // the radar pages (the same as w23_03_spherical_tests.cpp)
    std::string radarDoc(const char *name, bool withGauges) { return "<Page Name='root' Size='800,600'>" + radarPageXml(name, withGauges) + "</Page>"; }

    void installShipComponents(ShipObject &ship)
    {
        const int slots[] = { ShipChassisSlotType::SCST_reactor, ShipChassisSlotType::SCST_engine, ShipChassisSlotType::SCST_shield_0, ShipChassisSlotType::SCST_armor_0,
                              ShipChassisSlotType::SCST_armor_1, ShipChassisSlotType::SCST_capacitor, ShipChassisSlotType::SCST_booster };
        for (size_t i = 0; i < sizeof(slots) / sizeof(slots[0]); ++i)
            ship.clientSetComponentCrc(slots[i], 0x1000u + static_cast<uint32_t>(slots[i]));
    }

    // ---- the shield and armor arcs of both radars --------------------------------------------------------------------------------------------------------------------------
    void testArcsAndGauges()
    {
        std::printf("-- the arcs and gauges of the radars read the ship of the player\n");
        setPrecision24(true);
        ClientShipObjectTemplate *t = nullptr;
        ShipObject *const ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        installShipComponents(*ship);
        g_containing = ship;
        g_piloted = ship;
        SpaceRadarServices::setShipGetters(&containingShip, &pilotedShip);
        CHECK(SpaceRadarServices::getPlayerContainingShip() == ship && SpaceRadarServices::getPlayerPilotedShip() == ship);

        ship->m_shieldHitpointsFrontCurrent.set(60.0f);
        ship->m_shieldHitpointsFrontMaximum.set(100.0f);
        ship->m_shieldHitpointsBackCurrent.set(30.0f);
        ship->m_shieldHitpointsBackMaximum.set(50.0f);
        ship->clientSetComponentArmorHitPoints(ShipChassisSlotType::SCST_armor_0, 40.0f, 80.0f);
        ship->clientSetComponentArmorHitPoints(ShipChassisSlotType::SCST_armor_1, 5.0f, 20.0f);

        // the first radar: the arcs show the fractions and are visible
        UIPage *const page1 = loadPage(radarDoc("radarSpherical", false), "radarSpherical");
        CHECK(page1 != nullptr);
        if (!page1)
            return;
        SwgCuiSpaceRadarSpherical *const radar1 = new SwgCuiSpaceRadarSpherical(*page1);
        radar1->fetch();
        radar1->update(0.1f);
        for (size_t i = 0; i < 2; ++i)
        {
            CHECK(sameBits(radar1->getFrontShields()[i]->GetPercent(), 0.6f) && radar1->getFrontShields()[i]->IsVisible());
            CHECK(sameBits(radar1->getBackShields()[i]->GetPercent(), 0.6f) && radar1->getBackShields()[i]->IsVisible());
            CHECK(sameBits(radar1->getFrontArmor()[i]->GetPercent(), 0.5f) && radar1->getFrontArmor()[i]->IsVisible());
            CHECK(sameBits(radar1->getBackArmor()[i]->GetPercent(), 0.25f) && radar1->getBackArmor()[i]->IsVisible());
        }
        CHECK(!radar1->isShieldEffectorEnabled());
        // a shield above its maximum starts the over drive effector, back or front
        ship->m_shieldHitpointsFrontCurrent.set(120.0f);
        radar1->update(0.1f);
        CHECK(radar1->isShieldEffectorEnabled());
        CHECK(sameBits(radar1->getFrontShields()[0]->GetPercent(), 1.0f));            // clamped
        ship->m_shieldHitpointsFrontCurrent.set(100.0f);                              // equal to the maximum: not above
        radar1->update(0.1f);
        CHECK(!radar1->isShieldEffectorEnabled());
        ship->m_shieldHitpointsBackCurrent.set(60.0f);
        radar1->update(0.1f);
        CHECK(radar1->isShieldEffectorEnabled());
        ship->m_shieldHitpointsBackCurrent.set(30.0f);
        // no shield maximum: the arcs are hidden and empty, the effector off
        ship->m_shieldHitpointsFrontMaximum.set(0.0f);
        ship->m_shieldHitpointsBackMaximum.set(0.0f);
        radar1->update(0.1f);
        CHECK(!radar1->isShieldEffectorEnabled());
        CHECK(!radar1->getFrontShields()[0]->IsVisible() && sameBits(radar1->getFrontShields()[0]->GetPercent(), 0.0f));
        // a ship without the shield component reads zero in the accessors
        ship->clientSetComponentCrc(ShipChassisSlotType::SCST_shield_0, 0);
        ship->m_shieldHitpointsFrontMaximum.set(100.0f);
        CHECK(sameBits(ship->getShieldHitpointsFrontMaximum(), 0.0f));
        ship->clientSetComponentCrc(ShipChassisSlotType::SCST_shield_0, 0x1002u);
        ship->m_shieldHitpointsBackMaximum.set(50.0f);
        ship->m_shieldHitpointsFrontCurrent.set(60.0f);
        radar1->release();

        // the second radar: the same arcs, no visibility change, and the gauges
        UIPage *const page2 = loadPage(radarDoc("radarSpherical2", true), "radarSpherical2");
        CHECK(page2 != nullptr);
        if (!page2)
            return;
        SwgCuiSpaceRadarSpherical2 *const radar2 = new SwgCuiSpaceRadarSpherical2(*page2);
        radar2->fetch();
        // the engine: 50 m/s at most, the efficiency 0.5, the speed of the controller 20 m/s; the booster 10 of 40 at 0.8; the capacitor 150 of 200
        ship->setController(new Controller(ship));
        ShipObjectExternals::Hooks savedHooks = ShipObjectExternals::hooks();
        ShipObjectExternals::hooks().controllerGetCurrentSpeed = &currentSpeed;
        g_currentSpeed = 20.0f;
        ship->m_engineSpeedMaximum.set(50.0f);
        ship->m_componentEfficiencyGeneral.set(ShipChassisSlotType::SCST_engine, 0.5f);
        ship->m_boosterEnergyMaximum.set(40.0f);
        ship->m_boosterEnergyCurrent.set(10.0f);
        ship->m_componentEfficiencyGeneral.set(ShipChassisSlotType::SCST_booster, 0.8f);
        ship->m_capacitorEnergyMaximum.set(200.0f);
        ship->m_capacitorEnergyCurrent.set(150.0f);

        for (int pass = 0; pass < 2; ++pass)
        {
            setPrecision24(pass == 0);
            radar2->update(0.1f);
            CHECK(std::fabs(radar2->getFrontShields()[0]->GetPercent() - 0.6f) < 1e-6f);
            CHECK(std::fabs(radar2->getBackShields()[1]->GetPercent() - 0.6f) < 1e-6f);
            CHECK(sameBits(radar2->getFrontArmor()[0]->GetPercent(), 0.5f) && sameBits(radar2->getBackArmor()[1]->GetPercent(), 0.25f));
            // the speed bar is the fraction of the top speed, scaled to the arc of the current bar against the overdrive bar (0.5 / 0.8): 20 * 0.5 / 50 * 0.625
            CHECK(std::fabs(radar2->getSpeedCurrent()->GetPercent() - 0.2f * 0.625f) < 1e-6f);
            CHECK(std::fabs(radar2->getSpeedBoost()->GetPercent() - 0.2f) < 1e-6f);          // 10 * 0.8 / 40
            CHECK(std::fabs(radar2->getWeaponCurrent()->GetPercent() - 0.75f) < 1e-6f);      // 150 / 200 (efficiency 1)
        }
        setPrecision24(true);

        // a capacitor efficiency
        ship->m_componentEfficiencyGeneral.set(ShipChassisSlotType::SCST_capacitor, 0.5f);
        radar2->updateWeaponGauge();
        CHECK(std::fabs(radar2->getWeaponCurrent()->GetPercent() - 0.375f) < 1e-6f);
        // no maximum: empty gauges
        ship->m_capacitorEnergyMaximum.set(0.0f);
        ship->m_boosterEnergyMaximum.set(0.0f);
        ship->m_engineSpeedMaximum.set(0.0f);
        radar2->update(0.1f);
        CHECK(sameBits(radar2->getWeaponCurrent()->GetPercent(), 0.0f) && sameBits(radar2->getSpeedBoost()->GetPercent(), 0.0f) && sameBits(radar2->getSpeedCurrent()->GetPercent(), 0.0f));
        // an arc of the overdrive bar that is empty: the ratio is 0
        ship->m_engineSpeedMaximum.set(50.0f);
        radar2->getSpeedOverdrive()->SetArcEnd(0.0f);
        radar2->updateSpeedGauge();
        CHECK(sameBits(radar2->getSpeedCurrent()->GetPercent(), 0.0f));
        // a ship that is not moving
        radar2->getSpeedOverdrive()->SetArcEnd(0.8f);
        g_currentSpeed = 0.0f;
        radar2->updateSpeedGauge();
        CHECK(sameBits(radar2->getSpeedCurrent()->GetPercent(), 0.0f));
        // the shield effector as in the first radar
        ship->m_shieldHitpointsBackCurrent.set(80.0f);
        radar2->update(0.1f);
        CHECK(radar2->isShieldEffectorEnabled());
        radar2->release();

        ShipObjectExternals::hooks() = savedHooks;
        SpaceRadarServices::setShipGetters(nullptr, nullptr);
        g_containing = g_piloted = nullptr;
        delete ship;
        delete t;
    }

    // convertToWidgetSpace: the conversion for the piloted ship uses the ship's own transform
    void testConvertWrapper()
    {
        std::printf("-- convertToWidgetSpace: the view of the piloted ship, the ship that is not piloted without a camera\n");
        setPrecision24(true);
        ClientShipObjectTemplate *t = nullptr;
        ShipObject *const ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        Game::setSpaceRadarRange(2048.0f);
        UIPage *const pane = loadPage("<Page Name='pane' Size='200,100'/>", nullptr);
        CHECK(pane != nullptr);
        if (!pane)
            return;

        Transform turned;
        turned.yaw_l(1.5707964f);
        turned.move_p(Vector(1000.0f, 0.0f, 0.0f));
        ship->setTransform_o2p(turned);
        g_containing = g_piloted = ship;
        SpaceRadarServices::setShipGetters(&containingShip, &pilotedShip);

        // the piloted ship: the world position is taken into its frame
        Vector p(1100.0f, 0.0f, -100.0f);
        float distance = -1.0f;
        CHECK(SpaceRadarBlip::convertToWidgetSpace(*pane, ship, p, true, distance));
        CHECK(std::fabs(distance - 141.42136f) < 1e-3f);
        CHECK(std::fabs(p.x - 22.5f) < 1e-2f && std::fabs(p.y) < 1e-2f);
        // the same numbers as the core with the position and the transform of the ship
        Vector q(1100.0f, 0.0f, -100.0f);
        float d2 = -1.0f;
        CHECK(SpaceRadarBlip::convertToWidgetSpaceCore(pane->GetSize(), ship->getTransform_o2w().getPosition_p(), &ship->getTransform_o2w(), 2048.0f, q, true, d2));
        CHECK(sameBits(p.x, q.x) && sameBits(p.y, q.y) && sameBits(distance, d2));

        // out of range
        Vector outside(1000.0f, 0.0f, 3000.0f);
        distance = -1.0f;
        CHECK(!SpaceRadarBlip::convertToWidgetSpace(*pane, ship, outside, true, distance));
        CHECK(sameBits(distance, -1.0f));
        CHECK(SpaceRadarBlip::convertToWidgetSpace(*pane, ship, outside, false, distance));
        CHECK(std::fabs(distance - 3000.0f) < 1e-2f);

        // another ship is piloted: this one needs the camera of the game, and there is none in the test: false, the distance is stored
        ClientShipObjectTemplate *t2 = nullptr;
        ShipObject *const other = makeShip(t2);
        g_piloted = other;
        Vector r(1100.0f, 0.0f, -100.0f);
        distance = -1.0f;
        CHECK(!SpaceRadarBlip::convertToWidgetSpace(*pane, ship, r, true, distance));
        CHECK(std::fabs(distance - 141.42136f) < 1e-3f);
        CHECK(sameBits(r.x, 1100.0f));

        SpaceRadarServices::setShipGetters(nullptr, nullptr);
        g_containing = g_piloted = nullptr;
        delete other;
        delete t2;
        delete ship;
        delete t;
    }

    // renderBlip
    void testRenderBlip()
    {
        std::printf("-- renderBlip: the size by distance, the multipliers, the clamp 3 .. 19, the canvas state\n");
        setPrecision24(true);
        ClientShipObjectTemplate *t = nullptr;
        ShipObject *const ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        Game::setSpaceRadarRange(2048.0f);
        g_containing = g_piloted = ship;
        SpaceRadarServices::setShipGetters(&containingShip, &pilotedShip);                 // the ship is at the origin looking down +z

        UIPage *const pane = loadPage("<Page Name='pane' Size='200,100'/>", nullptr);
        CHECK(pane != nullptr);
        if (!pane)
            return;
        TestCanvas canvas;
        const UIColor red(255, 0, 0, 255);
        RecordingImage *const blip = new RecordingImage;
        blip->Attach(nullptr);

        struct Case
        {
            Vector position;
            bool blinkEnabled, waypoint, bracket, blinking, large;
            long width;            // the expected width and height
            long x, y;             // the expected translation
        };
        // straight ahead the position is the corner of the radius: (90, -45) for a 200 x 100 pane; the width is ((3 - 7) * distance / 2048 + 7) * factors, truncated and clamped
        const Case cases[] = {
            { Vector(0.0f, 0.0f, 1024.0f), false, false, false, false, false, 5, (200 - 5) / 2 + 90, (100 - 5) / 2 - 45 },        // 5.0
            { Vector(0.0f, 0.0f, 1024.0f), false, true, false, false, false, 10, (200 - 10) / 2 + 90, (100 - 10) / 2 - 45 },      // a waypoint: x 2
            { Vector(0.0f, 0.0f, 1024.0f), false, false, true, false, false, 10, (200 - 10) / 2 + 90, (100 - 10) / 2 - 45 },      // a bracket: x 2
            { Vector(0.0f, 0.0f, 1024.0f), false, true, true, false, false, 19, (200 - 19) / 2 + 90, (100 - 19) / 2 - 45 },       // 20 -> 19
            { Vector(0.0f, 0.0f, 1024.0f), true, false, false, true, false, 10, (200 - 10) / 2 + 90, (100 - 10) / 2 - 45 },       // blinking, the blink state on: x 2
            { Vector(0.0f, 0.0f, 1024.0f), false, false, false, true, false, 5, (200 - 5) / 2 + 90, (100 - 5) / 2 - 45 },         // blinking, off: x 1
            { Vector(0.0f, 0.0f, 1024.0f), true, false, false, false, false, 5, (200 - 5) / 2 + 90, (100 - 5) / 2 - 45 },        // not blinking: the blink state is ignored
            { Vector(0.0f, 0.0f, 1024.0f), false, false, false, false, true, 10, (200 - 10) / 2 + 90, (100 - 10) / 2 - 45 },      // a large ship: x 2 after the clamp
            { Vector(0.0f, 0.0f, 100.0f), false, false, false, false, false, 6, (200 - 6) / 2 + 90, (100 - 6) / 2 - 45 },          // 6.8 -> 6
            { Vector(0.0f, 0.0f, 2048.0f), false, false, false, false, false, 3, (200 - 3) / 2 + 90, (100 - 3) / 2 - 45 },        // the edge of the range: 3
            { Vector(0.0f, 0.0f, 1.0f), false, false, false, false, false, 6, (200 - 6) / 2 + 90, (100 - 6) / 2 - 45 },           // 6.998 -> 6
            { Vector(0.0f, 0.0f, 0.0f), false, false, false, false, false, 7, (200 - 7) / 2 + 90, (100 - 7) / 2 - 45 },           // at the ship: 7 (the distance 0 is not > z 0)
            { Vector(0.0f, 0.0f, 1024.0f), true, true, true, true, true, 38, (200 - 38) / 2 + 90, (100 - 38) / 2 - 45 },          // everything: 20 * 2 -> 19, large: 38
            { Vector(0.0f, 0.0f, 1800.0f), false, true, false, false, false, 6, (200 - 6) / 2 + 90, (100 - 6) / 2 - 45 },        // 3.49 * 2 = 6.98 -> 6
            { Vector(0.0f, 0.0f, 2000.0f), false, true, false, true, false, 6, (200 - 6) / 2 + 90, (100 - 6) / 2 - 45 },          // 3.09 * 2 -> 6, blinking off
            { Vector(0.0f, 0.0f, 2000.0f), true, true, false, true, false, 12, (200 - 12) / 2 + 90, (100 - 12) / 2 - 45 },        // 6 * 2 (the blink state on) = 12
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            const Case &c = cases[i];
            blip->draws.clear();
            blip->sizes.clear();
            canvas.SetColor(UIColor(10, 20, 30, 255));
            SpaceRadarBlip::renderBlip(*pane, c.blinkEnabled, ship, canvas, c.position, 5.0f, *blip, red, false, c.waypoint, c.bracket, false, c.blinking, c.large);
            CHECK_EQ(blip->draws.size(), static_cast<size_t>(1));
            if (blip->draws.size() != 1)
            {
                std::printf("   case %zu\n", i);
                continue;
            }
            const RecordingImage::Draw &d = blip->draws[0];
            const bool ok = d.size.x == c.width && d.size.y == c.width && d.translationX == c.x && d.translationY == c.y;
            CHECK(ok);
            if (!ok)
                std::printf("   case %zu: size %ld x %ld (expected %ld) translation %d,%d (expected %ld,%ld)\n", i, d.size.x, d.size.y, c.width, d.translationX, d.translationY, c.x, c.y);
            // the colour is the one given, modulated by the tint of the image (white); the canvas is back to what it was
            CHECK(d.r == 255 && d.g == 0 && d.b == 0);
            CHECK(canvas.GetColor().r == 10 && canvas.GetColor().g == 20 && canvas.GetColor().b == 30);
            CHECK(canvas.GetCurrentState().Translation.x == 0 && canvas.GetCurrentState().Translation.y == 0);
        }

        // the tint of the blip image multiplies the colour (UICanvas::ModifyColor, a truncating float product): 255 * 128 / 255 = 128 (127 when the float product falls short), 200 * 255 / 255 = 200, 255 * 0 = 0
        blip->SetBackgroundTint(UIColor(128, 255, 0, 255));
        blip->draws.clear();
        SpaceRadarBlip::renderBlip(*pane, false, ship, canvas, Vector(0.0f, 0.0f, 1024.0f), 5.0f, *blip, UIColor(255, 200, 255, 255), false, false, false, false, false, false);
        CHECK(blip->draws.size() == 1 && (blip->draws[0].r == 127 || blip->draws[0].r == 128) && blip->draws[0].g == 200 && blip->draws[0].b == 0);
        blip->SetBackgroundTint(UIColor(255, 255, 255, 255));

        // out of the range: nothing is drawn and the canvas is untouched
        blip->draws.clear();
        canvas.SetColor(UIColor(1, 2, 3, 255));
        SpaceRadarBlip::renderBlip(*pane, false, ship, canvas, Vector(0.0f, 0.0f, 2049.0f), 5.0f, *blip, red, false, false, false, false, false, false);
        CHECK(blip->draws.empty());
        CHECK(canvas.GetColor().r == 1 && canvas.GetColor().g == 2 && canvas.GetColor().b == 3);

        // a position off to the side: the pixel offset follows the conversion (45 degrees to the right of a 200 x 100 pane: x + 22.5)
        blip->draws.clear();
        SpaceRadarBlip::renderBlip(*pane, false, ship, canvas, Vector(50.0f, 0.0f, 50.0f), 5.0f, *blip, red, false, false, false, false, false, false);
        CHECK(blip->draws.size() == 1);
        if (blip->draws.size() == 1)
        {
            // 70.7 m: width 6.86 -> 6; x = (200 - 6) / 2 + 22 = 119 (UIFtol truncates 22.5), y = (100 - 6) / 2 + 0 = 47
            CHECK(blip->draws[0].size.x == 6);
            CHECK(blip->draws[0].translationX == 97 + 22 && blip->draws[0].translationY == 47);
        }

        blip->Detach(nullptr);
        SpaceRadarServices::setShipGetters(nullptr, nullptr);
        g_containing = g_piloted = nullptr;
        delete ship;
        delete t;
    }

    // triggerDamageInformation, the fly out tabs of the components of the player's ship.
    // Expectations from the original: a slot whose button shows a tab is skipped (the multiset); the first look only records the fraction and the flags;
    // later looks need a refresh or forceUpdateAll; a damage move must exceed 0.001 of the fraction, a repair 0.1 (fld hp; fcomp old; test ah, 5; jp); a flag change shows a text
    // only for a desired new flag and only when the OLD flags carry one of the bits, tested in the order 1, 8, 4, 2 (`test cl, 1` .. on the old flags), the text
    // telling the new state of that bit; the refresh flag becomes damage update && component update.
    const char *const kDamageFlyOutDoc =
        "<Page Name='root' Size='800,600'><Page Name='FlyOut' Size='300,200'>"
        "<Data Name='CodeData' popOut='popOut' buttonArmor='buttonArmor' buttonCapacitor='buttonCapacitor' buttonEngine='buttonEngine' buttonWeapon='buttonWeapon' "
        "buttonShield='buttonShield' buttonReactor='buttonReactor'/>"
        "<Button Name='buttonArmor' Location='10,20' Size='20,20'/><Button Name='buttonCapacitor' Location='40,20' Size='20,20'/>"
        "<Button Name='buttonEngine' Location='70,20' Size='20,20'/><Button Name='buttonWeapon' Location='100,20' Size='20,20'/>"
        "<Button Name='buttonShield' Location='130,20' Size='20,20'/><Button Name='buttonReactor' Location='160,20' Size='20,20'/>"
        "<Page Name='popOut' Size='100,30'><Data Name='CodeData' text='text' percent='percent' component='component'/>"
        "<Text Name='text'/><Text Name='percent'/><Text Name='component'/></Page>"
        "</Page></Page>";

    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    bool names(const std::string &text, const char *key) { return text.find(key) != std::string::npos; }

    std::string tabPercent(int slot)
    {
        SwgCuiSpaceFlyOutPageNamespace::FlyOutTab *const tab = SwgCuiSpaceFlyOutPageNamespace::findTab(slot);
        return tab && tab->getPercent() ? N(tab->getPercent()->GetLocalText().empty() ? tab->getPercent()->GetText() : tab->getPercent()->GetLocalText()) : std::string("<no tab>");
    }

    std::string tabText(int slot)
    {
        SwgCuiSpaceFlyOutPageNamespace::FlyOutTab *const tab = SwgCuiSpaceFlyOutPageNamespace::findTab(slot);
        return tab && tab->getText() ? N(tab->getText()->GetLocalText().empty() ? tab->getText()->GetText() : tab->getText()->GetLocalText()) : std::string("<no tab>");
    }

    void testDamageFlow()
    {
        std::printf("-- triggerDamageInformation: the tabs of the components of the player's ship\n");
        using namespace SwgCuiSpaceFlyOutPageNamespace;
        setPrecision24(true);

        // every string table is missing: StringId::localize gives "[table]:name", which names the text the page chose
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }

        // the chassis of the ship (findShipChassisByCrc); without ship_chassis.iff the install only warns
        ShipChassis::install();
        ShipChassisWritable *const chassis = new ShipChassisWritable;
        CHECK(chassis->setName(TemporaryCrcString("w23_03_flyout_chassis", true)));
        chassis->addSlot(ShipChassisSlot(ShipChassisSlotType::SCST_reactor, "", 1, true));
        chassis->addSlot(ShipChassisSlot(ShipChassisSlotType::SCST_engine, "", 1, true));
        chassis->addSlot(ShipChassisSlot(ShipChassisSlotType::SCST_weapon_0, "", 1, true));
        CHECK(chassis->addChassis(true));
        CHECK(ShipChassis::findShipChassisByCrc(chassis->getCrc()) == chassis);

        ClientShipObjectTemplate *t = nullptr;
        ShipObject *const ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        ship->setNetworkId(NetworkId(static_cast<int64_t>(42420)));
        NetworkIdManager::addObject(*ship);                                                  // the page keeps the ship as a CachedNetworkId
        ship->endBaselines();                                                                // ClientObject::isInitialized (vtable +4)
        ship->m_chassisType.set(chassis->getCrc());
        const int reactor = ShipChassisSlotType::SCST_reactor, engine = ShipChassisSlotType::SCST_engine, weapon = ShipChassisSlotType::SCST_weapon_0;
        ship->clientSetComponentCrc(reactor, 0x2000u);
        ship->clientSetComponentCrc(engine, 0x2001u);
        ship->clientSetComponentCrc(weapon, 0x200cu);
        ship->m_componentNames.set(reactor, W("Reactor Mk1"));
        ship->m_componentNames.set(engine, W("Engine Mk2"));
        ship->m_componentNames.set(weapon, W("Blaster"));
        CHECK(ship->clientSetComponentHitPoints(reactor, 100.0f, 100.0f));
        CHECK(ship->clientSetComponentHitPoints(engine, 1024.0f, 1024.0f));
        CHECK(ship->clientSetComponentHitPoints(weapon, 25.0f, 100.0f));
        g_containing = g_piloted = ship;
        SpaceRadarServices::setShipGetters(&containingShip, &pilotedShip);

        clearStaticStateForTest();
        UIPage *const page = loadPage(kDamageFlyOutDoc, "FlyOut");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceFlyOutPage *const flyOut = new SwgCuiSpaceFlyOutPage(*page);
        flyOut->fetch();

        // 1. the first look records the fraction and the flags of every installed slot that has a page, and shows nothing
        triggerDamageInformation(page, true);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK(getComponentInfo(reactor).m_isInitialized && sameBits(getComponentInfo(reactor).m_damage, 1.0f) && getComponentInfo(reactor).m_flags == 0);
        CHECK(getComponentInfo(engine).m_isInitialized && sameBits(getComponentInfo(engine).m_damage, 1.0f) && !getComponentInfo(engine).m_refreshInfo);
        CHECK(getComponentInfo(weapon).m_isInitialized && sameBits(getComponentInfo(weapon).m_damage, 0.25f));
        CHECK(!getComponentInfo(ShipChassisSlotType::SCST_shield_0).m_isInitialized);       // a page but no component
        CHECK(!getComponentInfo(ShipChassisSlotType::SCST_booster).m_isInitialized);        // a component would need a page (7 has none)

        // 2. without a refresh and without forceUpdateAll a change is not looked at
        ship->clientSetComponentHitPoints(engine, 512.0f, 1024.0f);
        triggerDamageInformation(page, false);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK(sameBits(getComponentInfo(engine).m_damage, 1.0f));

        // 3. forced: the damage 1.0 -> 0.5 shows a tab with the percentage, the component name and the (empty) localized slot name
        triggerDamageInformation(page, true);
        CHECK_EQ(getTabCount(), static_cast<size_t>(1));
        CHECK_EQ(tabPercent(engine), std::string("50%"));
        CHECK_EQ(tabText(engine), std::string("Engine Mk2"));
        CHECK(sameBits(getComponentInfo(engine).m_damage, 0.5f) && !getComponentInfo(engine).m_refreshInfo);
        CHECK_EQ(getVisibleButtonCount(), static_cast<size_t>(1));

        // 4. while the tab shows, its button keeps the slot out (the next damage is not looked at)
        ship->clientSetComponentHitPoints(engine, 256.0f, 1024.0f);
        triggerDamageInformation(page, true);
        CHECK(sameBits(getComponentInfo(engine).m_damage, 0.5f));
        CHECK_EQ(tabPercent(engine), std::string("50%"));

        // 5. damage below the threshold 0.001: 0.5 -> 0.49951171875 is no change; 0.5 -> 0.498046875 is (49.8 -> "49%")
        deleteTabs();
        ship->clientSetComponentHitPoints(engine, 511.5f, 1024.0f);
        triggerDamageInformation(page, true);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK(sameBits(getComponentInfo(engine).m_damage, 0.5f));
        ship->clientSetComponentHitPoints(engine, 510.0f, 1024.0f);
        triggerDamageInformation(page, true);
        CHECK_EQ(tabPercent(engine), std::string("49%"));
        CHECK(sameBits(getComponentInfo(engine).m_damage, 0.498046875f));

        // 6. a repair has to move the fraction by more than 0.1: +0.0996 is no change, +0.1035 is (60.16 -> "60%")
        deleteTabs();
        ship->clientSetComponentHitPoints(engine, 612.0f, 1024.0f);
        triggerDamageInformation(page, true);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK(sameBits(getComponentInfo(engine).m_damage, 0.498046875f));
        ship->clientSetComponentHitPoints(engine, 616.0f, 1024.0f);
        triggerDamageInformation(page, true);
        CHECK_EQ(tabPercent(engine), std::string("60%"));
        CHECK(sameBits(getComponentInfo(engine).m_damage, 0.6015625f));
        deleteTabs();

        // 7. a flag the old flags do not carry shows no text (none of the old bits 1, 8, 4, 2 is set); the flags are taken over
        ship->clientSetComponentFlags(reactor, ShipComponentFlags::F_disabled);
        triggerDamageInformation(page, true);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK_EQ(getComponentInfo(reactor).m_flags, static_cast<int>(ShipComponentFlags::F_disabled));

        // 8. disabled -> active: the old "disabled" bit decides the branch, the new state of that bit is off: "enabled"; the flags become the new ones
        ship->clientSetComponentFlags(reactor, ShipComponentFlags::F_active);
        triggerDamageInformation(page, true);
        CHECK_EQ(getTabCount(), static_cast<size_t>(1));
        CHECK_EQ(tabPercent(reactor), N(StringId("ui_spacehud", "component_enabled").localize()));
        CHECK(names(tabPercent(reactor), "component_enabled"));
        CHECK_EQ(tabText(reactor), std::string("Reactor Mk1"));
        CHECK_EQ(getComponentInfo(reactor).m_flags, static_cast<int>(ShipComponentFlags::F_active));
        CHECK(!getComponentInfo(reactor).m_refreshInfo);                                     // no damage update with it
        deleteTabs();

        // 9. active -> active | low power: the "active" branch (old bit 4) and the new bit 4 is on: "active"
        ship->clientSetComponentFlags(reactor, ShipComponentFlags::F_active | ShipComponentFlags::F_lowPower);
        triggerDamageInformation(page, true);
        CHECK_EQ(tabPercent(reactor), N(StringId("ui_spacehud", "component_active").localize()));
        CHECK(names(tabPercent(reactor), "component_active"));
        CHECK_EQ(getComponentInfo(reactor).m_flags, static_cast<int>(ShipComponentFlags::F_active | ShipComponentFlags::F_lowPower));
        deleteTabs();

        // 10. a flag change to no desired flag is a plain damage look; together with a damage move the refresh flag of a flag text is set, and the next look (no force) runs
        ship->clientSetComponentFlags(reactor, 0);
        triggerDamageInformation(page, true);
        CHECK_EQ(getTabCount(), static_cast<size_t>(0));
        CHECK_EQ(getComponentInfo(reactor).m_flags, static_cast<int>(ShipComponentFlags::F_active | ShipComponentFlags::F_lowPower));   // not taken over
        ship->clientSetComponentFlags(reactor, ShipComponentFlags::F_demolished);
        ship->clientSetComponentHitPoints(reactor, 50.0f, 100.0f);
        triggerDamageInformation(page, true);
        CHECK_EQ(tabPercent(reactor), N(StringId("ui_spacehud", "component_inactive").localize()));       // old bit 4, the new bit 4 is off
        CHECK(names(tabPercent(reactor), "component_inactive"));
        CHECK(getComponentInfo(reactor).m_refreshInfo);                                      // damage update (1.0 -> 0.5) && component update
        CHECK(sameBits(getComponentInfo(reactor).m_damage, 1.0f));                            // the flag branch does not store the fraction
        // the refresh: the tab is deleted first, then the slot is looked at without force (flags equal now: the damage 1.0 -> 0.5 shows the percentage)
        triggerDamageInformation(page, false);
        CHECK_EQ(tabPercent(reactor), std::string("50%"));
        CHECK(sameBits(getComponentInfo(reactor).m_damage, 0.5f) && !getComponentInfo(reactor).m_refreshInfo);

        flyOut->release();
        clearStaticStateForTest();
        SpaceRadarServices::setShipGetters(nullptr, nullptr);
        g_containing = g_piloted = nullptr;
        NetworkIdManager::removeObject(*ship);
        delete ship;
        delete t;
        chassis->removeChassis();
        delete chassis;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    try
    {
        testArcsAndGauges();
        testConvertWrapper();
        testRenderBlip();
        testDamageFlow();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
    std::printf("w23_03_ship_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
