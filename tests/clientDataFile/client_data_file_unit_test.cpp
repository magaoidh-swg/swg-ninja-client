// client_data_file_unit_test -- ClientDataFile loading on synthetic .cdf files (no client install, no object runtime), with recording asset fakes.
// Every expectation is derived from the behaviour of the original loader and its helpers, not from the implementation.
#include "CdfTestSupport.h"

#include "AppearanceTemplate.h"
#include "ClientDataFile.h"
#include "ClientDataFileExternals.h"
#include "ClientDataTemplateList.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "Iff.h"
#include "ObjectTemplateSupport.h"
#include "SkeletalAppearanceTemplate.h"
#include "TestHarness.h"

#include <cmath>
#include <cstring>
#include <memory>

using cdftest::IffBuilder;

namespace
{
    std::vector<std::string> g_reports;
    void sink(int, const char *text) { g_reports.push_back(text); }

    bool near(float a, double b) { return std::fabs(static_cast<double>(a) - b) < 3e-7 * (std::fabs(b) + 1.0); }
    double rad(double degrees) { return degrees * 3.14159265358979323846 / 180.0; }

    // a CLDF 0000 form with the blocks written by `body`
    template <class F> std::vector<uint8_t> makeCdf(F body)
    {
        IffBuilder b;
        b.beginForm("CLDF").beginForm("0000");
        body(b);
        b.end().end();
        return b.bytes();
    }

    std::unique_ptr<ClientDataFile> load(const std::vector<uint8_t> &bytes)
    {
        cdftest::recorder().clear();
        std::unique_ptr<ClientDataFile> cdf(new ClientDataFile("clientdata/test.cdf"));
        Iff iff(bytes);
        cdf->loadFromIff(iff);
        return cdf;
    }

    void testEmpty()
    {
        std::printf("-- empty\n");
        std::unique_ptr<ClientDataFile> cdf = load(makeCdf([](IffBuilder &) {}));
        CHECK(cdf->getTransformChildObjects().empty());
        CHECK(cdf->getHardpointChildObjects().empty());
        CHECK(cdf->getClearFloraEntryList() == nullptr);
        CHECK(cdf->getAmbientSoundFileName() == nullptr);
        CHECK(cdf->getInterpolatedSound() == nullptr);
        CHECK(cdf->getInterpolatedSoundVector() == nullptr);
        CHECK(cdf->getDestructionSequence() == nullptr);
        CHECK(cdf->getVehicleGroundEffectsData() == nullptr);
        CHECK(!cdf->hasWearables());
        CHECK(cdf->getEffectForEvent(CrcLowerString("anything")).isEmpty());      // with no map
        CHECK(cdftest::recorder().log.empty());

        // a file that is not a CLDF is accepted without effect (the CLDF form is optional)
        IffBuilder other;
        other.beginForm("XXXX").beginForm("0000").end().end();
        std::unique_ptr<ClientDataFile> none = load(other.bytes());
        CHECK(none->getTransformChildObjects().empty());
    }

