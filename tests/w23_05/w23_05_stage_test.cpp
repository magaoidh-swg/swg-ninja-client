// w23_05_stage_test -- the hyperspace stages (src/client/game/spaceControl/HyperspaceStages.{h,cpp}):
// the layouts, the stage data of scene/hyperspace.iff (a synthetic file in the original's chunk layout), the sound cache with its exit chain entry, the helpers,
// the stage clocks and the begin / finish flow on a REAL ShipObject, CockpitCamera and ClientWorld (the seams stand for the particle appearance, the client
// effect, the sound and the space environment).  The expectations are derived by hand.
#include "TestHarness.h"

#include "ShipObject.h"   // first: ShipBitArray.h needs std::numeric_limits<>::max() before windows.h defines the max macro

#include "AlterResult.h"
#include "CameraExternals.h"
#include "CellProperty.h"
#include "ClientObjectExternals.h"
#include "ClientShipObjectTemplate.h"
#include "ClientWorld.h"
#include "CockpitCamera.h"
#include "ContainedByProperty.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GameCamera.h"
#include "HyperspaceStages.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ShipObjectExternals.h"
#include "ShipObjectInstall.h"
#include "SlotIdManager.h"
#include "IffSource.h"
#include "Tag.h"
#include "Transform.h"
#include "World.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace HS = HyperspaceStages;

