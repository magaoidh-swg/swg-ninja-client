// w23_02_space_hud_unit_test -- the space HUD screens on synthetic pages through a fake SpaceHud::Host, with expectations derived by hand from the
// behaviour of the original client:
//   * CuiArcGuage: the epsilon setters, the arc layout of updateArc (gauge percent + 0.005, overdrive, tick +- 0.0075), the text (ftol of scale * value)
//   * SwgCuiShipReticle: the reticle selection (clamped, the preference callback), the speed / capacitor / booster gauges, docking and the third person flag
//   * SwgCuiSpaceMissileCount: the launcher choice (two missile launchers, one countermeasure launcher), the ammunition texts, activate / deactivate
//   * CuiShipInfo / CuiShipSelfInfo / CuiShipTargetInfo: the formats and the lines of a piloted ship
//   * SwgCuiStatusSpace: the ship values (shield / armour / system / chassis / component percentages), the distance prefix, the condition widgets
//   * SwgCuiHudActionSpace: the booster, target lock, autopilot, station + comm and weapon group actions and the base router
//   * SpaceTargetBracketOverlay: the vertex counts and writers, the bracket record, the arrow clip, the colours, the blink
//   * the SpaceHud host registry and the UNIMPLEMENTED reports of the default host
#include "TestHarness.h"
#include "W2302Support.h"
#include "CrashTrace.h"

#include "CuiArcGuage.h"
#include "CuiMediatorFactory.h"
#include "CuiShipInfo.h"
#include "Fatal.h"
#include "Rectangle2d.h"
#include "SpaceTargetBracketOverlay.h"
#include "SwgCuiHudActionSpace.h"
#include "SwgCuiShipReticle.h"
#include "SwgCuiSpaceMissileCount.h"
#include "SwgCuiStatusSpace.h"
#include "SwgCuiToolbarHost.h"
#include "UnicodeUtils.h"
#include "Vector2d.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>

using namespace W2302;

namespace
{
    bool approx(float a, float b, float eps = 1e-6f) { return std::fabs(a - b) <= eps; }

    // ======================================================================================================================================================
    void testArcGauge()
    {
        std::printf("-- CuiArcGuage\n");
        CHECK(!CuiArcGuage::valueChanges(1.0f, 1.0f));
        CHECK(!CuiArcGuage::valueChanges(1.0f, 1.000001f));
        CHECK(CuiArcGuage::valueChanges(1.0f, 1.0001f));
        CHECK(CuiArcGuage::valueChanges(1.0f, 0.9999f));
        CHECK(CuiArcGuage::valueChanges(1.0f, std::nanf("")));
        CHECK_EQ(CuiArcGuage::computeTextValue(10.0f, 12.39f), 123);
        CHECK_EQ(CuiArcGuage::computeTextValue(1.0f, -0.5f), 0);
        CHECK(approx(CuiArcGuage::getTickHalfWidth(), 0.0075f));

        CuiArcGuage::ArcLayout l;
        CuiArcGuage::computeLayout(50.0f, 100.0f, 75.0f, true, 0.1f, 0.9f, l);
        CHECK(approx(l.gaugePercent, 0.505f));
        CHECK(!l.overdriveVisible);
        CHECK(approx(l.overdrivePercent, 0.495f));
        CHECK(approx(l.tickBegin, 0.6925f, 1e-5f));
        CHECK(approx(l.tickEnd, 0.7075f, 1e-5f));
        // above the maximum: the gauge runs against the value, the excess is the overdrive
        CuiArcGuage::computeLayout(150.0f, 100.0f, 0.0f, false, 0.0f, 1.0f, l);
        CHECK(approx(l.gaugePercent, 100.0f / 150.0f + 0.005f, 1e-6f));
        CHECK(l.overdriveVisible);
        CHECK(approx(l.overdrivePercent, 1.0f - (100.0f / 150.0f + 0.005f), 1e-6f));
        CHECK(l.tickBegin == 0.0f && l.tickEnd == 0.0f);
        // a zero maximum and a negative value: the empty gauge plus the bias
        CuiArcGuage::computeLayout(5.0f, 0.0f, 1.0f, true, 0.0f, 1.0f, l);
        CHECK(approx(l.gaugePercent, 0.005f));                                     // 5 > 0: the gauge runs against 5 and is filled with the maximum 0
        CHECK(l.overdriveVisible);
        CuiArcGuage::computeLayout(-3.0f, 10.0f, 1.0f, true, 0.0f, 1.0f, l);
        CHECK(approx(l.gaugePercent, 0.005f));

        // the mediator on a page
        const std::string doc = "<Page Name='root' Size='800,600'>" + gaugeXml("gauge") + "</Page>";
        UIPage *const page = loadPage(doc, "gauge");
        CHECK(page != nullptr);
        if (!page)
            return;
        CuiArcGuage *gauge = new CuiArcGuage(*page);
        gauge->fetch();
        CHECK(gauge->getGauge() && gauge->getOverdrive() && gauge->getTick() && gauge->getOverlay() && gauge->getText());
        gauge->activate();
        CHECK(gauge->isDirty());
        gauge->setMaxValue(200.0f);
        gauge->setValue(50.0f);
        gauge->setTickValue(100.0f);
        gauge->setTextScale(10.0f);
        gauge->update(0.0f);                                                     // a zero frame time leaves the widgets alone
        CHECK(approx(gauge->getGauge()->GetPercent(), 1.0f));
        CHECK(gauge->isDirty());
        gauge->update(0.1f);
        CHECK(!gauge->isDirty());
        CHECK(approx(gauge->getGauge()->GetPercent(), 0.255f));
        CHECK(!gauge->getOverdrive()->IsVisible());
        CHECK(gauge->getTick()->IsVisible());
        CHECK(approx(gauge->getTick()->GetArcBegin(), 0.5f * 0.8f + 0.1f - 0.0075f, 1e-5f));
        CHECK(approx(gauge->getTick()->GetArcEnd(), 0.5f * 0.8f + 0.1f + 0.0075f, 1e-5f));
        CHECK_STR(N(gauge->getText()->GetText()).c_str(), "500");
        gauge->setValue(300.0f);
        gauge->setShowTick(false);
        gauge->update(0.1f);
        CHECK(gauge->getOverdrive()->IsVisible());
        CHECK(approx(gauge->getOverdrive()->GetArcBegin(), 0.9f) && approx(gauge->getOverdrive()->GetArcEnd(), 0.1f));
        CHECK(!gauge->getTick()->IsVisible());
        CHECK_STR(N(gauge->getText()->GetText()).c_str(), "3000");
        // an unchanged value keeps the gauge clean: the text is not rewritten
        gauge->getText()->SetText(W("x"));
        gauge->setValue(300.000001f);
        gauge->update(0.1f);
        CHECK_STR(N(gauge->getText()->GetText()).c_str(), "x");
        gauge->deactivate();
        gauge->release();
        collect();
    }