    void testChildObjects()
    {
        std::printf("-- CHLD / CHL2 / WING / HOBJ / IHOB\n");
        cdftest::installFakeHooks();
        cdftest::recorder().missingObjectTemplates.push_back("object/missing.iff");
        std::unique_ptr<ClientDataFile> cdf = load(makeCdf([](IffBuilder &b) {
            b.beginChunk("CHLD").cstr("appearance/a.apt").vec(1, 2, 3).vec(90, 0, 45).vec(0, 0, 0).vec(0, 0.5f, 0).f32(30).vec(0, 0, 0).f32(2).end();
            b.beginChunk("CHL2").cstr("object/o.iff").vec(4, 5, 6).vec(0, 180, 0).vec(1, 0, 0).vec(0, 0, 0).f32(10).vec(0, 3, 0).f32(4).end();
            b.beginChunk("CHL2").cstr("object/missing.iff").vec(0, 0, 0).vec(0, 0, 0).vec(0, 0, 0).vec(0, 0, 0).f32(0).vec(0, 0, 0).f32(0).end();
            b.beginChunk("CHL2").cstr("").vec(0, 0, 0).vec(0, 0, 0).vec(0, 0, 0).vec(0, 0, 0).f32(0).vec(0, 0, 0).f32(0).end();
            b.beginForm("WING");
            b.beginChunk("DATA").cstr("object/wing.iff").f32(45).f32(1.5f).cstr("sound/wing.snd").end();
            b.beginChunk("HARD").cstr("wing_hardpoint").end();
            b.end();
            b.beginChunk("HOBJ").cstr("appearance/h.apt").cstr("hp_a").end();
            b.beginChunk("HOBJ").cstr("").cstr("hp_b").end();
            b.beginChunk("IHOB").cstr("appearance/i.apt").cstr("hp_c").f32(0.5f).f32(2.0f).f32(3.0f).end();
        }));
        const std::vector<ClientDataFile::TransformChildObject *> &children = cdf->getTransformChildObjects();
        // CHL2 whose object template cannot be fetched is dropped; an empty name fetches nothing and is dropped too
        CHECK_EQ(children.size(), static_cast<size_t>(3));
        if (children.size() == 3)
        {
            const ClientDataFile::TransformChildObject &c = *children[0];
            CHECK(c.m_appearanceTemplateName == "appearance/a.apt" && c.m_appearanceTemplate != nullptr);
            CHECK(c.m_objectTemplate == nullptr && !c.m_useHardpoint);
            CHECK(c.m_position.x == 1 && c.m_position.y == 2 && c.m_position.z == 3);
            CHECK(near(c.m_orientation.x, rad(90)) && c.m_orientation.y == 0.0f && near(c.m_orientation.z, rad(45)));
            CHECK(c.m_seesawsPerSecond.y == 0.5f && near(c.m_seesawMagnitude, rad(30)) && c.m_springsPerSecond == 2.0f);
            const ClientDataFile::TransformChildObject &o = *children[1];
            CHECK(o.m_objectTemplateName == "object/o.iff" && o.m_objectTemplate != nullptr && o.m_appearanceTemplate == nullptr);
            CHECK(near(o.m_orientation.y, rad(180)) && o.m_rotationsPerSecond.x == 1.0f && o.m_springOffset.y == 3.0f && o.m_springsPerSecond == 4.0f);
            const ClientDataFile::TransformChildObject &w = *children[2];
            CHECK(w.m_objectTemplateName == "object/wing.iff" && w.m_objectTemplate != nullptr);
            CHECK(near(w.m_rotation, rad(45)) && w.m_rotationTime == 1.5f && w.m_soundTemplateName == "sound/wing.snd" && w.m_soundTemplate != nullptr);
            CHECK(w.m_useHardpoint && w.m_hardpointName == "wing_hardpoint");
        }
        CHECK_EQ(cdf->getHardpointChildObjects().size(), static_cast<size_t>(2));
        CHECK_EQ(cdf->getInitialHardpointChildObjects().size(), static_cast<size_t>(1));
        if (cdf->getHardpointChildObjects().size() == 2)
        {
            CHECK(cdf->getHardpointChildObjects()[0]->m_appearanceTemplate != nullptr && cdf->getHardpointChildObjects()[0]->m_hardpointName == "hp_a");
            CHECK(cdf->getHardpointChildObjects()[1]->m_appearanceTemplate == nullptr && cdf->getHardpointChildObjects()[1]->m_hardpointName == "hp_b");
        }
        if (!cdf->getInitialHardpointChildObjects().empty())
        {
            const ClientDataFile::InitialHardpointChildObject &i = *cdf->getInitialHardpointChildObjects()[0];
            CHECK(i.m_hardpointName == "hp_c" && i.m_recoilDistance == 0.5f && i.m_recoilRate == 2.0f && i.m_recoilReturnRate == 3.0f);
        }
        // fetch order = order of the file; the empty names fetch nothing
        const std::vector<std::string> objs = cdftest::fetched("fetchObj");
        CHECK(objs.size() == 3 && objs[0] == "object/o.iff" && objs[1] == "object/missing.iff" && objs[2] == "object/wing.iff");
        const std::vector<std::string> apps = cdftest::fetched("fetchApp");
        CHECK(apps.size() == 3 && apps[0] == "appearance/a.apt" && apps[1] == "appearance/h.apt" && apps[2] == "appearance/i.apt");
        CHECK_EQ(cdftest::fetched("fetchSnd").size(), static_cast<size_t>(1));

        // getAllChildObjects: every transform child whose object template name (+0x28) is not empty, appended to the caller's vector (no clear)
        std::vector<std::string> childObjects(1, "pre");
        cdf->getAllChildObjects(childObjects);
        CHECK(childObjects.size() == 3 && childObjects[0] == "pre" && childObjects[1] == "object/o.iff" && childObjects[2] == "object/wing.iff");
        // getAllChildAppearances: the transform children's appearance names (+0x34), then the hardpoint children's (+0x00); empty names are skipped
        std::vector<std::string> childAppearances(1, "pre");
        cdf->getAllChildAppearances(childAppearances);
        CHECK(childAppearances.size() == 3 && childAppearances[0] == "pre" && childAppearances[1] == "appearance/a.apt" && childAppearances[2] == "appearance/h.apt");

        cdf.reset();
        // the destructor gives back what was fetched
        CHECK_EQ(cdftest::fetched("releaseApp").size(), static_cast<size_t>(3));
        CHECK_EQ(cdftest::fetched("releaseObj").size(), static_cast<size_t>(2));
        CHECK_EQ(cdftest::fetched("releaseSnd").size(), static_cast<size_t>(1));
        cdftest::uninstallFakeHooks();
    }

