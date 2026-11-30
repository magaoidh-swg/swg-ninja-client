// cuioverlays_unit_test.cpp -- behaviour of the world overlays (object text, chat bubbles, socials) with known answers, on synthetic
// objects through a recording CuiOverlayHost.
#include "CuiAnimationManager.h"
#include "CuiChatBubbleManager.h"
#include "CuiDamageManager.h"
#include "CuiObjectTextManager.h"
#include "CuiOverlayHost.h"
#include "CuiSocialsParser.h"
#include "CuiUtils.h"
#include "TestHostBase.h"
#include "TestHarness.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace CuiOverlay;

namespace
{
    // every object is an entry of `objects`; the handle is a pointer to it
    struct FakeHost : TestHostBase
    {
        std::map<int64_t, ObjectInfo> objects;
        std::vector<std::string> log;
        ObjectHandle player = nullptr;
        bool scene = true;
        DamageDisplaySettings settings;

        ObjectHandle handleOf(int64_t id) const
        {
            const std::map<int64_t, ObjectInfo>::const_iterator it = objects.find(id);
            return it == objects.end() ? nullptr : &it->second;
        }
        ObjectHandle getPlayer() override { return player; }
        bool hasScene() override { return scene; }
        ObjectHandle findObject(int64_t id) override { return handleOf(id); }
        bool describe(ObjectHandle h, ObjectInfo &info) override
        {
            if (!h)
                return false;
            info = *static_cast<const ObjectInfo *>(h);
            return true;
        }
        DamageDisplaySettings getDamageDisplaySettings() override { return settings; }
        void addFlyText(ObjectHandle h, const Unicode::String &text, float fade, const float *argb, float scale, bool isPlayer, bool a, bool b) override
        {
            char buf[256];
            std::snprintf(buf, sizeof(buf), "fly id=%lld [%s] fade=%g argb=%g,%g,%g,%g scale=%g player=%d %d%d", static_cast<long long>(static_cast<const ObjectInfo *>(h)->id),
                          Unicode::wideToNarrow(text).c_str(), fade, argb[0], argb[1], argb[2], argb[3], scale, isPlayer ? 1 : 0, a ? 1 : 0, b ? 1 : 0);
            log.push_back(buf);
        }
        void faceTowards(ObjectHandle, const Vector &) override { log.push_back("face"); }
        void playAnimationWithFaceTracking(ObjectHandle, const std::string &e, ObjectHandle) override { log.push_back("track " + e); }
        void playAction(ObjectHandle, const std::string &e) override { log.push_back("action " + e); }
    };

    ObjectInfo &add(FakeHost &host, int64_t id)
    {
        ObjectInfo &o = host.objects[id];
        o.id = id;
        return o;
    }

    void testHamColor()
    {
        float c[4];
        CuiDamageManager::findHamColor(c, 10, 0, 0);
        CHECK(c[0] == 1.0f && c[1] == 1.0f && c[2] == 0.0f && c[3] == 0.0f);       // pure health: red
        CuiDamageManager::findHamColor(c, 0, 10, 0);
        CHECK(c[1] == 0.0f && c[2] == 1.0f && c[3] == 0.0f);                       // action: green
        CuiDamageManager::findHamColor(c, 0, 0, 10);
        CHECK(c[1] == 0.0f && c[2] == 0.0f && c[3] == 1.0f);                       // mind: blue
        CuiDamageManager::findHamColor(c, 10, 10, 10);
        CHECK(c[1] == 1.0f && c[2] == 1.0f && c[3] == 1.0f);                       // ties go to health; the others blend in by their ratio (1.0)
        CuiDamageManager::findHamColor(c, 20, 5, 0);
        CHECK(c[1] == 1.0f && c[2] == 0.25f && c[3] == 0.0f);
    }