    // ======================================================================================================================================================
    struct World
    {
        FakeHost host;
        FakeObject *player;
        FakeObject *ship;
        World()
        {
            player = host.add(100, "Pilot Pete");
            player->isCreature = true;
            player->isPlayerCharacter = true;
            ship = host.add(200, "X-Wing");
            ship->isShip = true;
            player->containingShip = ship;
            player->station = 1;
            ship->pilot = player;
            host.player = player;
            host.creature = player;
            host.pilotedShip = ship;
            host.containingShip = ship;
            SpaceHud::setHost(&host);
        }
        ~World() { SpaceHud::setHost(nullptr); }
    };

    void testReticle()
    {
        std::printf("-- SwgCuiShipReticle\n");
        World w;
        FakeObject &s = *w.ship;
        Component engine;
        engine.efficiency = 0.5f;
        s.slots[SpaceHud::kSlotEngine] = engine;
        Component capacitor;
        s.slots[SpaceHud::kSlotCapacitor] = capacitor;
        s.speedModifier = 2.0f;
        s.engineSpeedMaximum = 40.0f;
        s.currentSpeed = 25.0f;
        s.throttle = 0.75f;
        s.capacitor = 300.0f;
        s.capacitorMax = 500.0f;
        s.booster = 80.0f;
        s.boosterMax = 100.0f;
        w.host.reticleSelect = 7;                                                // clamped to the last reticle

        const std::string doc = "<Page Name='root' Size='800,600'><Page Name='reticle' Size='200,200'>"
                                "<Data Name='CodeData' SpeedGauge='speed' WeaponGauge='weapon' BoosterGauge='booster' Reticles='reticles'/>" +
                                gaugeXml("speed") + gaugeXml("weapon") + gaugeXml("booster") +
                                "<Page Name='reticles' Size='64,64'><Image Name='r0' Size='64,64'/><Image Name='r1' Size='64,64'/><Text Name='notAnImage' Size='4,4'/>"
                                "<Image Name='r2' Size='64,64'/></Page></Page></Page>";
        UIPage *const page = loadPage(doc, "reticle");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiShipReticle *reticle = new SwgCuiShipReticle(*page);
        reticle->fetch();
        CHECK(reticle->getSpeedGauge() && reticle->getWeaponGauge() && reticle->getBoosterGauge());
        CHECK_EQ(reticle->getReticles().size(), static_cast<size_t>(3));
        CHECK(reticle->getCurrentReticle() == reticle->getReticles()[2]);
        CHECK(reticle->getReticles()[2]->IsVisible() && !reticle->getReticles()[0]->IsVisible());
        w.host.setReticleSelect(-4);                                             // the preference callback: negative -> the first one
        CHECK(reticle->getCurrentReticle() == reticle->getReticles()[0]);
        CHECK(reticle->getReticles()[0]->IsVisible() && !reticle->getReticles()[2]->IsVisible());
        w.host.setReticleSelect(1);
        CHECK(reticle->getCurrentReticle() == reticle->getReticles()[1]);
        reticle->setReticleVisible(false);
        CHECK(!reticle->getReticles()[1]->IsVisible());
        CHECK(approx(reticle->getSpeedGauge()->getTextScale(), 10.0f));

        reticle->activate();
        reticle->update(0.1f);
        // speed maximum = engine maximum * (modifier * efficiency) = 40 * 1 = 40, the tick is throttle * maximum = 30
        CHECK(approx(reticle->getSpeedGauge()->getMaxValue(), 40.0f));
        CHECK(approx(reticle->getSpeedGauge()->getValue(), 25.0f));
        CHECK(approx(reticle->getSpeedGauge()->getTickValue(), 30.0f));
        CHECK(approx(reticle->getWeaponGauge()->getMaxValue(), 500.0f));
        CHECK(approx(reticle->getWeaponGauge()->getValue(), 300.0f));
        CHECK(approx(reticle->getWeaponGauge()->getTickValue(), 300.0f));
        CHECK(!reticle->getBoosterGauge()->getPage().IsVisible());              // no booster installed
        CHECK(page->IsVisible());
        // a booster at 50 % efficiency, a demolished capacitor, no throttle controller
        Component booster;
        booster.efficiency = 0.5f;
        s.slots[SpaceHud::kSlotBooster] = booster;
        s.slots[SpaceHud::kSlotCapacitor].demolished = true;
        s.hasController = false;
        reticle->update(0.1f);
        CHECK(reticle->getBoosterGauge()->getPage().IsVisible());
        CHECK(approx(reticle->getBoosterGauge()->getValue(), 40.0f));
        CHECK(approx(reticle->getBoosterGauge()->getTickValue(), 80.0f));
        CHECK(approx(reticle->getBoosterGauge()->getMaxValue(), 100.0f));
        CHECK(approx(reticle->getWeaponGauge()->getMaxValue(), 0.0f) && approx(reticle->getWeaponGauge()->getValue(), 0.0f));
        CHECK(approx(reticle->getSpeedGauge()->getTickValue(), 0.0f));
        // docking hides the reticle page; the third person flag hides it with the free camera
        s.condition = SpaceHud::kConditionDocking;
        reticle->update(0.1f);
        CHECK(!page->IsVisible());
        s.condition = 0;
        w.host.freeCamera = true;
        reticle->update(0.1f);
        CHECK(page->IsVisible());
        SwgCuiShipReticle::getDisableReticleInThirdPerson() = true;
        reticle->update(0.1f);
        CHECK(!page->IsVisible());
        SwgCuiShipReticle::getDisableReticleInThirdPerson() = false;
        reticle->deactivate();
        reticle->release();
        collect();
        CHECK(w.host.reticleCallbacks.empty());                                  // the destructor detached the preference callback
    }