    void testLights()
    {
        std::printf("-- LOBJ / HLOB\n");
        cdftest::installFakeHooks();
        std::unique_ptr<ClientDataFile> cdf = load(makeCdf([](IffBuilder &b) {
            b.beginChunk("LOBJ").i32(2).cstr("appearance/l.apt").f32(0.1f).f32(0.2f).f32(0.3f).f32(0.4f).f32(0.5f).f32(0.6f).f32(10).f32(20).f32(0.25f).f32(0.75f)
                .f32(1).f32(0.5f).f32(0.25f).i32(1).vec(7, 8, 9).end();
            b.beginChunk("HLOB").i32(1).cstr("").f32(1).f32(0.5f).f32(0.25f).f32(0).f32(0).f32(0).f32(50).f32(0).f32(0).f32(0).f32(1).f32(0).f32(0).i32(0).cstr("hp_light").end();
        }));
        CHECK_EQ(cdf->getTransformLightObjects().size(), static_cast<size_t>(1));
        CHECK_EQ(cdf->getHardpointLightObjects().size(), static_cast<size_t>(1));
        if (!cdf->getTransformLightObjects().empty())
        {
            const ClientDataFile::TransformLightObject &l = *cdf->getTransformLightObjects()[0];
            CHECK_EQ(l.m_type, 2);
            CHECK(l.m_appearanceTemplateName == "appearance/l.apt" && l.m_appearanceTemplate != nullptr);
            CHECK(l.m_color1.a == 1.0f && l.m_color1.r == 0.1f && l.m_color1.g == 0.2f && l.m_color1.b == 0.3f);      // alpha is 1, not read
            CHECK(l.m_color2.a == 1.0f && l.m_color2.r == 0.4f && l.m_color2.g == 0.5f && l.m_color2.b == 0.6f);
            CHECK(l.m_range1 == 10.0f && l.m_range2 == 20.0f && l.m_time1 == 0.25f && l.m_time2 == 0.75f);
            CHECK(l.m_constantAttenuation == 1.0f && l.m_linearAttenuation == 0.5f && l.m_quadraticAttenuation == 0.25f);
            CHECK(l.m_dayNightAware);
            CHECK(l.m_position.x == 7 && l.m_position.y == 8 && l.m_position.z == 9);
            CHECK(l.m_orientation.x == 0 && l.m_orientation.y == 0 && l.m_orientation.z == 0);                        // never read
        }
        if (!cdf->getHardpointLightObjects().empty())
        {
            const ClientDataFile::HardpointLightObject &l = *cdf->getHardpointLightObjects()[0];
            CHECK_EQ(l.m_type, 1);
            CHECK(l.m_appearanceTemplate == nullptr && !l.m_dayNightAware && l.m_hardpointName == "hp_light" && l.m_range1 == 50.0f);
        }
        cdf.reset();
        cdftest::uninstallFakeHooks();
    }

