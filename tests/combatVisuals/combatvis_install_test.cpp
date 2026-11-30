// combatvis_install_test -- the integration of the combat visuals into the client (src/client/game/combatVisuals/CombatVisualsInstall.cpp):
// the special move effect of the combat playback (queueSpecialMoveEffect / setupSpecialMoveEffect) through the real GameScheduler, TimerObject,
// AppearanceTemplateList and CombatSpecialMoveVisualData, and the bindings of the lightsaber seams and of CuiIoWin's scene render hooks.
// The expectations follow the behaviour of the original:
//   queueSpecialMoveEffect: GameScheduler::addCallback(setupSpecialMoveEffect, context, 0.75 s) -- 45 ticks at 60 per second
//   setupSpecialMoveEffect: target gone -> nothing; lookup miss or NULL name -> nothing; `fcomp 0.0; test ah, 0x41; jnp skip`: value < 0 and value == 0 stop, a positive
//   value and a NaN go on; createAppearance(name) NULL -> nothing; else new TimerObject(value, false), RenderWorld notifications, setAppearance, attachToObject_p(target, true)
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CombatPlaybackExternals.h"
#include "CombatSpecialMoveVisualData.h"
#include "CombatVisualsInstall.h"
#include "ConfigFile.h"
#include "CrcString.h"
#include "CrcStrings.h"
#include "CuiIoWin.h"
#include "EffectTestSupport.h"
#include "ExtentList.h"
#include "Fatal.h"
#include "GameScheduler.h"
#include "LightsaberCollisionManager.h"
#include "LightsaberExternals.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Tag.h"
#include "TestHarness.h"
#include "TimerObject.h"
#include "Transform.h"
#include "Watcher.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace
{
    const Tag TAG_TSTA = TAG(T, S, T, A);

    AppearanceTemplate *createTestTemplate(const char *fileName, Iff *)
    {
        return new AppearanceTemplate(fileName);   // base createAppearance: a plain Appearance of this template
    }

    std::vector<uint8_t> testAppearanceFile()
    {
        IffBuilder b;
        b.beginForm("TSTA");
        b.beginChunk("DATA");
        b.u8(0);
        b.end();
        b.end();
        return b.bytes();
    }

    void addMove(IffBuilder &b, unsigned id, const char *name, float value)
    {
        b.beginChunk("MOVE");
        b.u8(id).cstr(name).f32(value);
        b.end();
    }

    TimerObject *onlyTimerChild(Object &target)
    {
        if (target.getNumberOfChildObjects() != 1)
            return nullptr;
        return dynamic_cast<TimerObject *>(target.getChildObject(0));
    }

    void runScheduler(float seconds) { GameScheduler::alter(seconds); }

    void testSpecialMoveEffect(const LooseFiles &files)
    {
        CombatVisualsInstall::installSpecialMoveVisuals(files.vfs());
        CHECK(CombatSpecialMoveVisualData::isInstalled());
        CHECK_EQ(CombatSpecialMoveVisualData::getCount(), 5);
        CHECK(CombatPlaybackExternals::hooks().queueSpecialMoveEffect == &CombatVisualsInstall::queueSpecialMoveEffect);

        // id 1: lifetime 2.5 -> a TimerObject child with the appearance, after 0.75 s (45 ticks), not before
        {
            Object target;
            CombatPlaybackExternals::hooks().queueSpecialMoveEffect(target, 1);
            CHECK_EQ(target.getNumberOfChildObjects(), 0);
            runScheduler(0.5f);   // 30 ticks
            CHECK_EQ(target.getNumberOfChildObjects(), 0);
            runScheduler(0.5f);   // 60 ticks >= 45
            TimerObject *const timer = onlyTimerChild(target);
            CHECK(timer != nullptr);
            if (timer)
            {
                CHECK_EQ(timer->getExpireTime(), 2.5f);
                CHECK(timer->isChildObject());
                CHECK(timer->getAppearance() != nullptr);
                if (timer->getAppearance() && timer->getAppearance()->getAppearanceTemplate())
                    CHECK_STR(timer->getAppearance()->getAppearanceTemplate()->getName(), "appearance/move_one.tsa");
            }
        }
        // ids 3 (-1.0) and 200 (0.0): stopped by the `jnp` (one of C0 / C3 set); id 2: not in the table
        {
            Object target;
            CombatVisualsInstall::queueSpecialMoveEffect(target, 3);
            CombatVisualsInstall::queueSpecialMoveEffect(target, 200);
            CombatVisualsInstall::queueSpecialMoveEffect(target, 2);
            runScheduler(1.0f);
            CHECK_EQ(target.getNumberOfChildObjects(), 0);
        }
        // id 7 (NaN): C0 and C3 both set, even parity -> goes on like a positive lifetime
        {
            Object target;
            CombatVisualsInstall::queueSpecialMoveEffect(target, 7);
            runScheduler(1.0f);
            TimerObject *const timer = onlyTimerChild(target);
            CHECK(timer != nullptr);
            if (timer)
                CHECK(std::isnan(timer->getExpireTime()));
        }
        // the smallest positive value goes on
        {
            Object target;
            CombatVisualsInstall::queueSpecialMoveEffect(target, 4);
            runScheduler(1.0f);
            TimerObject *const timer = onlyTimerChild(target);
            CHECK(timer != nullptr);
            if (timer)
                CHECK_EQ(timer->getExpireTime(), std::numeric_limits<float>::denorm_min());
        }
        // the target goes away before the callback: the watcher is nulled, nothing is created
        {
            Object *const target = new Object;
            CombatVisualsInstall::queueSpecialMoveEffect(*target, 1);
            delete target;
            runScheduler(1.0f);
            CHECK(true);
        }
        // two queued effects on one target: two children
        {
            Object target;
            CombatVisualsInstall::queueSpecialMoveEffect(target, 1);
            CombatVisualsInstall::queueSpecialMoveEffect(target, 7);
            runScheduler(1.0f);
            CHECK_EQ(target.getNumberOfChildObjects(), 2);
        }
    }

    void testLightsaberAndBloomBindings()
    {
        ConfigFile config;
        CombatVisualsInstall::installLightsabersAndBloom(config);
        CHECK(LightsaberCollisionManager::isInstalled());
        CHECK(static_cast<bool>(CuiIoWin::services().preSceneRender));
        CHECK(static_cast<bool>(CuiIoWin::services().postSceneRender));
        // the bloom option is off (no LocalMachineOptionManager): the pre / post calls only set the viewport, no render target
        CHECK(LightsaberExternals::hooks().createBladeAppearance != nullptr);
        // BeamAppearance::install has not run in this program: the blade hook falls back to the logged UNIMPLEMENTED default (NULL blade)
        const int before = LightsaberExternals::getUnimplementedCount();
        CHECK(LightsaberExternals::hooks().createBladeAppearance(0.1f, nullptr) == nullptr);
        CHECK(LightsaberExternals::getUnimplementedCount() > before);
        // the per frame update runs once the manager is installed (no blades: nothing to do)
        CombatVisualsInstall::update(0.016f);
        CHECK(true);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        PerThreadData::install();
        Transform::install();
        MemoryBlockManager::install(false);
        PersistentCrcString::install();
        CrcLowerString::install();
        WatchedByList::install();
        FoundationDebug::setThrowOnFatal(true);
        Object::install(false);
        ExtentList::install();
        ObjectExternals::installCollisionExtentHooks();
        GameScheduler::install();
        TimerObject::install();

        LooseFiles files("swg_combatvis_install");
        files.write("appearance/move_one.tsa", testAppearanceFile());
        {
            IffBuilder b;
            b.beginForm("CSMV");
            b.beginForm("0000");
            addMove(b, 1, "appearance/move_one.tsa", 2.5f);
            addMove(b, 3, "appearance/move_one.tsa", -1.0f);
            addMove(b, 200, "appearance/move_one.tsa", 0.0f);
            addMove(b, 7, "appearance/move_one.tsa", std::numeric_limits<float>::quiet_NaN());
            addMove(b, 4, "appearance/move_one.tsa", std::numeric_limits<float>::denorm_min());
            b.end();
            b.end();
            files.write("combat/special_move_visuals.iff", b.bytes());
        }
        AppearanceTemplateList::setTreeFile(&files.vfs());
        AppearanceTemplateList::install(false, false);
        AppearanceTemplateList::assignBinding(TAG_TSTA, &createTestTemplate);

        testSpecialMoveEffect(files);
        testLightsaberAndBloomBindings();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("combatvis_install_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