    // ======================================================================================================================================================
    void testMissileCount()
    {
        std::printf("-- SwgCuiSpaceMissileCount\n");
        World w;
        FakeObject &s = *w.ship;
        Component gun;
        gun.crc = 0x0500;                                                        // an energy weapon
        s.slots[12] = gun;
        Component missile;
        missile.crc = 0x1001;
        missile.ammo = 6;
        s.slots[13] = missile;
        Component counter;
        counter.crc = 0x2002;
        counter.ammo = 30;
        s.slots[14] = counter;
        Component missile2;
        missile2.crc = 0x1003;
        missile2.ammo = 2;
        s.slots[16] = missile2;
        Component missile3;
        missile3.crc = 0x1004;
        missile3.ammo = 9;
        s.slots[17] = missile3;
        int m1 = 0, m2 = 0, cm = 0;
        SwgCuiSpaceMissileCount::findLaunchers(&s, m1, m2, cm);
        CHECK_EQ(m1, 13);
        CHECK_EQ(m2, 16);
        CHECK_EQ(cm, 14);

        const char *const doc = "<Page Name='root' Size='800,600'><Page Name='missiles' Size='200,60'>"
                                "<Data Name='CodeData' namemissilelaunch1='n1' valuem1='v1' namemissilelaunch2='n2' valuem2='v2' namecountermeasures='n3' "
                                "valuecountermeasures='v3'/><Text Name='n1' Size='50,20'/><Text Name='v1' Size='50,20'/><Text Name='n2' Size='50,20'/>"
                                "<Text Name='v2' Size='50,20'/><Text Name='n3' Size='50,20'/><Text Name='v3' Size='50,20'/></Page></Page>";
        UIPage *const page = loadPage(doc, "missiles");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSpaceMissileCount *count = new SwgCuiSpaceMissileCount(*page);
        count->fetch();
        for (int i = 0; i < 3; ++i)
            CHECK(count->getName(i) && count->getValue(i) && !count->getName(i)->IsVisible() && !count->getValue(i)->IsVisible());
        CHECK(!count->isActive());
        count->update(0.1f);
        CHECK(count->isActive());
        CHECK_STR(N(count->getValue(0)->GetLocalText()).c_str(), "6");
        CHECK_STR(N(count->getValue(1)->GetLocalText()).c_str(), "2");
        CHECK_STR(N(count->getValue(2)->GetLocalText()).c_str(), "30");
        CHECK(count->getName(0)->IsVisible() && count->getValue(2)->IsVisible());
        // without launchers the texts hide and the window deactivates
        s.slots.erase(13);
        s.slots.erase(14);
        s.slots.erase(16);
        s.slots.erase(17);
        count->update(0.1f);
        CHECK(!count->isActive());
        CHECK(!count->getName(0)->IsVisible() && !count->getValue(1)->IsVisible() && !count->getName(2)->IsVisible());
        count->release();
        collect();
    }