    void testDamageOnOffCustomization()
    {
        std::printf("-- DAMA (sorted) / ONOF / CSSI / CNCF / SUNT / TURR\n");
        cdftest::installFakeHooks();
        std::unique_ptr<ClientDataFile> cdf = load(makeCdf([](IffBuilder &b) {
            const float mins[] = { 0.75f, 0.25f, 0.5f, 0.0f, 0.5f };
            for (int i = 0; i < 5; ++i)
            {
                b.beginForm("DAMA");
                b.beginChunk("INFO").f32(mins[i]).f32(1.0f).cstr(i == 1 ? "clienteffect/e.cef" : "").end();
                b.beginChunk("APPR").cstr(i == 2 ? "appearance/d.apt" : "").end();
                if (i == 2)
                    b.beginChunk("HARD").cstr("dmg_hp").end();
                else if (i == 3)
                    b.beginChunk("PSOR").vec(1, 2, 3).f32(90).f32(0).f32(0).end();
                b.beginChunk("ASND").cstr(i == 3 ? "sound/ambient.snd" : "").end();
                b.end();
            }
            b.beginForm("ONOF");
            b.beginChunk("INFO").i32(1).end();
            b.beginChunk("APPR").cstr("appearance/on.apt").end();
            b.beginChunk("PSOR").vec(0, 1, 0).f32(0).f32(180).f32(0).end();
            b.end();
            b.beginForm("ONOF");
            b.beginChunk("INFO").i32(0).end();
            b.beginChunk("APPR").cstr("").end();
            b.beginChunk("HARD").cstr("off_hp").end();
            b.end();
            b.beginChunk("CSSI").cstr("private/index_color_1").i32(7).end();
            b.beginChunk("CSSI").cstr("private/index_color_2").i32(-3).end();
            b.beginChunk("CNCF").vec(1, 2, 3).f32(4.5f).end();
        }));
        const std::vector<ClientDataFile::DamageLevel *> &levels = cdf->getDamageLevels();
        CHECK_EQ(levels.size(), static_cast<size_t>(5));
        // sorted ascending by the minimum level (the order of the two 0.5 levels is the STLport sort's)
        for (size_t i = 1; i < levels.size(); ++i)
            CHECK(levels[i - 1]->m_minimumDamageLevel <= levels[i]->m_minimumDamageLevel);
        if (levels.size() == 5)
        {
            CHECK(levels[0]->m_minimumDamageLevel == 0.0f && !levels[0]->m_useHardpoint && levels[0]->m_position.x == 1 && levels[0]->m_position.y == 2 && levels[0]->m_position.z == 3);
            CHECK(near(levels[0]->m_orientation.x, rad(90)) && levels[0]->m_ambientSoundTemplateName == "sound/ambient.snd");
            CHECK(levels[1]->m_minimumDamageLevel == 0.25f && levels[1]->m_clientEffectTemplate != nullptr);
            CHECK(levels[4]->m_minimumDamageLevel == 0.75f);
            bool sawHardpoint = false;
            for (size_t i = 0; i < levels.size(); ++i)
                if (levels[i]->m_useHardpoint)
                    sawHardpoint = levels[i]->m_hardpointName == "dmg_hp" && levels[i]->m_appearanceTemplate != nullptr;
            CHECK(sawHardpoint);
        }
        CHECK_EQ(cdf->getOnOffObjects().size(), static_cast<size_t>(2));
        if (cdf->getOnOffObjects().size() == 2)
        {
            const ClientDataFile::OnOffObject &on = *cdf->getOnOffObjects()[0];
            CHECK(on.m_on && !on.m_useHardpoint && on.m_appearanceTemplate != nullptr && on.m_position.y == 1 && near(on.m_orientation.y, rad(180)));
            const ClientDataFile::OnOffObject &off = *cdf->getOnOffObjects()[1];
            CHECK(!off.m_on && off.m_useHardpoint && off.m_hardpointName == "off_hp" && off.m_appearanceTemplate == nullptr);
        }
        CHECK_EQ(cdf->getCustomizationInts().size(), static_cast<size_t>(2));
        if (cdf->getCustomizationInts().size() == 2)
        {
            CHECK(cdf->getCustomizationInts()[0]->m_variableName == "private/index_color_1" && cdf->getCustomizationInts()[0]->m_value == 7);
            CHECK(cdf->getCustomizationInts()[1]->m_value == -3);
        }
        const ClientDataFile::ClearFloraEntryList *flora = cdf->getClearFloraEntryList();
        CHECK(flora != nullptr && flora->size() == 1 && (*flora)[0].second == 4.5f && (*flora)[0].first.z == 3.0f);
        cdf.reset();

        // SUNT / TURR: the first block wins (a second one is skipped), degrees become radians, hardpoint names are lower-cased
        cdftest::recorder().clear();
        cdf = load(makeCdf([](IffBuilder &b) {
            b.beginChunk("SUNT").cstr("appearance/sun.apt").cstr("Sun_Hardpoint").f32(90).cstr("appearance/sunb.apt").cstr("Barrel_HP").f32(-45).f32(45).f32(30).end();
            b.beginChunk("SUNT").cstr("appearance/other.apt").cstr("x").f32(1).cstr("appearance/other2.apt").cstr("y").f32(1).f32(1).f32(1).end();
            b.beginChunk("TURR").cstr("appearance/t.apt").cstr("TURRET_HP").f32(10).cstr("appearance/tb.apt").cstr("BARREL").f32(0).f32(80).f32(20)
                .cstr("object/weapon.iff").cstr("MUZZLE").f32(300).f32(5).end();
        }));
        const ClientDataFile::SunTrackingObjectData *sun = cdf->getSunTrackingObjectData();
        CHECK(sun != nullptr && sun->m_valid);
        if (sun)
        {
            CHECK(sun->m_sunTrackingAppearanceTemplateName == "appearance/sun.apt" && std::strcmp(sun->m_sunTrackingHardpointName.getString(), "sun_hardpoint") == 0);
            CHECK(near(sun->m_sunTrackingYawMaximumRadiansPerSecond, rad(90)) && near(sun->m_barrelPitchMinimumRadians, rad(-45)) && near(sun->m_barrelPitchMaximumRadiansPerSecond, rad(30)));
        }
        const ClientDataFile::TurretObjectData *turret = cdf->getTurretObjectData();
        CHECK(turret != nullptr && turret->m_valid);
        if (turret)
        {
            CHECK(turret->m_weaponObjectTemplateName == "object/weapon.iff" && turret->m_weaponObjectTemplate == nullptr);      // not a ClientWeaponObjectTemplate
            CHECK(std::strcmp(turret->m_muzzleHardpointName.getString(), "muzzle") == 0 && turret->m_speed == 300.0f && turret->m_expirationTime == 5.0f);
        }
        const std::vector<std::string> apps = cdftest::fetched("fetchApp");
        CHECK(apps.size() == 4 && apps[0] == "appearance/sun.apt" && apps[1] == "appearance/sunb.apt" && apps[2] == "appearance/t.apt" && apps[3] == "appearance/tb.apt");
        cdf.reset();
        // the weapon template that is not a weapon template is given back immediately (releaseReference through the vtable)
        CHECK_EQ(cdftest::fetched("releaseObj").size(), static_cast<size_t>(1));
        cdftest::uninstallFakeHooks();
    }