    void testDamageFlow()
    {
        FakeHost host;
        add(host, 100).isCreature = true;
        add(host, 101).isCreature = true;
        host.player = host.handleOf(100);
        host.settings.deferTime = 0.5f;
        CuiOverlayHost::set(&host);

        CuiDamageManager::install();
        CHECK(CuiDamageManager::isInstalled());

        const int dmg[3] = { 7, 3, 0 };
        CuiDamageManager::onCreatureDamageTaken(host.handleOf(101), dmg);
        CHECK_EQ(static_cast<int>(CuiDamageManager::getDeferredCount()), 1);
        CuiDamageManager::update(0.25f);
        CHECK(host.log.empty());                                        // still waiting
        CuiDamageManager::update(0.25f);
        CHECK_EQ(static_cast<int>(host.log.size()), 1);
        CHECK(host.log.empty() || host.log[0].find("[-10]") != std::string::npos);        // the sum of the three attributes
        CHECK(host.log.empty() || host.log[0].find("fade=3") != std::string::npos);
        CHECK_EQ(static_cast<int>(CuiDamageManager::getDeferredCount()), 0);

        const int none[3] = { 0, 0, 0 };
        CuiDamageManager::onCreatureDamageTaken(host.handleOf(101), none);
        CHECK_EQ(static_cast<int>(CuiDamageManager::getDeferredCount()), 0);
        host.settings.showForOthers = false;
        CuiDamageManager::onCreatureDamageTaken(host.handleOf(101), dmg);
        CHECK_EQ(static_cast<int>(CuiDamageManager::getDeferredCount()), 0);
        CuiDamageManager::onCreatureDamageTaken(host.handleOf(100), dmg);           // the player's own damage still shows
        CHECK_EQ(static_cast<int>(CuiDamageManager::getDeferredCount()), 1);
        host.scene = false;                                                         // without a scene nothing is queued
        CuiDamageManager::onCreatureDamageTaken(host.handleOf(100), dmg);
        CHECK_EQ(static_cast<int>(CuiDamageManager::getDeferredCount()), 1);
        host.scene = true;
        // the creature vanished before the wait ran out: the entry is dropped silently
        host.log.clear();
        host.objects.erase(100);
        host.player = host.handleOf(101);
        CuiDamageManager::update(1.0f);
        CHECK(host.log.empty());
        CHECK_EQ(static_cast<int>(CuiDamageManager::getDeferredCount()), 0);

        // tangible objects: white, free standing or inside a ship, not hidden, not a child
        ObjectInfo &crate = add(host, 200);
        host.log.clear();
        CuiDamageManager::onTangibleDamageTaken(host.handleOf(200), 12);
        CHECK_EQ(static_cast<int>(host.log.size()), 1);
        CHECK(host.log.empty() || host.log[0].find("[-12]") != std::string::npos);
        CHECK(host.log.empty() || host.log[0].find("argb=1,1,1,1") != std::string::npos);
        crate.condition = 0x100;                                                    // hidden bit
        host.log.clear();
        CuiDamageManager::onTangibleDamageTaken(host.handleOf(200), 12);
        CHECK(host.log.empty());
        crate.condition = 0;
        crate.isChildObject = true;
        CuiDamageManager::onTangibleDamageTaken(host.handleOf(200), 12);
        CHECK(host.log.empty());
        crate.isChildObject = false;
        crate.hasContainerProperty = true;                                          // carried by a non ship object: nothing
        CuiDamageManager::onTangibleDamageTaken(host.handleOf(200), 12);
        CHECK(host.log.empty());
        crate.containerOwnerIsClientObject = true;
        crate.containerOwnerGameObjectType = 0x10000;                               // inside a ship
        CuiDamageManager::onTangibleDamageTaken(host.handleOf(200), 12);
        CHECK_EQ(static_cast<int>(host.log.size()), 1);

        CuiDamageManager::remove();
        CHECK(!CuiDamageManager::isInstalled());
        CuiOverlayHost::set(nullptr);
    }