    // ======================================================================================================================================================
    void testShipInfo()
    {
        std::printf("-- CuiShipInfo\n");
        // the formats (the literal widths spelled out: %7.2f, %3d, %2d, %5.1f)
        const std::string hpPrefix = std::string("HP:") + std::string(11, ' ');
        CHECK_STR(CuiShipInfo::formatPair("HP:           %7.2f / %7.2f", 100.5f, 200.0f).c_str(), (hpPrefix + " 100.50 /  200.00").c_str());
        CHECK_STR(CuiShipInfo::formatAmmo(3, 5, 10).c_str(), (std::string("AMMO [ 3]:") + std::string(9, ' ') + "  5 /  10").c_str());
        CHECK_STR(CuiShipInfo::formatRefire(2.5f, 10.0f).c_str(), (std::string("Refire: |") + std::string(2, ' ') + "*" + std::string(8, ' ') + "|   2.5").c_str());
        CHECK_STR(CuiShipInfo::formatRefire(-1.0f, 10.0f).c_str(), (std::string("Refire: |*") + std::string(10, ' ') + "|   0.0").c_str());
        CHECK_STR(CuiShipInfo::formatRefire(20.0f, 10.0f).c_str(), (std::string("Refire: |") + std::string(10, ' ') + "*|  20.0").c_str());
        CHECK_STR(CuiShipInfo::formatAcquire(true, 1.5, 2).c_str(), "ACQUIRE: -X-   1.5,  THRT: {2}");
        CHECK_STR(CuiShipInfo::formatAcquire(false, 0.0, 0).c_str(), "ACQUIRE: -o-   0.0,  THRT: {0}");

        World w;
        FakeObject &s = *w.ship;
        s.chassisHp = 750.0f;
        s.chassisHpMax = 1000.0f;
        Component armor0;
        armor0.armor = 50.0f;
        armor0.armorMax = 100.0f;
        s.slots[SpaceHud::kSlotArmor0] = armor0;
        s.shieldFront = 10.0f;
        s.shieldFrontMax = 20.0f;
        s.capacitor = 1.0f;
        s.capacitorMax = 2.0f;
        Component gun;
        gun.crc = 0x3001;
        gun.ammo = 40;
        gun.ammoMax = 100;
        s.slots[12] = gun;
        Component laser;
        laser.crc = 0x0400;
        s.slots[13] = laser;
        s.refire[0] = std::make_pair(0.5f, 1.0f);
        s.refire[1] = std::make_pair(0.0f, 0.0f);                              // no refire period: no line
        s.missileAcquisition = true;
        s.acquisitionTime = 3.5f;
        FakeObject *const enemy = w.host.add(300, "TIE");
        enemy->isShip = true;
        enemy->missileAcquisition = true;
        w.host.targetingPlayer.push_back(enemy);

        const char *const doc = "<Page Name='root' Size='800,600'><Page Name='self' Size='300,300'><Data Name='CodeData' comp='comp' textSample='comp.sample'/>"
                                "<Composite Name='comp' Size='300,300'><Text Name='sample' Size='300,20'/></Composite></Page></Page>";
        UIPage *const page = loadPage(doc, "self");
        CHECK(page != nullptr);
        if (!page)
            return;
        CuiShipSelfInfo *self = new CuiShipSelfInfo(*page);
        self->fetch();
        CHECK(self->getComposite() != nullptr);
        for (int i = 0; i < CuiShipInfo::L_count; ++i)
            CHECK(self->getLine(static_cast<CuiShipInfo::Line>(i)) != nullptr);
        self->activate();
        self->update(0.1f);
        CHECK_STR(N(self->getLine(CuiShipInfo::L_title)->GetLocalText()).c_str(), "Current Ship Info: Pilot Pete");
        CHECK_STR(N(self->getLine(CuiShipInfo::L_hp)->GetLocalText()).c_str(), (hpPrefix + " 750.00 / 1000.00").c_str());
        CHECK_STR(N(self->getLine(CuiShipInfo::L_armorFront)->GetLocalText()).c_str(), "ARMOR front:    50.00 /  100.00");
        CHECK_STR(N(self->getLine(CuiShipInfo::L_armorBack)->GetLocalText()).c_str(), (std::string(6, ' ') + "back:" + std::string(3, ' ') + "   0.00 /    0.00").c_str());
        CHECK_STR(N(self->getLine(CuiShipInfo::L_shieldFront)->GetLocalText()).c_str(), "SHIELD front:   10.00 /   20.00");
        CHECK_STR(N(self->getLine(CuiShipInfo::L_capacitor)->GetLocalText()).c_str(), (std::string("CAPACITOR:") + std::string(4, ' ') + "   1.00 /    2.00").c_str());
        CHECK_STR(N(self->getLine(CuiShipInfo::L_ammo)->GetLocalText()).c_str(), (std::string("AMMO [ 0]:") + std::string(9, ' ') + " 40 / 100").c_str());
        CHECK_STR(N(self->getLine(CuiShipInfo::L_refire)->GetLocalText()).c_str(), (std::string("Refire: |") + std::string(5, ' ') + "*" + std::string(5, ' ') + "|   0.5").c_str());
        CHECK_STR(N(self->getLine(CuiShipInfo::L_acquire)->GetLocalText()).c_str(), "ACQUIRE: -X-   3.5,  THRT: {1}");
        CHECK_EQ(self->getAmmoCount(), 1);
        CHECK_EQ(self->getRefireCount(), 1);
        CHECK(self->getLine(CuiShipInfo::L_ammo)->IsVisible() && self->getLine(CuiShipInfo::L_refire)->IsVisible());
        // a passenger: the pilot only lines are hidden
        w.player->station = 4;
        s.pilot = enemy;
        self->update(0.1f);
        CHECK(!self->getLine(CuiShipInfo::L_shieldFront)->IsVisible() && !self->getLine(CuiShipInfo::L_acquire)->IsVisible());
        CHECK(self->getLine(CuiShipInfo::L_hp)->IsVisible());
        // no station: no ship, the composite hides
        w.player->station = 0;
        self->update(0.1f);
        CHECK(!self->getComposite()->IsVisible());
        self->release();

        // the target window: the look-at target's pilot in the title, the targeted component line
        s.pilot = w.player;
        w.player->station = 1;
        FakeObject *const target = w.host.add(400, "Freighter");
        target->isShip = true;
        FakeObject *const targetPilot = w.host.add(401, "Captain Kirk");
        target->pilot = targetPilot;
        target->chassisHpMax = 10.0f;
        target->chassisHp = 5.0f;
        w.player->lookAtTarget = target->id;
        w.player->lookAtSlot = SpaceHud::kSlotEngine;
        const char *const doc2 = "<Page Name='root' Size='800,600'><Page Name='target' Size='300,300'><Data Name='CodeData' comp='comp' textSample='comp.sample'/>"
                                 "<Composite Name='comp' Size='300,300'><Text Name='sample' Size='300,20'/></Composite></Page></Page>";
        UIPage *const page2 = loadPage(doc2, "target");
        CHECK(page2 != nullptr);
        if (!page2)
            return;
        CuiShipTargetInfo *info = new CuiShipTargetInfo(*page2);
        info->fetch();
        CHECK(info->getComponentLine() != nullptr);
        info->update(0.1f);
        CHECK_STR(N(info->getLine(CuiShipInfo::L_title)->GetLocalText()).c_str(), "Target Ship Info: Captain Kirk");
        CHECK_STR(N(info->getLine(CuiShipInfo::L_hp)->GetLocalText()).c_str(), (hpPrefix + "   5.00 /   10.00").c_str());
        CHECK_STR(N(info->getComponentLine()->GetLocalText()).c_str(), "Targeted Component: [ship_slot_n:slot1]");
        CHECK(!info->getLine(CuiShipInfo::L_shieldFront)->IsVisible());          // the player is not the target's pilot
        w.player->lookAtTarget = NetworkId::cms_invalid;
        info->update(0.1f);
        CHECK_STR(N(info->getLine(CuiShipInfo::L_title)->GetLocalText()).c_str(), "Target Ship Info");
        CHECK(!info->getComposite()->IsVisible());
        info->release();
        collect();
    }