    void testEvents()
    {
        std::printf("-- CEFT / CSND / EVNT, getEffectForEvent\n");
        cdftest::installFakeHooks();
        std::unique_ptr<ClientDataFile> cdf = load(makeCdf([](IffBuilder &b) {
            b.beginChunk("CEFT").cstr("Weapon_Fire").cstr("clienteffect/old.cef").end();
            b.beginChunk("CEFT").cstr("weapon_fire").cstr("clienteffect/new.cef").end();   // same event (lower case): the later definition wins
            b.beginChunk("CSND").cstr("hit").cstr("sound/hit.snd").end();
            b.beginChunk("EVNT").cstr("vend").cstr("vsound/vend.snd").end();
            b.beginChunk("EVNT").cstr("footstep").cstr("sound/step.snd").end();
            b.beginChunk("EVNT").cstr("other").cstr("zzz/unknown").end();
        }));
        CHECK_EQ(cdf->getEventToEffectMap().size(), static_cast<size_t>(5));
        CHECK(std::strcmp(cdf->getEffectForEvent(CrcLowerString("weapon_fire")).getString(), "clienteffect/new.cef") == 0);
        CHECK_EQ(cdf->getCachedClientEffectTemplateCount(), 1);                  // 'c...' effect names are cached when looked up
        CHECK(std::strcmp(cdf->getEffectForEvent(CrcLowerString("hit")).getString(), "sound/hit.snd") == 0);
        CHECK(std::strcmp(cdf->getEffectForEvent(CrcLowerString("vend")).getString(), "vsound/vend.snd") == 0);
        CHECK_EQ(cdf->getCachedSoundTemplateCount(), 2);                         // 's' and 'v' names go to the sound cache
        // an unknown event whose name contains "footstep" falls back to the generic footstep binding
        CHECK(std::strcmp(cdf->getEffectForEvent(CrcLowerString("grass_footstep_left")).getString(), "sound/step.snd") == 0);
        CHECK(cdf->getEffectForEvent(CrcLowerString("nothing")).isEmpty());
        // other first letters cache nothing
        const int cached = cdf->getCachedSoundTemplateCount() + cdf->getCachedClientEffectTemplateCount();
        CHECK(std::strcmp(cdf->getEffectForEvent(CrcLowerString("other")).getString(), "zzz/unknown") == 0);
        CHECK_EQ(cdf->getCachedSoundTemplateCount() + cdf->getCachedClientEffectTemplateCount(), cached);
        // fetching the same effect twice caches once
        const size_t fetches = cdftest::fetched("fetchEffect").size();
        cdf->getEffectForEvent(CrcLowerString("weapon_fire"));
        CHECK_EQ(cdftest::fetched("fetchEffect").size(), fetches);

        // preloadAssets walks the event map: 'c' names go to cacheClientEffectTemplate, 's' / 'v' names to cacheSoundTemplate,
        // both of which look the name up first.  Everything was already cached by the lookups above, so nothing is fetched again.
        cdftest::recorder().clear();
        cdf->preloadAssets();
        CHECK(cdftest::fetched("fetchEffect").empty() && cdftest::fetched("fetchSnd").empty());
        CHECK_EQ(cdf->getCachedClientEffectTemplateCount(), 1);
        CHECK_EQ(cdf->getCachedSoundTemplateCount(), 3);                          // hit, vend and the footstep fallback
        cdf.reset();

        // the same bindings on a fresh file: preloadAssets alone fetches the one 'c' effect and the three 's' / 'v' sounds, and skips "zzz/unknown"
        std::unique_ptr<ClientDataFile> fresh = load(makeCdf([](IffBuilder &b) {
            b.beginChunk("CEFT").cstr("weapon_fire").cstr("clienteffect/new.cef").end();
            b.beginChunk("CSND").cstr("hit").cstr("sound/hit.snd").end();
            b.beginChunk("EVNT").cstr("vend").cstr("vsound/vend.snd").end();
            b.beginChunk("EVNT").cstr("footstep").cstr("sound/step.snd").end();
            b.beginChunk("EVNT").cstr("other").cstr("zzz/unknown").end();
        }));
        CHECK(cdftest::fetched("fetchEffect").empty() && cdftest::fetched("fetchSnd").empty());     // loading binds names only
        fresh->preloadAssets();
        const std::vector<std::string> effects = cdftest::fetched("fetchEffect");
        CHECK(effects.size() == 1 && effects[0] == "clienteffect/new.cef");
        CHECK_EQ(cdftest::fetched("fetchSnd").size(), static_cast<size_t>(3));
        CHECK_EQ(fresh->getCachedClientEffectTemplateCount(), 1);
        CHECK_EQ(fresh->getCachedSoundTemplateCount(), 3);
        fresh->preloadAssets();                                                    // a second preload fetches nothing
        CHECK_EQ(cdftest::fetched("fetchEffect").size(), static_cast<size_t>(1));
        CHECK_EQ(cdftest::fetched("fetchSnd").size(), static_cast<size_t>(3));
        fresh.reset();
        cdftest::uninstallFakeHooks();
    }