namespace
{
    // ---- iff bytes -------------------------------------------------------------------------------------------------------------------------------------------------------
    void be32(std::vector<uint8_t> &v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back(static_cast<uint8_t>((x >> (8 * i)) & 0xff)); }
    void le32f(std::vector<uint8_t> &v, float f)
    {
        uint32_t x;
        std::memcpy(&x, &f, 4);
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<uint8_t>((x >> (8 * i)) & 0xff));
    }
    void str(std::vector<uint8_t> &v, const std::string &s) { v.insert(v.end(), s.begin(), s.end()); v.push_back(0); }
    std::vector<uint8_t> chunk(const char *tag, const std::vector<uint8_t> &payload)
    {
        std::vector<uint8_t> v(tag, tag + 4);
        be32(v, static_cast<uint32_t>(payload.size()));
        v.insert(v.end(), payload.begin(), payload.end());
        return v;
    }
    std::vector<uint8_t> form(const char *type, const std::vector<uint8_t> &children)
    {
        std::vector<uint8_t> v = {'F', 'O', 'R', 'M'};
        be32(v, static_cast<uint32_t>(children.size() + 4));
        v.insert(v.end(), type, type + 4);
        v.insert(v.end(), children.begin(), children.end());
        return v;
    }
    void append(std::vector<uint8_t> &a, const std::vector<uint8_t> &b) { a.insert(a.end(), b.begin(), b.end()); }

    std::vector<uint8_t> cockpitChunk(const char *tag, float time, const std::string &particle, const std::string &effect, float offset, const std::string &sound)
    {
        std::vector<uint8_t> p;
        le32f(p, time);
        str(p, particle);
        str(p, effect);
        le32f(p, offset);
        str(p, sound);
        return chunk(tag, p);
    }

    struct FileSpec
    {
        float disable;
        float enterTime, thirdTime, thirdSpeed, thirdRoll, leaveTime;
        std::string enterParticle, enterEffect, enterSound, thirdSound, leaveParticle, leaveEffect, leaveSound;
        float enterOffset, leaveOffset;
    };

    std::vector<uint8_t> hyperspaceFile(const FileSpec &s, const char *version = "0000")
    {
        std::vector<uint8_t> body;
        {
            std::vector<uint8_t> p;
            le32f(p, s.disable);
            append(body, chunk("DATA", p));
        }
        append(body, cockpitChunk("STG1", s.enterTime, s.enterParticle, s.enterEffect, s.enterOffset, s.enterSound));
        {
            std::vector<uint8_t> p;
            le32f(p, s.thirdTime);
            le32f(p, s.thirdSpeed);
            le32f(p, s.thirdRoll);
            str(p, s.thirdSound);
            append(body, chunk("STG2", p));
        }
        append(body, cockpitChunk("STG3", s.leaveTime, s.leaveParticle, s.leaveEffect, s.leaveOffset, s.leaveSound));
        return form("HYPR", form(version, body));
    }

    // FORM CPIT / FORM 0000: FRAM (empty name), ZOOM, FRST, 3OFF, 1OFF
    std::vector<uint8_t> cockpitCameraFile(const std::vector<float> &zooms, float firstPersonDistance)
    {
        std::vector<uint8_t> body;
        {
            std::vector<uint8_t> p;
            str(p, "");
            append(body, chunk("FRAM", p));
        }
        {
            std::vector<uint8_t> p;
            for (size_t i = 0; i < zooms.size(); ++i)
                le32f(p, zooms[i]);
            append(body, chunk("ZOOM", p));
        }
        {
            std::vector<uint8_t> p;
            le32f(p, firstPersonDistance);
            append(body, chunk("FRST", p));
        }
        {
            std::vector<uint8_t> p;
            le32f(p, 0.0f);
            le32f(p, 1.0f);
            le32f(p, -2.0f);
            append(body, chunk("3OFF", p));
        }
        {
            std::vector<uint8_t> p;
            le32f(p, 0.0f);
            le32f(p, 0.5f);
            le32f(p, 0.25f);
            append(body, chunk("1OFF", p));
        }
        return form("CPIT", form("0000", body));
    }

    std::map<std::string, std::vector<uint8_t> > g_files;
    std::vector<std::string> g_loadRequests;
    bool fakeLoadFile(const char *path, std::vector<uint8_t> &out)
    {
        g_loadRequests.push_back(path);
        std::map<std::string, std::vector<uint8_t> >::const_iterator i = g_files.find(path);
        if (i == g_files.end())
            return false;
        out = i->second;
        return true;
    }

    // ---- the seams ---------------------------------------------------------------------------------------------------------------------------------------------------------
    std::vector<std::string> g_fetchedSounds;
    std::vector<const SoundTemplate *> g_releasedSounds;
    std::vector<std::string> g_playedSounds;
    std::vector<std::string> g_createdAppearances;
    std::vector<std::string> g_fetchedEffects;
    int g_environmentDeactivations = 0;
    Object *g_player = nullptr;

    const SoundTemplate *fakeFetchSound(const char *path)
    {
        g_fetchedSounds.push_back(path);
        return reinterpret_cast<const SoundTemplate *>(static_cast<uintptr_t>(0x1000 + g_fetchedSounds.size()));
    }
    void fakeReleaseSound(const SoundTemplate *soundTemplate) { g_releasedSounds.push_back(soundTemplate); }
    void fakePlaySound(const char *path) { g_playedSounds.push_back(path); }
    Appearance *fakeCreateAppearance(const char *path) { g_createdAppearances.push_back(path); return nullptr; }
    const ClientEffectTemplate *fakeFetchEffect(const char *path) { g_fetchedEffects.push_back(path); return nullptr; }
    void fakeDeactivate() { ++g_environmentDeactivations; }
    Object *fakeGetPlayer() { return g_player; }

    void installFakes()
    {
        HS::resetServices();
        HS::Services &s = HS::services();
        s.fetchSoundTemplate = &fakeFetchSound;
        s.releaseSoundTemplate = &fakeReleaseSound;
        s.playSound = &fakePlaySound;
        s.createAppearance = &fakeCreateAppearance;
        s.fetchClientEffectTemplate = &fakeFetchEffect;
        s.deactivateSpaceEnvironment = &fakeDeactivate;
        s.getPlayer = &fakeGetPlayer;
        g_fetchedSounds.clear();
        g_releasedSounds.clear();
        g_playedSounds.clear();
        g_createdAppearances.clear();
        g_fetchedEffects.clear();
        g_environmentDeactivations = 0;
    }

    // ---- the environment (the recipe of tests/shipObject) --------------------------------------------------------------------------------------------------------
    void be32s(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunks(const char *tag, const std::string &payload) { std::string s(tag, 4); be32s(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string forms(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32s(s, static_cast<uint32_t>(children.size() + 4));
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

    void addSlot(std::string &data, const char *name)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += '\0';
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
        addSlot(slots, "ship_pilot");
        addSlot(slots, "ship_droid");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = forms("0006", chunks("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        Random::install(12345);
        ClientObjectExternals::resetHooks();
        ShipObjectExternals::resetHooks();
        ShipObjectInstall::installShipObject();
    }

    ShipObject *makeShip(ClientShipObjectTemplate *&t)
    {
        t = new ClientShipObjectTemplate("object/ship/test/shared_ship.iff");
        return dynamic_cast<ShipObject *>(t->createObject());
    }

    bool sameBits(float a, float b) { return std::memcmp(&a, &b, 4) == 0; }

    FileSpec sampleSpec()
    {
        FileSpec s;
        s.disable = 7.5f;
        s.enterTime = 2.0f;
        s.thirdTime = 4.0f;
        s.thirdSpeed = 10.0f;
        s.thirdRoll = 0.5f;
        s.leaveTime = 3.0f;
        s.enterParticle = "particle/pt_hyperspace_enter.prt";
        s.enterEffect = "clienteffect/hyperspace_enter.cef";
        s.enterSound = "sound/hyperspace_enter.snd";
        s.thirdSound = "sound/hyperspace_third.snd";
        s.leaveParticle = "particle/pt_hyperspace_leave.prt";
        s.leaveEffect = "clienteffect/hyperspace_leave.cef";
        s.leaveSound = "sound/hyperspace_leave.snd";
        s.enterOffset = 3.5f;
        s.leaveOffset = -1.25f;
        return s;
    }

    // ---- 1. layouts and constants ------------------------------------------------------------------------------------------------------------------------------------------
    void testConstants()
    {
        std::printf("-- layouts and constants\n");
#if defined(_M_IX86)
        CHECK_EQ(sizeof(HS::CockpitStage), static_cast<size_t>(0x28));
        CHECK_EQ(sizeof(HS::CockpitLeaveStage), static_cast<size_t>(0x28));
        CHECK_EQ(sizeof(HS::ThirdPersonStage), static_cast<size_t>(0x1c));
        CHECK_EQ(sizeof(HS::Stage), static_cast<size_t>(4));
#endif
        // the camera offset direction is initialised to (0, 0.1, -1) and the seconds to disable other objects to 5
        const Vector direction = HS::getCameraOffsetDirection();
        CHECK(sameBits(direction.x, 0.0f));
        CHECK(sameBits(direction.y, 0.1f));
        CHECK(sameBits(direction.z, -1.0f));
        CHECK(sameBits(HS::getSecondsToDisableOtherObjects(), 5.0f));
        // the cell names: "cockpit", "bridge", end
        const char *const *names = HS::cockpitCellNames();
        CHECK_STR(names[0], "cockpit");
        CHECK_STR(names[1], "bridge");
        CHECK(names[2] == nullptr);
        // before any file: the stage data statics are zero / empty
        CHECK(sameBits(HS::getEnterCockpitStageData().cockpitStageTime, 0.0f));
        CHECK(HS::getEnterCockpitStageData().particleAppearancePath.empty());
        CHECK(sameBits(HS::getThirdPersonStageData().hyperspaceSpeed, 0.0f));
        CHECK(!HS::isInstalled());
        CHECK_EQ(HS::getCachedSoundCount(), 0);
    }

    // ---- 2. the stage data and the sound cache ------------------------------------------------------------------------------------------------------------------------
    void testLoader()
    {
        std::printf("-- the iff loader and the sound cache\n");
        installFakes();
        CameraExternals::Hooks &hooks = CameraExternals::hooks();
        hooks.loadFile = &fakeLoadFile;

        // a missing file keeps the defaults and the load goes on to the sound cache (nothing to fetch)
        g_loadRequests.clear();
        CHECK(!HS::load());
        CHECK_EQ(g_loadRequests.size(), static_cast<size_t>(1));
        CHECK_STR(g_loadRequests[0].c_str(), "scene/hyperspace.iff");
        CHECK_EQ(HS::getCachedSoundCount(), 0);
        CHECK(sameBits(HS::getSecondsToDisableOtherObjects(), 5.0f));

        // the file: DATA, STG1, STG2, STG3 in the order the loader reads them
        const FileSpec spec = sampleSpec();
        g_files["scene/hyperspace.iff"] = hyperspaceFile(spec);
        CHECK(HS::load());
        CHECK(sameBits(HS::getSecondsToDisableOtherObjects(), 7.5f));
        const HS::CockpitStageData &enter = HS::getEnterCockpitStageData();
        CHECK(sameBits(enter.cockpitStageTime, 2.0f));
        CHECK_STR(enter.particleAppearancePath.c_str(), "particle/pt_hyperspace_enter.prt");
        CHECK_STR(enter.clientEffectTemplatePath.c_str(), "clienteffect/hyperspace_enter.cef");
        CHECK(sameBits(enter.particleOffset, 3.5f));
        CHECK_STR(enter.hyperspaceCockpitSoundPath.c_str(), "sound/hyperspace_enter.snd");
        const HS::ThirdPersonStageData &third = HS::getThirdPersonStageData();
        CHECK(sameBits(third.thirdPersonStageTime, 4.0f));
        CHECK(sameBits(third.hyperspaceSpeed, 10.0f));
        CHECK(sameBits(third.hyperspaceRadianRollsPerSecond, 0.5f));
        CHECK_STR(third.hyperspaceSoundPath.c_str(), "sound/hyperspace_third.snd");
        const HS::CockpitStageData &leave = HS::getLeaveCockpitStageData();
        CHECK(sameBits(leave.cockpitStageTime, 3.0f));
        CHECK_STR(leave.particleAppearancePath.c_str(), "particle/pt_hyperspace_leave.prt");
        CHECK_STR(leave.clientEffectTemplatePath.c_str(), "clienteffect/hyperspace_leave.cef");
        CHECK(sameBits(leave.particleOffset, -1.25f));
        CHECK_STR(leave.hyperspaceCockpitSoundPath.c_str(), "sound/hyperspace_leave.snd");

        // the cache: enter, leave, third person (the order of the three checks); every reference is released in the same order
        CHECK_EQ(g_fetchedSounds.size(), static_cast<size_t>(3));
        CHECK_STR(g_fetchedSounds[0].c_str(), "sound/hyperspace_enter.snd");
        CHECK_STR(g_fetchedSounds[1].c_str(), "sound/hyperspace_leave.snd");
        CHECK_STR(g_fetchedSounds[2].c_str(), "sound/hyperspace_third.snd");
        CHECK_EQ(HS::getCachedSoundCount(), 3);
        HS::remove();
        CHECK_EQ(g_releasedSounds.size(), static_cast<size_t>(3));
        CHECK(g_releasedSounds.size() == 3 && g_releasedSounds[0] == reinterpret_cast<const SoundTemplate *>(0x1001) &&
              g_releasedSounds[1] == reinterpret_cast<const SoundTemplate *>(0x1002) && g_releasedSounds[2] == reinterpret_cast<const SoundTemplate *>(0x1003));
        CHECK_EQ(HS::getCachedSoundCount(), 0);
        HS::remove();                                                       // the vector is empty: nothing is released twice
        CHECK_EQ(g_releasedSounds.size(), static_cast<size_t>(3));

        // another version of the HYPR form is not read (the original only formats the location into a buffer)
        FileSpec other = sampleSpec();
        other.disable = 99.0f;
        other.enterTime = 50.0f;
        g_files["scene/hyperspace.iff"] = hyperspaceFile(other, "0001");
        g_fetchedSounds.clear();
        CHECK(HS::load());
        CHECK(sameBits(HS::getSecondsToDisableOtherObjects(), 7.5f));
        CHECK(sameBits(HS::getEnterCockpitStageData().cockpitStageTime, 2.0f));
        CHECK_EQ(g_fetchedSounds.size(), static_cast<size_t>(3));           // the cache is filled from the data that is there
        HS::remove();

        // empty sound names are not fetched
        FileSpec silent = sampleSpec();
        silent.enterSound.clear();
        silent.leaveSound.clear();
        silent.thirdSound.clear();
        g_files["scene/hyperspace.iff"] = hyperspaceFile(silent);
        g_fetchedSounds.clear();
        CHECK(HS::load());
        CHECK_EQ(g_fetchedSounds.size(), static_cast<size_t>(0));
        CHECK_EQ(HS::getCachedSoundCount(), 0);
        CHECK(HS::getEnterCockpitStageData().hyperspaceCockpitSoundPath.empty());

        // only the third person sound: one fetch
        FileSpec onlyThird = sampleSpec();
        onlyThird.enterSound.clear();
        onlyThird.leaveSound.clear();
        g_files["scene/hyperspace.iff"] = hyperspaceFile(onlyThird);
        CHECK(HS::load());
        CHECK_EQ(g_fetchedSounds.size(), static_cast<size_t>(1));
        CHECK_STR(g_fetchedSounds[0].c_str(), "sound/hyperspace_third.snd");
        HS::remove();

        // load_0000 straight on an Iff
        {
            Iff iff(hyperspaceFile(sampleSpec()));
            CHECK(iff.enterForm(TAG(H, Y, P, R)));
            CHECK(iff.getCurrentName() == TAG(0, 0, 0, 0));
            HS::load_0000(iff);
            iff.exitForm();
            CHECK(iff.atEndOfForm());
        }
    }

    // ---- 3. install / exit chain --------------------------------------------------------------------------------------------------------------------------------------
    void testInstall()
    {
        std::printf("-- install registers the exit chain entry\n");
        installFakes();
        g_files["scene/hyperspace.iff"] = hyperspaceFile(sampleSpec());
        CameraExternals::hooks().loadFile = &fakeLoadFile;
        CHECK(!HS::isInstalled());
        HS::install();
        CHECK(HS::isInstalled());
        CHECK_EQ(HS::getCachedSoundCount(), 3);
        CHECK(g_releasedSounds.empty());
        ExitChain::quit();                                                  // runs the entries: HyperspaceIoWinNamespace::remove releases the cache
        CHECK(!HS::isInstalled());
        CHECK_EQ(HS::getCachedSoundCount(), 0);
        CHECK_EQ(g_releasedSounds.size(), static_cast<size_t>(3));
    }

    // ---- 4. the helpers -----------------------------------------------------------------------------------------------------------------------------------------------------------
    void testHelpers()
    {
        std::printf("-- helpers\n");
        CHECK(HS::findTopMostRootObject(nullptr) == nullptr);
        std::printf("   null ok\n");

        Object *a = new Object;
        Object *b = new Object;
        Object *c = new Object;
        CHECK(HS::findTopMostRootObject(a) == a);
        std::printf("   plain ok\n");
        a->addChildObject_o(b);
        b->addChildObject_o(c);
        CHECK(HS::findTopMostRootObject(c) == a);
        CHECK(HS::findTopMostRootObject(b) == a);
        CHECK(HS::findTopMostRootObject(a) == a);

        std::printf("   chain ok\n");
        // a contained object: the root is the container's root (the ContainedByProperty names the container by its network id)
        Object *container = new Object;
        container->setNetworkId(NetworkId(4001));
        Object *item = new Object;
        item->setNetworkId(NetworkId(4002));
        item->addProperty(*new ContainedByProperty(*item, container));
        CHECK(item->getContainedByProperty() != nullptr);
        CHECK(HS::findTopMostRootObject(item) == container);
        std::printf("   container ok\n");
        // a container that is a child of another object: the loop goes up again
        Object *carrier = new Object;
        carrier->addChildObject_o(container);
        CHECK(HS::findTopMostRootObject(item) == carrier);

        // the camera cell of a ship without a portal property is the ship's parent cell
        ClientShipObjectTemplate *t = nullptr;
        ShipObject *ship = makeShip(t);
        CHECK(ship != nullptr);
        if (ship)
        {
            CHECK(ship->getPortalProperty() == nullptr);
            CHECK(HS::findShipCameraCell(ship) == ship->getParentCell());
            CHECK(HS::findShipCameraCell(ship) != nullptr);
        }
        delete ship;
        delete t;
        delete item;
        delete carrier;
        // the carrier deletes its child objects: the container
        delete a;
    }

    // ---- 5. the stage clocks ------------------------------------------------------------------------------------------------------------------------------------------------------
    void testClocks()
    {
        std::printf("-- stage clocks\n");
        installFakes();
        HS::CockpitStageData enter;
        enter.cockpitStageTime = 2.0f;
        HS::CockpitStageData leave;
        leave.cockpitStageTime = 3.0f;
        HS::ThirdPersonStageData third;
        third.thirdPersonStageTime = 4.0f;
        HS::setStageDataForTesting(enter, third, leave, 1.0f);

        HS::Stage *stage = new HS::CockpitStage(nullptr, nullptr);
        CHECK(!stage->isDone());
        stage->alter(1.5f);
        stage->alter(0.5f);
        CHECK(!stage->isDone());                                            // 2.0 < 2.0 is false: the stage ends on the NEXT alter
        stage->alter(0.001f);
        CHECK(stage->isDone());
        stage->begin();                                                      // no camera, no ship: nothing happens (begin tests both watchers)
        CHECK(g_playedSounds.empty());
        delete stage;

        HS::CockpitLeaveStage *leaveStage = new HS::CockpitLeaveStage(nullptr, nullptr);
        stage = leaveStage;
        stage->alter(2.5f);
        CHECK(!stage->isDone());                                            // the leave data: 3.0
        stage->alter(0.75f);
        CHECK(stage->isDone());
        CHECK(sameBits(leaveStage->getElapsedTime(), 3.25f));
        delete stage;

        // the third person stage counts its time only while both watchers are set (alter does everything inside the test)
        HS::ThirdPersonStage *thirdStage = new HS::ThirdPersonStage(nullptr, nullptr);
        stage = thirdStage;
        stage->alter(10.0f);
        CHECK(sameBits(thirdStage->getElapsedTime(), 0.0f));
        CHECK(!stage->isDone());
        delete stage;
    }

    // ---- 6. disableOtherObjectsThisFrame ------------------------------------------------------------------------------------------------------------------------------
    std::vector<const Object *> g_hidden;
    void recordHide(Object *object) { g_hidden.push_back(object); }

    // ---- 7. the flows on a real world ------------------------------------------------------------------------------------------------------------------------------------------
    void testWorldFlows()
    {
        std::printf("-- begin / finish / disableOtherObjectsThisFrame on a ClientWorld\n");
        installFakes();
        ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        ClientWorld::install(&ClientWorld::defaultCollisionDetectionFunction);

        ClientShipObjectTemplate *t = nullptr;
        ShipObject *ship = makeShip(t);
        CHECK(ship != nullptr);
        if (!ship)
            return;
        ship->setNetworkId(NetworkId(5001));

        CameraExternals::hooks().renderWorldHideObject = &recordHide;

        // -- disableOtherObjectsThisFrame: lists 0 and 1, roots that are neither the ship nor the camera
        {
            Object *a = new Object;
            Object *b = new Object;
            Object *childOfShip = new Object;
            Object *childOfA = new Object;
            Object *ignored = new Object;
            GameCamera *camera = new GameCamera;
            ship->addChildObject_o(childOfShip);
            a->addChildObject_o(childOfA);
            World::addObject(a, WOL_Tangible);
            World::addObject(ship, WOL_Tangible);
            World::addObject(childOfShip, WOL_Tangible);
            World::addObject(b, WOL_TangibleNotTargetable);
            World::addObject(camera, WOL_TangibleNotTargetable);
            World::addObject(childOfA, WOL_TangibleNotTargetable);
            World::addObject(ignored, WOL_Intangible);                       // list 2 is not looked at
            g_hidden.clear();
            HS::disableOtherObjectsThisFrame(ship, camera);
            CHECK_EQ(g_hidden.size(), static_cast<size_t>(3));
            CHECK_EQ(static_cast<int>(std::count(g_hidden.begin(), g_hidden.end(), static_cast<const Object *>(a))), 2);   // a and the child of a (same root)
            CHECK_EQ(static_cast<int>(std::count(g_hidden.begin(), g_hidden.end(), static_cast<const Object *>(b))), 1);
            CHECK(std::count(g_hidden.begin(), g_hidden.end(), static_cast<const Object *>(ship)) == 0);
            CHECK(std::count(g_hidden.begin(), g_hidden.end(), static_cast<const Object *>(camera)) == 0);
            CHECK(std::count(g_hidden.begin(), g_hidden.end(), static_cast<const Object *>(ignored)) == 0);
            World::removeObject(a, WOL_Tangible);
            World::removeObject(ship, WOL_Tangible);
            World::removeObject(childOfShip, WOL_Tangible);
            World::removeObject(b, WOL_TangibleNotTargetable);
            World::removeObject(camera, WOL_TangibleNotTargetable);
            World::removeObject(childOfA, WOL_TangibleNotTargetable);
            World::removeObject(ignored, WOL_Intangible);
            delete camera;
            delete ignored;
            delete b;
            delete a;                                                        // deletes childOfA
            // childOfShip is deleted with the ship below
        }

        // -- the source camera: a cockpit camera with a zoom list (the 3rd person stage scales its offset by the maximum zoom)
        g_files["camera/test_cockpit.iff"] = cockpitCameraFile({ 2.0f, 5.0f, 10.0f }, 1.0f);
        CameraExternals::hooks().loadFile = &fakeLoadFile;
        CockpitCamera *source = new CockpitCamera;
        source->load("camera/test_cockpit.iff");
        CHECK(sameBits(source->getMaximumZoomOutSetting(), 10.0f));
        source->setNearPlane(2.5f);
        source->setFarPlane(7000.0f);
        source->setHorizontalFieldOfView(1.2f);

        HS::CockpitStageData enter;
        enter.cockpitStageTime = 2.0f;
        enter.particleAppearancePath = "particle/test.prt";
        enter.clientEffectTemplatePath = "clienteffect/test.cef";
        enter.particleOffset = 3.0f;
        enter.hyperspaceCockpitSoundPath = "sound/enter.snd";
        HS::CockpitStageData leave = enter;
        leave.hyperspaceCockpitSoundPath = "sound/leave.snd";
        leave.cockpitStageTime = 3.0f;
        HS::ThirdPersonStageData third;
        third.thirdPersonStageTime = 4.0f;
        third.hyperspaceSpeed = 10.0f;
        third.hyperspaceRadianRollsPerSecond = 0.5f;
        third.hyperspaceSoundPath = "sound/third.snd";
        HS::setStageDataForTesting(enter, third, leave, 1.0f);
        g_player = new Object;

        // CockpitStage::begin
        {
            HS::CockpitStage *stage = new HS::CockpitStage(source, ship);
            stage->begin();
            CHECK_EQ(g_playedSounds.size(), static_cast<size_t>(1));
            CHECK(g_playedSounds.size() == 1 && g_playedSounds[0] == "sound/enter.snd");
            CHECK_EQ(g_createdAppearances.size(), static_cast<size_t>(1));
            CHECK(g_createdAppearances.size() == 1 && g_createdAppearances[0] == "particle/test.prt");
            CHECK_EQ(g_fetchedEffects.size(), static_cast<size_t>(1));
            CHECK(g_fetchedEffects.size() == 1 && g_fetchedEffects[0] == "clienteffect/test.cef");
            GameCamera *const camera = stage->getCamera();
            CHECK(camera != nullptr);
            if (camera)
            {
                CHECK(camera->isActive());
                CHECK(camera->isInWorld());
                CHECK(camera->getParentCell() == HS::findShipCameraCell(ship));
                CHECK(sameBits(camera->getNearPlane(), 2.5f));
                CHECK(sameBits(camera->getFarPlane(), 7000.0f));
                CHECK(sameBits(camera->getHorizontalFieldOfView(), 1.2f));
                // the ship has no portal property: the player is hidden from the camera
                CHECK_EQ(camera->getNumberOfObjectsToHide(), 1);
                CHECK(camera->getNumberOfObjectsToHide() == 1 && camera->getObjectToHide(0) == g_player);
                // the hyperspace offset of the source camera (identity here) became the camera's transform
                const Transform &o2p = camera->getTransform_o2p();
                CHECK(sameBits(o2p.matrix[0][0], source->getHyperspaceCameraOffset().matrix[0][0]) && sameBits(o2p.matrix[1][3], source->getHyperspaceCameraOffset().matrix[1][3]));
            }
            CHECK(stage->getParticleObject() == nullptr);                    // the appearance seam answered null: no particle object
            CHECK(!stage->isDone());
            stage->alter(2.5f);
            CHECK(stage->isDone());
            stage->finish();
            if (camera)
                CHECK(!camera->isInWorld());                                 // ClientWorld::removeCamera
            delete stage;
        }

        // -- CockpitLeaveStage::begin plays the leave sound
        {
            g_playedSounds.clear();
            HS::CockpitLeaveStage *stage = new HS::CockpitLeaveStage(source, ship);
            stage->begin();
            CHECK(g_playedSounds.size() == 1 && g_playedSounds[0] == "sound/leave.snd");
            stage->finish();
            delete stage;
        }

        // -- ThirdPersonStage: begin places the camera behind the ship at maximumZoom * (0, 0.1, -1), alter flies the ship along its z axis and rolls it
        {
            g_playedSounds.clear();
            g_environmentDeactivations = 0;
            Transform shipTransform;
            shipTransform.setPosition_p(Vector(100.0f, 200.0f, 300.0f));
            ship->setTransform_o2p(shipTransform);
            HS::ThirdPersonStage *stage = new HS::ThirdPersonStage(source, ship);
            stage->begin();
            CHECK(g_playedSounds.size() == 1 && g_playedSounds[0] == "sound/third.snd");
            CHECK_EQ(g_environmentDeactivations, 1);                         // at the end of begin
            GameCamera *const camera = stage->getCamera();
            if (camera)
            {
                CHECK(camera->isActive() && camera->isInWorld());
                const Vector position = camera->getPosition_p();
                CHECK(sameBits(position.x, 100.0f));
                CHECK(sameBits(position.y, 201.0f));                         // 0.1 * 10
                CHECK(sameBits(position.z, 290.0f));                         // -1 * 10
                CHECK(sameBits(camera->getNearPlane(), 2.5f));
            }
            stage->alter(0.5f);
            CHECK(sameBits(stage->getElapsedTime(), 0.5f));
            const Vector moved = ship->getPosition_p();
            CHECK(sameBits(moved.z, 305.0f));                                // 10 m/s * 0.5 s along +z
            CHECK(!stage->isDone());
            stage->alter(3.5f);
            CHECK(!stage->isDone());                                         // 4.0 < 4.0
            stage->alter(0.25f);
            CHECK(stage->isDone());
            stage->finish();
            if (camera)
                CHECK(!camera->isInWorld());
            delete stage;
        }

        delete g_player;
        g_player = nullptr;
        delete source;
        delete ship;
        delete t;
        CameraExternals::hooks().renderWorldHideObject = nullptr;
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    testConstants();
    testLoader();
    testHelpers();
    testClocks();
    testWorldFlows();
    testInstall();
    std::printf("w23_05_stage_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