    // ======================================================================================================================================================
    void testStatusSpace()
    {
        std::printf("-- SwgCuiStatusSpace\n");
        World w;
        FakeObject *const target = w.host.add(500, "Corvette");
        target->isShip = true;
        target->shieldFront = 50.0f;
        target->shieldFrontMax = 100.0f;
        target->shieldBack = 150.0f;                                             // clamped to 1
        target->shieldBackMax = 100.0f;
        target->chassisHp = 300.0f;
        target->chassisHpMax = 400.0f;
        Component armor0;
        armor0.armor = 25.0f;
        armor0.armorMax = 100.0f;
        armor0.hp = 1000.0f;                                                     // the armour slots do not count for the system value
        armor0.hpMax = 1000.0f;
        target->slots[SpaceHud::kSlotArmor0] = armor0;
        Component reactor;
        reactor.hp = 30.0f;
        reactor.hpMax = 60.0f;
        target->slots[SpaceHud::kSlotReactor] = reactor;
        Component engine;
        engine.hp = 30.0f;
        engine.hpMax = 40.0f;
        engine.armor = 10.0f;
        engine.armorMax = 40.0f;
        target->slots[SpaceHud::kSlotEngine] = engine;
        target->condition = SpaceHud::kConditionDockable | SpaceHud::kConditionInspectable;
        target->playerControlled = true;
        target->mobileType = "corvette";
        target->difficulty = "elite";
        target->faction = "rebel";
        target->position[0] = 30.0f;
        target->position[1] = 40.0f;
        w.player->lookAtSlot = SpaceHud::kSlotEngine;

        SwgCuiStatusSpace::ShipValues v;
        SwgCuiStatusSpace::computeShipValues(target, SpaceHud::kSlotEngine, v);
        CHECK_EQ(v.shield, 75);                                                  // (0.5 + 1) / 2
        CHECK_EQ(v.armor, 12);                                                   // (0.25 + 0) / 2 = 0.125
        CHECK_EQ(v.system, 60);                                                  // (30 + 30) / (60 + 40)
        CHECK_EQ(v.chassis, 75);
        CHECK_EQ(v.component, 50);                                               // (0.25 * 40 + 0.75 * 40) / 80
        CHECK(v.hasShield && v.hasArmor && v.hasChassis);
        const float a[3] = { 0.0f, 0.0f, 0.0f };
        const float b[3] = { 3.0f, 4.0f, 12.0f };
        CHECK(std::fabs(SwgCuiStatusSpace::computeDistance(a, b) - 13.0) < 1e-9);

        const char *const doc = "<Page Name='root' Size='800,600'><Composite Name='column' Size='300,300'><Page Name='status' Size='300,100'>"
                                "<Data Name='CodeData' targetName='name' targetType='type' targetDifficulty='difficulty' shieldPercent='shield' armorPercent='armor' "
                                "systemPercent='system' chassisPercent='chassis' targetComponent='component' iconDifficulty='icon' imperialfactionimage='imperial' "
                                "rebelfactionimage='rebel' canFollow='follow' canMatch='match' canCom='com' canDock='dock' canInspect='inspect'/>"
                                "<Text Name='name' Size='100,20'/><Text Name='type' Size='100,20'/><Text Name='difficulty' Size='100,20'/><Text Name='shield' Size='50,20'/>"
                                "<Text Name='armor' Size='50,20'/><Text Name='system' Size='50,20'/><Text Name='chassis' Size='50,20'/><Text Name='component' Size='100,20'/>"
                                "<Image Name='icon' Size='16,16'/><Page Name='imperial' Size='16,16'/><Page Name='rebel' Size='16,16'/><Button Name='follow' Size='16,16'/>"
                                "<Button Name='match' Size='16,16'/><Button Name='com' Size='16,16'/><Button Name='dock' Size='16,16'/><Button Name='inspect' Size='16,16'/>"
                                "</Page></Composite></Page>";
        UIPage *const page = loadPage(doc, "column.status");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiStatusSpace *status = new SwgCuiStatusSpace(*page);
        status->fetch();
        CHECK_EQ(status->getConditionWidgets().size(), static_cast<size_t>(3));
        status->activate();
        w.host.elapsed = 10.0f;
        status->setShowDistance(true);
        status->setTargetId(target->id);
        CHECK(status->getTargetId() == target->id);
        CHECK_STR(N(status->getText(1)->GetText()).c_str(), "[space/space_mobile_type:corvette]");
        CHECK_STR(N(status->getText(2)->GetText()).c_str(), "[space/space_difficulty:elite]");
        CHECK(status->getRebelImage()->IsVisible() && !status->getImperialImage()->IsVisible());
        CHECK_STR(N(status->getText(3)->GetLocalText()).c_str(), "75%");
        CHECK_STR(N(status->getText(4)->GetLocalText()).c_str(), "12%");
        CHECK_STR(N(status->getText(5)->GetLocalText()).c_str(), "60%");
        CHECK_STR(N(status->getText(6)->GetLocalText()).c_str(), "75%");
        CHECK_STR(N(status->getText(7)->GetLocalText()).c_str(), "[ship_slot_n:slot1] 50%");
        CHECK_STR(N(status->getText(0)->GetLocalText()).c_str(), "\\#ffffff(50m)\\#. Corvette");
        CHECK(status->getCanFollow()->IsVisible() && status->getCanMatch()->IsVisible());
        const std::map<int, UIWidget *> &conditions = status->getConditionWidgets();
        CHECK(!conditions.find(SpaceHud::kConditionCommable)->second->IsVisible());
        CHECK(conditions.find(SpaceHud::kConditionDockable)->second->IsVisible());
        CHECK(conditions.find(SpaceHud::kConditionInspectable)->second->IsVisible());
        CHECK(status->getViewerObjectId() == NetworkId::cms_invalid);           // no ObjectViewer on this page
        // no shield: the "na" text
        target->shieldFrontMax = 0.0f;
        target->shieldBackMax = 0.0f;
        status->update(0.1f);
        CHECK_STR(N(status->getText(3)->GetLocalText()).c_str(), "[ui_shipview:na]");
        // the prefix comes before the name
        status->setShowDistance(false);
        status->setNamePrefix(W("> "));
        CHECK_STR(N(status->getText(0)->GetLocalText()).c_str(), "> Corvette");
        // no target
        status->setTargetId(NetworkId::cms_invalid);
        CHECK(status->getTargetId() == NetworkId::cms_invalid);
        CHECK(!status->getRebelImage()->IsVisible());
        CHECK(N(status->getText(1)->GetText()).empty());
        status->setShow(false, false, false);
        CHECK(page->IsVisible());
        status->deactivate();
        status->release();
        collect();
    }