    void testBlocksAndDuplicates()
    {
        std::printf("-- ASND / INTS / ENGS / DSTR / DSEF / BRKP / VTHR / VGEF / CONT / GLOW / unknown blocks\n");
        cdftest::installFakeHooks();
        std::unique_ptr<ClientDataFile> cdf = load(makeCdf([](IffBuilder &b) {
            b.beginChunk("ASND").cstr("sound/first.snd").end();
            b.beginChunk("ASND").cstr("sound/second.snd").end();
            b.beginForm("INTS").beginChunk("INFO").cstr("hp_s").cstr("sound/s1.snd").f32(0.1f).f32(0.9f).f32(-1).f32(1).f32(2).f32(3).end().end();
            b.beginForm("INTS").beginChunk("INFO").cstr("hp_dup").cstr("sound/dup.snd").f32(0).f32(0).f32(0).f32(0).f32(0).f32(0).end().end();
            b.beginForm("ENGS");
            b.beginForm("INTS").beginChunk("INFO").cstr("e1").cstr("sound/e1.snd").f32(0).f32(1).f32(0).f32(0).f32(1).f32(1).end().end();
            b.beginForm("INTS").beginChunk("INFO").cstr("e2").cstr("sound/e2.snd").f32(0).f32(1).f32(0).f32(0).f32(1).f32(1).end().end();
            b.end();
            b.beginForm("DSTR").beginChunk("INFO").cstr("clienteffect/destroy.cef").end().end();
            b.beginForm("DSTR").beginChunk("INFO").cstr("clienteffect/second.cef").end().end();
            b.beginForm("BRKP").beginChunk("INFO").cstr("b1").cstr("").cstr("").cstr("hp_b").vec(1, 2, 3).vec(-4, 5, -6).vec(0, 0, 0).vec(-10, 20, -30).f32(0.5f).end().end();
            b.beginForm("VTHR");
            b.beginChunk("INFO").f32(0.5f).end();
            b.beginChunk("HOBJ").cstr("appearance/th.apt").cstr("thr_1").end();
            b.beginChunk("VSND").cstr("hp").cstr("s_idle").cstr("s_accel").cstr("s_decel").cstr("s_run").cstr("d_idle").cstr("d_accel").cstr("d_decel").cstr("d_run").end();
            b.end();
            b.beginForm("VGEF").beginChunk("INFO").u8(1).cstr("sound/g.snd").cstr("gnd_hp").cstr("appearance/g.apt").end().end();
            b.beginForm("CONT").beginForm("0000").beginChunk("INFO").cstr("trail").cstr("hp0").cstr("hp1").cstr("appearance/c.apt").cstr("ov").f32(2).end().end().end();
            b.beginForm("CONT").beginForm("0001").end().end();                       // unknown version: Warning, skipped
            b.beginForm("GLOW").beginChunk("INFO").cstr("gl").cstr("hp_g").cstr("shader/f.sht").cstr("shader/b.sht").f32(1).f32(0.5f).f32(0.25f).f32(0.125f).f32(2).f32(3).f32(4).end()
                .beginChunk("INF2").vec(1, 2, 3).end().end();
            b.beginForm("VLEF").beginChunk("INFO").u8(1).end().end();                 // vehicle lightning: not known to this build, skipped as an unknown form
            b.beginChunk("ZZZZ").u32(1).end();                                         // an unknown chunk is skipped
        }));
        CHECK(cdf->getAmbientSoundFileName() != nullptr && *cdf->getAmbientSoundFileName() == "sound/first.snd");     // only the first one counts
        CHECK(cdf->getInterpolatedSound() != nullptr && cdf->getInterpolatedSound()->m_hardpointName == "hp_s" && cdf->getInterpolatedSound()->m_pitchDeltaMin == -1.0f);
        CHECK(cdf->getInterpolatedSound() != nullptr && cdf->getInterpolatedSound()->m_interpolationRateUp == 2.0f && cdf->getInterpolatedSound()->m_interpolationRateDown == 3.0f);
        CHECK(cdf->getInterpolatedSoundVector() != nullptr && cdf->getInterpolatedSoundVector()->size() == 2);
        CHECK(cdf->getDestructionEffect() != nullptr);
        CHECK_EQ(cdftest::fetched("fetchEffect").size(), static_cast<size_t>(1));      // the second DSTR is skipped without a fetch
        CHECK_EQ(cdf->getBreakpointVector().size(), static_cast<size_t>(1));
        if (!cdf->getBreakpointVector().empty())
        {
            const Breakpoint &bp = cdf->getBreakpointVector()[0];
            CHECK(bp.m_name == "b1" && bp.m_hardpointName == "hp_b" && bp.m_point.z == 3);
            CHECK(bp.m_pointDelta.x == 4 && bp.m_pointDelta.y == 5 && bp.m_pointDelta.z == 6);                       // absolute values
            CHECK(bp.m_normal.x == 0 && bp.m_normal.y == 0 && bp.m_normal.z == 0);                                   // not normalized: a hardpoint is given
            CHECK(near(bp.m_normalDelta.x, rad(10)) && near(bp.m_normalDelta.y, rad(20)) && near(bp.m_normalDelta.z, rad(30)) && bp.m_probability == 0.5f);
        }
        CHECK_EQ(cdf->getVehicleThrusterDataList().size(), static_cast<size_t>(1));
        if (!cdf->getVehicleThrusterDataList().empty())
        {
            const ClientDataFile::VehicleThrusterData &t = *cdf->getVehicleThrusterDataList()[0];
            CHECK(t.m_damageLevelMin == 0.5f && t.m_hardpointEffects.size() == 1 && t.m_soundData.m_hardpointName == "hp" && t.m_soundData.m_damageRun == "d_run");
        }
        CHECK(cdf->getVehicleGroundEffectsData() != nullptr && cdf->getVehicleGroundEffectsData()->size() == 1);
        if (cdf->getVehicleGroundEffectsData() && !cdf->getVehicleGroundEffectsData()->empty())
        {
            const VehicleGroundEffectData &g = *(*cdf->getVehicleGroundEffectsData())[0];
            CHECK(g.m_isWaterEffect && g.m_soundTemplateName == "sound/g.snd" && g.m_hardpointName == "gnd_hp" && g.m_appearanceTemplate != nullptr);
        }
        CHECK(cdf->getContrailDataVector() != nullptr && cdf->getContrailDataVector()->size() == 2);        // the 0001 contrail is Warned about and stays an empty entry (0x606a..: it is pushed either way)
        if (cdf->getContrailDataVector() && cdf->getContrailDataVector()->size() == 2)
            CHECK((*cdf->getContrailDataVector())[0]->m_name == "trail" && (*cdf->getContrailDataVector())[0]->m_width == 2.0f && (*cdf->getContrailDataVector())[1]->m_name.empty());
        CHECK_EQ(cdf->getGlowDataVector().size(), static_cast<size_t>(1));
        if (!cdf->getGlowDataVector().empty())
        {
            const GlowData &g = *cdf->getGlowDataVector()[0];
            CHECK(g.m_name == "gl" && g.m_hardpointName == "hp_g" && g.m_color.a == 1.0f && g.m_color.r == 0.5f && g.m_color.g == 0.25f && g.m_color.b == 0.125f);
            CHECK(g.m_scaleMin == 2 && g.m_scaleMaxFront == 3 && g.m_scaleMaxBack == 4 && g.m_position.y == 2 && g.m_shaderTemplateFront != nullptr && g.m_shaderTemplateBack != nullptr);
        }
        CHECK(g_reports.size() >= 1);   // the contrail version warning
        cdf.reset();

        // a destruction sequence
        cdftest::recorder().clear();
        cdf = load(makeCdf([](IffBuilder &b) {
            b.beginForm("DSEF");
            b.beginChunk("INFO").f32(5).cstr("clienteffect/split.cef").f32(2).cstr("clienteffect/finale.cef").f32(8).end();
            b.beginForm("SPTL");
            b.beginForm("BRKP").beginChunk("INFO").cstr("p1").cstr("").cstr("").cstr("").vec(0, 0, 0).vec(0, 0, 0).vec(0, 1, 0).vec(0, 0, 0).f32(1).end().end();
            b.end();
            b.beginForm("SXPL").beginChunk("SEDF").cstr("clienteffect/ex1.cef").f32(1).end().beginChunk("SEDF").cstr("clienteffect/ex2.cef").f32(2).end().end();
            b.beginForm("ASNL").beginChunk("SDAS").cstr("sound/amb.snd").f32(10).end().end();
            b.beginForm("SDOL").beginChunk("SDOE").cstr("object/debris.iff").cstr("").cstr("hp_d").end().beginChunk("SDOE").cstr("").cstr("appearance/debris.apt").cstr("").end().end();
            b.end();
        }));
        const DestructionSequence *seq = cdf->getDestructionSequence();
        CHECK(seq != nullptr);
        if (seq)
        {
            CHECK(seq->getSequenceTimeLength() == 5.0f && seq->getClientEffectDataSplit().m_clientEffectName == "clienteffect/split.cef" && seq->getClientEffectDataFinale().m_nominalSize == 8.0f);
            CHECK_EQ(seq->getBreakpoints().size(), static_cast<size_t>(1));
            CHECK_EQ(seq->getSequenceExplosions().size(), static_cast<size_t>(2));
            CHECK_EQ(seq->getAmbientSounds().size(), static_cast<size_t>(1));
            CHECK_EQ(seq->getDestructionChildObjects().size(), static_cast<size_t>(2));
            // preload ran at load time: the split / finale / explosion effects, the ambient sound, the child object and the child appearance
            CHECK(seq->getClientEffectDataSplit().m_clientEffectTemplate != nullptr);
            CHECK(seq->getAmbientSounds()[0].m_soundTemplate != nullptr);
            CHECK(seq->getDestructionChildObjects()[0].getObjectTemplate() != nullptr && seq->getDestructionChildObjects()[1].getAppearanceTemplate() != nullptr);
        }
        CHECK_EQ(cdftest::fetched("fetchEffect").size(), static_cast<size_t>(4));
        cdf.reset();
        cdftest::uninstallFakeHooks();
    }