    void testAnimation()
    {
        FakeHost host;
        ObjectInfo &a = add(host, 1);
        add(host, 2);
        a.isCreature = true;
        a.uprightPosture = true;
        a.hasController = true;
        a.hasSkeletalAppearance = true;
        CuiOverlayHost::set(&host);
        const ObjectHandle ha = host.handleOf(1), hb = host.handleOf(2);

        CHECK(!CuiAnimationManager::attemptPlayEmote(ha, hb, ""));
        CHECK(!CuiAnimationManager::attemptPlayEmote(ha, hb, "~"));
        CHECK(!CuiAnimationManager::isValidEmote(ha, hb, ""));
        CHECK(!CuiAnimationManager::isValidEmote(ha, hb, "~x"));
        CHECK(CuiAnimationManager::isValidEmote(ha, hb, "wave"));

        // an upright creature with a controller and a target: face (standing still) and play with tracking
        CHECK(CuiAnimationManager::attemptPlayEmote(ha, hb, "wave"));
        CHECK(host.log.size() == 2 && host.log[0] == "face" && host.log[1] == "track wave");

        host.log.clear();                                                           // moving: no turning
        host.objects[1].currentSpeed = 2.0f;
        CHECK(CuiAnimationManager::attemptPlayEmote(ha, hb, "wave"));
        CHECK(host.log.size() == 1 && host.log[0] == "track wave");

        host.log.clear();                                                           // lying down: body emotes are refused, facial ones go on
        host.objects[1].uprightPosture = false;
        CHECK(!CuiAnimationManager::attemptPlayEmote(ha, hb, "wave"));
        CHECK(host.log.empty());
        CHECK(CuiAnimationManager::attemptPlayEmote(ha, hb, "FACE_smile"));
        CHECK(host.log.size() == 1);

        host.log.clear();                                                           // no target: the action plays on the skeleton
        host.objects[1].uprightPosture = true;
        CHECK(CuiAnimationManager::attemptPlayEmote(ha, nullptr, "bow"));
        CHECK(host.log.size() == 1 && host.log[0] == "action bow");

        host.log.clear();                                                           // no skeleton and no way to track: nothing
        host.objects[1].hasSkeletalAppearance = false;
        CHECK(!CuiAnimationManager::attemptPlayEmote(ha, nullptr, "bow"));
        CHECK(host.log.empty());
        CuiOverlayHost::set(nullptr);
    }

    void testEmoticonHelpers()
    {
        std::vector<Unicode::String> v;
        CuiSocialsParser::findCasingPermutations(Unicode::narrowToWide("ab"), 0, v);
        CHECK_EQ(static_cast<int>(v.size()), 4);
        if (v.size() == 4)
            CHECK(Unicode::wideToNarrow(v[0]) == "AB" && Unicode::wideToNarrow(v[1]) == "Ab" && Unicode::wideToNarrow(v[2]) == "aB" && Unicode::wideToNarrow(v[3]) == "ab");
        v.clear();
        CuiSocialsParser::findCasingPermutations(Unicode::narrowToWide(":p"), 0, v);
        CHECK_EQ(static_cast<int>(v.size()), 4);                                    // every position doubles the list, letters or not
        CHECK(CuiSocialsParser::isAlphabeticOnly(Unicode::narrowToWide("AbZz")));
        CHECK(!CuiSocialsParser::isAlphabeticOnly(Unicode::narrowToWide("a1")));
        CHECK(!CuiSocialsParser::isAlphabeticOnly(Unicode::narrowToWide(":)")));
        CHECK(CuiSocialsParser::isAlphabeticOnly(Unicode::String()));
        CHECK(CuiSocialsParser::findEmoticon(Unicode::narrowToWide(":)")) == 0);    // not installed
    }

    void testNameRender()
    {
        FakeHost host;
        add(host, 300);
        CuiOverlayHost::set(&host);
        const ObjectHandle h = host.handleOf(300);
        CHECK(CuiObjectTextManager::setNameRender(h, true, 0.0f, 0.0f, false));      // new entry, infinite
        CHECK(CuiObjectTextManager::getNameMap().count(300) == 1);
        CHECK(!CuiObjectTextManager::setNameRender(h, true, 0.0f, 5.0f, false));     // an infinite entry is not overridden
        CHECK(CuiObjectTextManager::setNameRender(h, false, 0.0f, 0.0f, false));     // turned off
        CHECK(CuiObjectTextManager::getNameMap().count(300) == 0);
        CHECK(!CuiObjectTextManager::setNameRender(h, false, 0.0f, 0.0f, false));    // nothing to turn off

        CuiObjectTextManager::setObjectHeadPointOffset(300, 17);
        int last = -1;
        CHECK(CuiObjectTextManager::getObjectHeadPointOffset(300, &last) == 17);
        CuiObjectTextManager::setObjectHeadPointOffset(0, 5);                        // an invalid id is ignored
        CHECK(CuiObjectTextManager::getObjectHeadPointOffset(0, nullptr) == 0);
        CHECK(CuiObjectTextManager::getObjectHeadPointMaxY(999, nullptr) == 10000);  // an unknown id has the default maximum
        CuiOverlayHost::set(nullptr);
    }
}

int main()
{
    testHamColor();
    testDamageFlow();
    testAnimation();
    testEmoticonHelpers();
    testNameRender();
    CHECK(CuiChatBubbleManager::getFlags() == 0);
    std::printf("cuioverlays_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