    // ======================================================================================================================================================
    class RecordingRouter : public SwgCuiToolbarHost::Action
    {
    public:
        mutable std::vector<std::string> ids;
        virtual bool performAction(const std::string &id, const Unicode::String &) const
        {
            ids.push_back(id);
            return true;
        }
    };

    void testActions()
    {
        std::printf("-- SwgCuiHudActionSpace\n");
        World w;
        RecordingRouter router;
        SwgCuiHudActionSpace actions(nullptr);
        actions.setBaseRouter(&router);
        const Unicode::String none;

        // booster: no booster installed -> the system message, nothing enqueued
        CHECK(actions.performAction("boosterToggleDown", none));
        CHECK_EQ(w.host.systemMessages.size(), static_cast<size_t>(1));
        CHECK_STR(w.host.systemMessages.back().c_str(), "[space/space_interaction:no_booster]");
        Component booster;
        w.ship->slots[SpaceHud::kSlotBooster] = booster;
        CHECK(actions.performAction("boosterToggleDown", none));
        CHECK_EQ(w.host.commands.size(), static_cast<size_t>(1));
        CHECK_STR(w.host.commands.back().c_str(), "boosterOn|0");
        CHECK_EQ(actions.getBoosterTimeStamp(), 1250);
        // within 250 ms nothing happens; the booster up turns it off (in single player locally)
        w.ship->boosterActive = true;
        w.host.timeMs = 1100;
        actions.performAction("boosterToggleUp", none);
        CHECK(w.host.componentActivations.empty() && w.host.commands.size() == 1);
        w.host.timeMs = 1300;
        w.host.singlePlayer = true;
        actions.performAction("boosterToggleUp", none);
        CHECK_EQ(w.host.componentActivations.size(), static_cast<size_t>(1));
        CHECK_STR(w.host.componentActivations.back().c_str(), "7=0");
        CHECK_EQ(actions.getBoosterTimeStamp(), 1300);
        // not a pilot
        w.host.pilotedShip = nullptr;
        w.host.timeMs = 2000;
        actions.performAction("boosterToggleDown", none);
        CHECK_STR(w.host.systemMessages.back().c_str(), "[space/space_interaction:booster_pilot_only]");
        actions.performAction("weaponGroupAssignment", none);
        CHECK_STR(w.host.systemMessages.back().c_str(), "[ui_weapongroupassignment:not_a_pilot]");
        w.host.pilotedShip = w.ship;

        // target lock: down locks (250 ms guard), a second down unlocks, up after the guard unlocks
        w.host.timeMs = 5000;
        actions.performAction("targetLockDown", none);
        CHECK(w.host.lockTarget);
        CHECK_EQ(actions.getTargetLockTimeStamp(), 5250);
        w.host.timeMs = 5100;
        actions.performAction("targetLockUp", none);
        CHECK(w.host.lockTarget);
        w.host.timeMs = 5300;
        actions.performAction("targetLockUp", none);
        CHECK(!w.host.lockTarget);
        w.host.timeMs = 5400;
        actions.performAction("targetLockDown", none);
        CHECK(w.host.lockTarget);
        w.host.timeMs = 5700;
        actions.performAction("targetLockDown", none);
        CHECK(!w.host.lockTarget);

        // autopilot, station + comm
        actions.performAction("autopilotLevelShip", none);
        CHECK_EQ(w.host.autopilotCalls, 1);
        FakeObject *const station = w.host.add(777, "Station");
        station->isShip = true;
        w.host.closestCap = station;
        actions.performAction("spaceTargetStationAndComm", none);
        CHECK(w.player->lookAtTarget == station->id);
        CHECK_STR(w.host.commands.back().c_str(), "comm|777");

        // every action ends in the base router with its answer
        const size_t before = router.ids.size();
        CHECK(actions.performAction("onPointerToggled", none));
        CHECK(actions.performAction("someOtherAction", none));
        CHECK_EQ(router.ids.size(), before + 2);
        CHECK_STR(router.ids.back().c_str(), "someOtherAction");
        actions.setBaseRouter(nullptr);
        CHECK(!actions.performAction("someOtherAction", none));
        CHECK_STR(SwgCuiHudActionSpace::s_actionIds[11], "spaceTargetStationAndComm");
    }