    void testWearableFlagBanner()
    {
        std::printf("-- WEAR / FLAG / BANR\n");
        cdftest::installFakeHooks();
        std::unique_ptr<ClientDataFile> cdf = load(makeCdf([](IffBuilder &b) {
            b.beginForm("WEAR");
            b.beginChunk("MESH").cstr("appearance/mesh/a.mgn").end();
            b.beginChunk("WCSI").cstr("/private/index_color_1").i32(5).end();
            b.beginChunk("ZZZZ").u32(0).end();                                   // skipped (allowNonlinearFunctions; goForward)
            b.beginChunk("MESH").cstr("appearance/mesh/b.mgn").end();
            b.end();
            b.beginForm("FLAG");
            b.beginChunk("APPR").cstr("Appearance/Flag.APT").end();
            b.beginChunk("WSCL").f32(2).end();
            b.beginChunk("MASP").f32(20).end();
            b.end();
            b.beginForm("BANR");
            b.beginChunk("APPR").cstr("appearance/banner.apt").end();
            b.beginChunk("HPNT").cstr("Banner_HP").end();
            b.beginChunk("LIFT").f32(45).end();
            b.beginChunk("WSCL").f32(3).end();
            b.end();
            b.beginForm("FLAG").end();
            b.beginForm("BANR").end();
        }));
        CHECK(cdf->hasWearables());
        CHECK_EQ(cdf->getWearables().size(), static_cast<size_t>(1));
        if (!cdf->getWearables().empty())
        {
            const ClientDataFile::Wearable &w = *cdf->getWearables()[0];
            CHECK(w.getAppearanceTemplate() != nullptr && w.getAppearanceTemplate()->getMeshGeneratorCount() == 2);
            CHECK_EQ(w.getVariableSettings().size(), static_cast<size_t>(1));
            if (!w.getVariableSettings().empty())
                CHECK(w.getVariableSettings()[0]->m_variableName == "/private/index_color_1" && w.getVariableSettings()[0]->m_value == 5);
        }
        CHECK_EQ(cdf->getFlags().size(), static_cast<size_t>(2));
        CHECK_EQ(cdf->getBanners().size(), static_cast<size_t>(2));
        if (cdf->getFlags().size() == 2)
        {
            const ClientDataFile::Flag &f = *cdf->getFlags()[0];
            CHECK(std::strcmp(f.getAppearanceTemplateName().getString(), "appearance/flag.apt") == 0);       // set(name, true): normalised
            CHECK(std::strcmp(f.getHardpointName().getString(), "flag") == 0 && f.getWindSpeedScale() == 2.0f && f.getMaxAnimationSpeed() == 20.0f);
            const ClientDataFile::Flag &d = *cdf->getFlags()[1];
            CHECK(std::strcmp(d.getHardpointName().getString(), "flag") == 0 && d.getWindSpeedScale() == 1.0f && d.getMaxAnimationSpeed() == 10.0f);
        }
        if (cdf->getBanners().size() == 2)
        {
            const ClientDataFile::Banner &b = *cdf->getBanners()[0];
            CHECK(std::strcmp(b.getHardpointName().getString(), "banner_hp") == 0 && near(b.getLiftRadiansPerUnitSpeed(), rad(45)) && b.getWindSpeedScale() == 3.0f);
            const ClientDataFile::Banner &d = *cdf->getBanners()[1];
            CHECK(std::strcmp(d.getHardpointName().getString(), "banner") == 0 && near(d.getLiftRadiansPerUnitSpeed(), rad(90) / 10.0) && d.getMaxAnimationSpeed() == 10.0f);
        }
        cdf.reset();
        cdftest::uninstallFakeHooks();
    }