    // ======================================================================================================================================================
    void testBracketOverlay()
    {
        std::printf("-- SpaceTargetBracketOverlay\n");
        typedef SpaceTargetBracketOverlay O;
        O::Bracket b = O::makeBracket(100.0f, 200.0f, 50.0f, O::cms_red, false, false);
        CHECK(b.x == 100.0f && b.y == 200.0f && b.size == 50.0f && b.color == O::cms_red && !b.active);
        CHECK_EQ(O::makeBracket(0, 0, 3.0f, 0, false, false).size, 10.0f);
        CHECK_EQ(O::makeBracket(0, 0, 300.0f, 0, false, true).size, 105.0f);
        CHECK_EQ(O::makeBracket(0, 0, 50.0f, 0, true, true).size, 55.0f);
        CHECK_EQ(O::getNumberOfLineVertices(b), 16);
        b.active = true;
        CHECK_EQ(O::getNumberOfLineVertices(b), 40);
        CHECK_EQ(O::getNumberOfTriangleVertices(), 12);
        CHECK_EQ(O::getDecorationSize(10.0f), 10.0f);
        CHECK_EQ(O::getDecorationSize(50.0f), 16.5f);
        CHECK_EQ(O::getDecorationSize(100.0f), 20.0f);

        // the outline of a plain bracket: per corner two lines of length size * 0.33 one pixel off the corner
        O::Vertex v[40];
        b.active = false;
        CHECK_EQ(O::writeLines(b, v), 16);
        CHECK(v[0].x == 50.0f && v[0].y == 151.0f && v[1].x == 50.0f && v[1].y == 150.0f + 16.5f);
        CHECK(v[2].x == 51.0f && v[2].y == 150.0f && v[3].x == 66.5f && v[3].y == 150.0f);
        CHECK(v[4].x == 150.0f - 16.5f && v[4].y == 150.0f && v[5].x == 149.0f);
        CHECK(v[8].x == 150.0f && v[8].y == 250.0f - 16.5f && v[9].y == 249.0f);
        CHECK(v[12].x == 50.0f && v[13].y == 249.0f && v[14].x == 51.0f && v[15].x == 66.5f && v[15].y == 250.0f);
        for (int i = 0; i < 16; ++i)
            CHECK(v[i].z == 1.0f && v[i].ooz == 1.0f && v[i].color == O::cms_red);
        // the active bracket blinks: phase 0, timer 0 -> fraction 1 -> white
        O::setBlinkState(0.5f, 0.0f, false);
        CHECK_EQ(O::getBlinkFraction(), 1.0f);
        b.active = true;
        CHECK_EQ(O::writeLines(b, v), 40);
        CHECK_EQ(v[0].color, O::cms_white);
        CHECK(v[4].x == 50.0f && v[4].y == 150.0f && v[5].x == 50.0f - 16.5f && v[5].y == 150.0f - 8.25f && v[7].x == 50.0f - 8.25f && v[7].y == 150.0f - 16.5f);
        O::setBlinkState(0.5f, 0.25f, true);
        CHECK_EQ(O::getBlinkFraction(), 0.5f);
        O::setBlinkState(0.0f, 0.25f, true);
        CHECK_EQ(O::getBlinkFraction(), 0.0f);
        CHECK_EQ(O::getBlinkColor(O::cms_red), O::cms_red);
        // the blink timer: the phase flips when the period is reached
        O::setBlinkState(0.5f, 0.0f, false);
        O::alter(0.3f);
        float period = 0, timer = 0;
        bool phase = false;
        O::getBlinkState(period, timer, phase);
        CHECK(!phase && approx(timer, 0.3f));
        O::alter(0.3f);
        O::getBlinkState(period, timer, phase);
        CHECK(phase && timer == 0.0f);

        // the filled corners of the active bracket: the colour minus 0x80000000
        CHECK_EQ(O::writeTriangles(b, v), 12);
        CHECK(v[0].x == 50.0f && v[0].y == 150.0f && v[1].x == 50.0f - 16.5f && v[1].y == 150.0f - 8.25f && v[2].x == 50.0f - 8.25f && v[2].y == 150.0f - 16.5f);
        CHECK(v[9].x == 50.0f && v[9].y == 250.0f && v[10].x == 50.0f - 8.25f && v[10].y == 250.0f + 16.5f);
        CHECK_EQ(v[0].color, 0x40ff0000u);

        // the arrow: clipped onto the rectangle along the ray from the centre
        const Rectangle2d rect(20.0f, 20.0f, 780.0f, 580.0f);
        const Vector2d center(400.0f, 300.0f);
        float x = 400.0f + 760.0f, y = 300.0f;
        O::clipToRectangle(rect, center, x, y);
        CHECK(x == 780.0f && y == 300.0f);
        x = 400.0f;
        y = 300.0f - 800.0f;
        O::clipToRectangle(rect, center, x, y);
        CHECK(x == 400.0f && approx(y, 20.0f, 1e-4f));
        x = 400.0f - 760.0f;
        y = 300.0f + 760.0f;
        O::clipToRectangle(rect, center, x, y);
        CHECK(approx(x, 400.0f - 280.0f, 1e-3f) && approx(y, 580.0f, 1e-3f));
        O::Vertex arrow[8];
        O::writeArrowFill(100.0f, 50.0f, 20.0f, O::cms_blue, arrow);
        CHECK(arrow[0].x == 100.0f && arrow[0].y == 35.0f && arrow[1].x == 115.0f && arrow[2].y == 65.0f && arrow[3].x == 85.0f && arrow[0].color == 0x400000ffu);
        O::setBlinkState(0.5f, 0.5f, true);
        O::writeArrowOutline(100.0f, 50.0f, 20.0f, O::cms_blue, arrow);
        CHECK(arrow[0].y == 35.0f && arrow[1].x == 115.0f && arrow[2].x == 115.0f && arrow[7].x == 100.0f && arrow[7].y == 35.0f && arrow[0].color == O::cms_white);

        // the colours
        O::ColorInputs in = {};
        CHECK_EQ(O::selectColor(in), O::cms_blue);
        in.hasPlayer = true;
        CHECK_EQ(O::selectColor(in), O::cms_blue);
        in.isGroupMember = true;
        CHECK_EQ(O::selectColor(in), O::cms_green);
        in.isGroupLeader = true;
        CHECK_EQ(O::selectColor(in), O::cms_purple);
        in.isMissionCritical = true;
        CHECK_EQ(O::selectColor(in), O::cms_cyan);
        in.isEnemy = true;
        CHECK_EQ(O::selectColor(in), O::cms_orange);
        in.isMissionCritical = false;
        CHECK_EQ(O::selectColor(in), O::cms_red);

        // the state
        CHECK(O::isDisabled());                                                  // starts at 1
        O::setShowTargetStatusForAllShips(true);
        CHECK(O::getShowTargetStatusForAllShips());
        O::setShowTargetStatusForAllShips(false);
        O::setTargetId(NetworkId(42));
        CHECK(O::getTargetId() == NetworkId(42));
        O::setTargetId(NetworkId::cms_invalid);
        const O overlay;
        overlay.draw();                                                          // disabled: nothing (no scene, no graphics)
        CHECK(O::getLastBrackets().empty());
    }

    // ======================================================================================================================================================
    void testHostRegistry()
    {
        std::printf("-- SpaceHud host\n");
        SpaceHud::setHost(nullptr);
        SpaceHud::clearUnimplementedReports();
        CHECK(SpaceHud::host().getPlayerContainingShip() == nullptr);
        CHECK(SpaceHud::unimplementedReports().size() == 1);
        SpaceHud::host().getPlayerContainingShip();
        CHECK(SpaceHud::unimplementedReports().size() == 1);                     // once per text
        CHECK(!SpaceHud::hasHudMediator("SwgCuiSpaceRadar"));
        int made = 0;
        SpaceHud::registerHudMediator("SwgCuiSpaceRadar", [&made](UIPage &) -> CuiMediator * { ++made; return nullptr; });
        CHECK(SpaceHud::hasHudMediator("SwgCuiSpaceRadar"));
        const char *const doc = "<Page Name='root' Size='10,10'><Page Name='p' Size='10,10'/></Page>";
        UIPage *const page = loadPage(doc, "p");
        CHECK(page != nullptr);
        if (page)
            SpaceHud::host().createHudMediator("SwgCuiSpaceRadar", *page);
        CHECK_EQ(made, 1);
        SpaceHud::unregisterHudMediator("SwgCuiSpaceRadar");
        CHECK(!SpaceHud::hasHudMediator("SwgCuiSpaceRadar"));
        SpaceHud::clearUnimplementedReports();
    }
}

namespace
{
    template <typename F> void guarded(const char *name, F f)
    {
        try
        {
            f();
        }
        catch (const std::exception &e)
        {
            ++TestHarness::failures();
            std::printf("FAIL: %s threw: %s\n", name, e.what());
        }
        catch (...)
        {
            ++TestHarness::failures();
            std::printf("FAIL: %s threw an unknown exception\n", name);
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CrashTrace::install();
    FoundationDebug::setThrowOnFatal(true);                                     // a Fatal of the screens fails the group instead of aborting
    guarded("arc gauge", testArcGauge);
    guarded("reticle", testReticle);
    guarded("missile count", testMissileCount);
    guarded("ship info", testShipInfo);
    guarded("status space", testStatusSpace);
    guarded("actions", testActions);
    guarded("bracket overlay", testBracketOverlay);
    guarded("host registry", testHostRegistry);
    std::printf("w23_02_space_hud_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