    void testListBinding()
    {
        std::printf("-- ClientDataFile::create / ClientDataTemplateList\n");
        ClientDataFile *created = ClientDataFile::create("clientdata/created.cdf");
        CHECK(created != nullptr);
        if (created)
            CHECK(std::strcmp(created->getName(), "clientdata/created.cdf") == 0);
        delete created;

        std::map<std::string, std::vector<uint8_t> > files;
        files["clientdata/listed.cdf"] = makeCdf([](IffBuilder &b) { b.beginChunk("ASND").cstr("sound/listed.snd").end(); });
        ObjectTemplateSupport::setFileOpener([&files](const std::string &name, std::vector<uint8_t> &out) {
            std::map<std::string, std::vector<uint8_t> >::const_iterator i = files.find(name);
            if (i == files.end()) return false;
            out = i->second;
            return true;
        });
        ClientDataTemplateList::install();
        ClientDataTemplateList::assignBinding(TAG_STR("CLDF"), &ClientDataFile::create);
        const ClientDataFile *a = ClientDataTemplateList::fetch("CLIENTDATA\\Listed.CDF");
        CHECK(a != nullptr);
        if (a)
        {
            CHECK(a->getAmbientSoundFileName() != nullptr && *a->getAmbientSoundFileName() == "sound/listed.snd");
            CHECK_EQ(a->getReferenceCount(), 1);
            const ClientDataFile *b = ClientDataTemplateList::fetch("clientdata/listed.cdf");
            CHECK(a == b && a->getReferenceCount() == 2);
        }
        CHECK(ClientDataTemplateList::fetch("clientdata/nothing.cdf") == nullptr);
        ClientDataTemplateList::remove();
        ObjectTemplateSupport::setFileOpener(ObjectTemplateSupport::FileOpener());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&sink);

    testEmpty();
    testChildObjects();
    testLights();
    testDamageOnOffCustomization();
    testEvents();
    testBlocksAndDuplicates();
    testWearableFlagBanner();
    testListBinding();

    std::printf("client_data_file_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
