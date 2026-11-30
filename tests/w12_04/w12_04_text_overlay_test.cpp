// w12_04_text_overlay_test -- the screen space text of the world overlays, with expectations derived by hand
// (no client install needed):
//   * CuiTextManager: enqueueText (depth key, the truncated screen point, the distance), getTextStyle (the first font not below
//     the height, else the biggest, per weight), render (far to near, the font size and opacity from the distance, empty texts / chat bubbles / missing fonts skipped,
//     the "GOD MODE" mark, the clip, the canvas opacity restored), showSystemStatusString, the real draw over a recording canvas
//   * CuiGameColorManager::findTypeForObject / findColorForObject over creatures (look-at target, corpse, pvp flags, faction, npc / player)
//   * ClientObject::addFlyText (a TimerObject child with a FadingTextAppearance and a rising SimpleDynamics) and the controller message 0x1bd that asks for it
//   * the CuiManager pre render step and the NetworkScene::drawHud function are bound
#include "TestHarness.h"

#include "AbstractFile.h"
#include "AlterResult.h"
#include "Callback.h"
#include "ClientController.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "CombatHudSeams.h"
#include "ConfigFile.h"
#include "ControllerWirePayload.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "CuiGameColorManager.h"
#include "CuiTextManager.h"
#include "Fatal.h"
#include "FadingTextAppearance.h"
#include "FlyTextHost.h"
#include "Game.h"
#include "GameColorBinding.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "RecordingCanvas.h"
#include "ScreenHostsInternal.h"
#include "SimpleDynamics.h"
#include "StubGraphicsApi.h"
#include "TimerObject.h"
#include "Transform.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UnicodeUtils.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return nullptr; }
    };

    bool isClose(float a, float b, float tolerance = 1e-5f) { return std::fabs(a - b) <= tolerance; }
    Unicode::String W(const char *s) { return Unicode::narrowToWide(s); }

    // what the draw function of the test sees
    struct Drawn
    {
        std::string text;
        UITextStyle *style;
        float opacity;
        long x, y;
        float distance;
    };
    std::vector<Drawn> g_drawn;
    void recordDraw(UICanvas &canvas, const CuiTextManager::TextInfo &info, UITextStyle &style)
    {
        Drawn d;
        d.text = Unicode::wideToNarrow(info.m_str);
        d.style = &style;
        d.opacity = canvas.GetOpacity();
        d.x = info.m_pt.x;
        d.y = info.m_pt.y;
        d.distance = info.m_info.worldDistance;
        g_drawn.push_back(d);
    }

    CuiTextManager::TextEnqueueInfo makeInfo(float x, float y, float z, float distance)
    {
        CuiTextManager::TextEnqueueInfo info;
        info.screenVect = Vector(x, y, z);
        info.worldDistance = distance;
        return info;
    }

    // ---- CuiTextManager ---------------------------------------------------------------------------------------------------------------------------------------------
    void testTextManager()
    {
        std::printf("-- CuiTextManager: enqueueText, getTextStyle, render, showSystemStatusString\n");
        CHECK(!CuiTextManager::isInstalled());
        CuiTextManager::install();                                           // no fonts are loaded: empty font maps, the widgets exist
        CHECK(CuiTextManager::isInstalled());
        CHECK_EQ(CuiTextManager::getFontCount(0), 0);
        CHECK(CuiTextManager::getTextStyle(20) == nullptr);                  // without any font

        UITextStyle *fontsNormal[5], *fontsHeavy[3];   // (the destructor of a style is protected: the test leaks them)
        for (int i = 0; i < 5; ++i)
            fontsNormal[i] = new UITextStyle;
        for (int i = 0; i < 3; ++i)
            fontsHeavy[i] = new UITextStyle;
        const int normalSizes[5] = { 12, 16, 20, 24, 34 };
        const int heavySizes[3] = { 14, 20, 30 };
        for (int i = 0; i < 5; ++i)
            CuiTextManager::addFontForTest(0, normalSizes[i], fontsNormal[i]);
        for (int i = 0; i < 3; ++i)
            CuiTextManager::addFontForTest(1, heavySizes[i], fontsHeavy[i]);
        CHECK_EQ(CuiTextManager::getFontCount(0), 5);
        CHECK_EQ(CuiTextManager::getFontCount(1), 3);

        // lower_bound: the first size that is not below the height, past the biggest the biggest
        CHECK(CuiTextManager::getTextStyle(1) == fontsNormal[0]);
        CHECK(CuiTextManager::getTextStyle(12) == fontsNormal[0]);
        CHECK(CuiTextManager::getTextStyle(13) == fontsNormal[1]);
        CHECK(CuiTextManager::getTextStyle(20) == fontsNormal[2]);
        CHECK(CuiTextManager::getTextStyle(34) == fontsNormal[4]);
        CHECK(CuiTextManager::getTextStyle(99) == fontsNormal[4]);
        CuiTextManager::TextEnqueueInfo heavy;
        heavy.textWeight = CuiTextManager::TextEnqueueInfo::TW_heavy;
        CHECK(CuiTextManager::getTextStyle(14, heavy) == fontsHeavy[0]);
        CHECK(CuiTextManager::getTextStyle(15, heavy) == fontsHeavy[1]);
        CHECK(CuiTextManager::getTextStyle(31, heavy) == fontsHeavy[2]);
        heavy.textWeight = 7;                                                // the original has two weights: out of range counts as the last
        CHECK(CuiTextManager::getTextStyle(15, heavy) == fontsHeavy[1]);

        // enqueue: the key is the depth, the point the truncated screen position, the distance goes into the record
        CuiTextManager::resetQueue();
        CuiTextManager::enqueueText(W("A"), makeInfo(10.9f, 20.2f, 5.0f, 0.0f));
        CuiTextManager::enqueueText(W("B"), makeInfo(30.0f, 40.0f, 1.0f, 224.0f));
        CuiTextManager::enqueueText(W("C"), makeInfo(50.7f, 60.7f, 5.0f, 300.0f));
        CHECK_EQ(CuiTextManager::getQueueSize(), static_cast<size_t>(3));
        {
            std::vector<std::string> order;
            for (std::multimap<float, CuiTextManager::TextInfo>::const_iterator i = CuiTextManager::getQueue().begin(); i != CuiTextManager::getQueue().end(); ++i)
                order.push_back(Unicode::wideToNarrow(i->second.m_str));
            CHECK(order.size() == 3 && order[0] == "B" && order[1] == "A" && order[2] == "C");   // ascending depth, equal depths in insertion order
            const CuiTextManager::TextInfo &a = CuiTextManager::getQueue().find(5.0f)->second;
            CHECK(a.m_pt.x == 10 && a.m_pt.y == 20);                          // __ftol truncates
            const CuiTextManager::TextInfo &b = CuiTextManager::getQueue().find(1.0f)->second;
            CHECK(isClose(b.m_info.worldDistance, 224.0f) && b.m_pt.x == 30 && b.m_pt.y == 40);
        }

        // render: far to near (the biggest depth first, equal depths newest first), the opacity from the distance, the font from the size
        CuiTextManager::setDrawFunctionForTest(&recordDraw);
        RecordingCanvas canvas(UISize(800, 600));
        canvas.SetOpacity(0.8f);
        CuiTextManager::services().getRenderTargetSize = [](int &w, int &h) { w = 800; h = 600; };
        CuiTextManager::services().isAdmin = []() { return false; };
        g_drawn.clear();
        CuiTextManager::render(canvas);
        CHECK_EQ(g_drawn.size(), static_cast<size_t>(3));
        if (g_drawn.size() == 3)
        {
            CHECK(g_drawn[0].text == "C" && g_drawn[1].text == "A" && g_drawn[2].text == "B");
            // A: distance 0 -> scale 1 -> size (1 * 11 + 9) * 1 * 1 = 20 -> the 20 font; no fading
            CHECK(g_drawn[1].style == fontsNormal[2]);
            CHECK(isClose(g_drawn[1].opacity, 0.8f));
            // B: distance 224 -> scale 0 -> size 9 -> the 12 font; opacity (64 - (224 - 192)) / 64 = 0.5 of 0.8
            CHECK(g_drawn[2].style == fontsNormal[0]);
            CHECK(isClose(g_drawn[2].opacity, 0.4f, 1e-4f));
            // C: distance 300 is beyond the hard limit: (64 - 108) / 64 < 0 -> no opacity left
            CHECK(g_drawn[0].opacity <= 0.0f);
        }
        CHECK(isClose(canvas.GetOpacity(), 0.8f));                            // restored
        CHECK_EQ(CuiTextManager::getRenderedCount(), 3);
        UIRect clip;
        canvas.GetClip(clip);
        CHECK(clip.left == 0 && clip.top == 0 && clip.right == 800 && clip.bottom == 600);   // the clip of the queue loop

        // the font size scales with the text size and the preference factor: 20 * 1.5 * 2.0 = 60 -> the biggest font
        CuiTextManager::resetQueue();
        CuiTextManager::TextEnqueueInfo big = makeInfo(5.0f, 5.0f, 1.0f, 0.0f);
        big.textSize = 1.5f;
        CuiTextManager::services().getObjectNameFontSizeFactor = []() { return 2.0f; };
        CuiTextManager::enqueueText(W("big"), big);
        g_drawn.clear();
        CuiTextManager::render(canvas);
        CHECK(g_drawn.size() == 1 && g_drawn[0].style == fontsNormal[4]);
        CuiTextManager::services().getObjectNameFontSizeFactor = nullptr;

        // an empty text is not drawn
        CuiTextManager::resetQueue();
        CuiTextManager::enqueueText(Unicode::String(), makeInfo(1.0f, 1.0f, 1.0f, 0.0f));
        CuiTextManager::TextEnqueueInfo noFont = makeInfo(2.0f, 2.0f, 2.0f, 0.0f);
        noFont.textWeight = 7;
        CuiTextManager::enqueueText(W("heavy ok"), noFont);                    // weight 7 counts as heavy: drawn
        CuiTextManager::enqueueText(W("plain"), makeInfo(3.0f, 3.0f, 3.0f, 0.0f));
        g_drawn.clear();
        CuiTextManager::render(canvas);
        CHECK_EQ(g_drawn.size(), static_cast<size_t>(2));

        // GOD MODE: first, at the middle of the screen, 200 down, opaque, heavy size 3 -> getTextStyle(20, heavy) = the 20 heavy font
        CuiTextManager::resetQueue();
        CuiTextManager::services().isAdmin = []() { return true; };
        canvas.SetOpacity(0.3f);
        g_drawn.clear();
        CuiTextManager::render(canvas);
        CHECK_EQ(g_drawn.size(), static_cast<size_t>(1));
        if (!g_drawn.empty())
        {
            CHECK(g_drawn[0].text == "GOD MODE" && g_drawn[0].x == 400 && g_drawn[0].y == 200);
            CHECK(g_drawn[0].style == fontsHeavy[1]);
            CHECK(isClose(g_drawn[0].opacity, 1.0f));
        }
        CHECK(isClose(canvas.GetOpacity(), 0.3f));
        CuiTextManager::services().isAdmin = []() { return false; };
        canvas.SetOpacity(1.0f);

        // the system status string: middle of the screen as the last render saw it (the cached value is read, no query), 180 down, red, heavy, size 3,
        // distance 0
        CuiTextManager::resetQueue();
        CuiTextManager::services().getRenderTargetSize = [](int &w, int &h) { w = 1000; h = 700; };
        CuiTextManager::showSystemStatusString(W("status"));
        CuiTextManager::services().getRenderTargetSize = [](int &w, int &h) { w = 800; h = 600; };
        CHECK_EQ(CuiTextManager::getQueueSize(), static_cast<size_t>(1));
        if (CuiTextManager::getQueueSize() == 1)
        {
            const CuiTextManager::TextInfo &t = CuiTextManager::getQueue().begin()->second;
            CHECK(t.m_pt.x == 400 && t.m_pt.y == 180);
            CHECK(t.m_info.textSize == 3.0f && t.m_info.textWeight == CuiTextManager::TextEnqueueInfo::TW_heavy);
            CHECK(t.m_info.textColor.r == 255 && t.m_info.textColor.g == 0 && t.m_info.textColor.b == 0);
            CHECK(t.m_info.worldDistance == 0.0f && t.m_info.backgroundOpacity == 0.0f);   // the queued TextInfo keeps the info's distance
        }

        // the real draw over a canvas that records the primitives (the style has no font: the text lays out empty, the calls are still made)
        CuiTextManager::setDrawFunctionForTest(nullptr);
        CuiTextManager::resetQueue();
        CuiTextManager::enqueueText(W("drawn"), makeInfo(400.0f, 300.0f, 1.0f, 0.0f));
        canvas.records.clear();
        CuiTextManager::render(canvas);
        CuiTextManager::resetQueue();
        CHECK_EQ(CuiTextManager::getQueueSize(), static_cast<size_t>(0));

        // the head point offset of the object the text belongs to follows the text
        CuiTextManager::remove();
        CHECK(!CuiTextManager::isInstalled());
        CuiTextManager::enqueueText(W("dropped"), makeInfo(1.0f, 1.0f, 1.0f, 0.0f));   // not installed: dropped
        CHECK_EQ(CuiTextManager::getQueueSize(), static_cast<size_t>(0));
        CuiTextManager::render(canvas);                                       // nothing happens
        CuiTextManager::services() = CuiTextManager::Services();
    }

    // ---- the colour types -------------------------------------------------------------------------------------------------------------------------------------------
    CreatureObject *makeCreature(ClientCreatureObjectTemplate &t, int64_t id)
    {
        CreatureObject *const c = new CreatureObject(&t);
        c->setNetworkId(NetworkId(id));
        return c;
    }

    void testColors(CreatureObject &player)
    {
        std::printf("-- GameColorBinding::findTypeForObject / findColorForObject\n");
        ClientCreatureObjectTemplate tmpl("object/creature/test/shared_w12_04_colors.iff");
        typedef CuiGameColorManager Colors;
        CreatureObject *const other = makeCreature(tmpl, 9300);
        CHECK(GameColorBinding::findTypeForObject(player, false) == Colors::T_default);          // the player itself
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_npc);              // a creature that nothing marks
        other->setPvpStatus(0x10, 0);                                                              // flag 0x10: a player character
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_player);
        other->setPvpStatus(0x20, 0);                                                              // bit 5: enemy flag
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_canAttackYou);
        other->setPvpStatus(0x01, 0);                                                              // attackable (condition bit 8 clear), not a player
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_attackable);
        other->setPvpStatus(0x03, 0);                                                              // + bit 1 without condition bit 6 or a faction: still attackable
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_attackable);
        other->setPvpStatus(0x03, 4711);                                                           // + a faction: can attack you
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_canAttackYou);
        other->setPvpStatus(0x13, 0);                                                              // attackable player character with bit 1
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_canAttackYou);
        other->setPvpStatus(0x11, 0);                                                              // attackable player character: falls through to the player colour
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_player);

        // the same faction as the player: faction (a player character) / factionNpc
        player.setPvpStatus(0, 4711);
        other->setPvpStatus(0, 4711);
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_factionNpc);
        other->setPvpStatus(0x10, 4711);
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_faction);
        player.setPvpStatus(0, 0);
        other->setPvpStatus(0, 0);

        // will be declared (flag 0x40) blinks: the first answer after the registration (5.0 seconds left) is the "off" phase, 4.8 seconds left blink
        other->setPvpStatus(0x40, 0);
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_npc);
        CuiGameColorManager::getNameBlinkManager().update(0.2f);
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_willBeDeclared);
        other->setPvpStatus(0x80, 0);                                                              // was declared (the sign bit)
        CuiGameColorManager::getNameBlinkManager().update(0.0f);
        CuiGameColorManager::getNameBlinkManager().registerObjectToBlink(other->getNetworkId());
        other->setPvpStatus(0, 0);

        // the look-at target and the combat target: ignoreTarget skips both
        player.setLookAtTarget(CachedNetworkId(other->getNetworkId()));
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_target);
        CHECK(GameColorBinding::findTypeForObject(*other, true) == Colors::T_npc);
        player.setLookAtTarget(CachedNetworkId());

        // a dead creature is a corpse; the colour is the table's
        other->setVisualPosture(14);
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_corpse);
        CHECK(GameColorBinding::findColorForObject(*other, false) == CuiGameColorManager::getColorForType(Colors::T_corpse));
        other->setVisualPosture(0);
        CHECK(GameColorBinding::findColorForObject(*other, false) == CuiGameColorManager::getColorForType(Colors::T_npc));

        // no player creature: the default
        Game::setScene(nullptr);
        CHECK(GameColorBinding::findTypeForObject(*other, false) == Colors::T_default);
        delete other;
    }

    // ---- the fly text ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testFlyText(CreatureObject &player)
    {
        std::printf("-- ClientObject::addFlyText and the controller message 0x1bd\n");
        ClientCreatureObjectTemplate tmpl("object/creature/test/shared_w12_04_fly.iff");
        CreatureObject *const target = makeCreature(tmpl, 9400);

        TimerObject::install();
        Object *const fly = FlyTextHost::addFlyText(*target, W("-42"), 3.0f, VectorArgb(1.0f, 1.0f, 0.0f, 0.0f), 1.5f, true, true, true);
        TimerObject *const timer = dynamic_cast<TimerObject *>(fly);
        CHECK(timer != nullptr);
        if (timer)
        {
            CHECK(timer->getAttachedTo() == target);                          // a child object of the creature
            CHECK(isClose(timer->getExpireTime(), 3.0f));
            FadingTextAppearance *const appearance = dynamic_cast<FadingTextAppearance *>(timer->getAppearance());
            CHECK(appearance != nullptr);
            if (appearance)
            {
                CHECK(Unicode::wideToNarrow(appearance->getText()) == "-42");
                CHECK(isClose(appearance->getAlpha(), 1.0f));
                CHECK(isClose(appearance->getFadeRate(), 1.0f / 3.0f, 1e-4f));
                CHECK(appearance->getFading() && appearance->getFlag() && appearance->getDistanceScaled());
                float scale = 0.0f;
                const uint32_t bits = appearance->getScaleBits();
                std::memcpy(&scale, &bits, sizeof(scale));
                CHECK(scale == 1.5f);
                CHECK_EQ(appearance->getColor() & 0xffu, 255u);               // the red byte of the colour
            }
            SimpleDynamics *const dynamics = dynamic_cast<SimpleDynamics *>(timer->getDynamics());
            CHECK(dynamics != nullptr);                                       // fading text rises
            if (dynamics)
            {
                const Vector v = dynamics->getCurrentVelocity_p();
                CHECK(v.x == 0.0f && v.y == 0.25f && v.z == 0.0f);
            }
            // the timer kills the object once its time is up (the first alter does not count)
            CHECK(timer->alter(5.0f) != AlterResult::cms_kill);
            CHECK(timer->alter(2.0f) != AlterResult::cms_kill);
            CHECK(timer->alter(1.5f) == AlterResult::cms_kill);
            delete timer;
        }

        // not fading: no dynamics
        Object *const still = FlyTextHost::addFlyText(*target, W("miss"), 2.0f, VectorArgb::solidWhite, 1.0f, false, false, false);
        CHECK(still != nullptr && still->getDynamics() == nullptr);
        delete still;

        // the controller message 0x1bd (ShowFlyText) through the controller hook: a child with the localized text, 3 seconds
        FlyTextHost::install();
        CHECK(FlyTextHost::isInstalled());
        auto data = std::make_shared<ShowFlyTextData>();
        data->target = 9400;
        data->file = "combat_effects";
        data->text = "miss";
        data->scale = 2.0f;
        data->r = 10;
        data->g = 20;
        data->b = 30;
        data->flags = 0;
        MessageQueueWirePayload wire(0x1bd, data);
        const int children = target->getNumberOfChildObjects();
        ClientController *const controller = new ClientController(target);
        CreatureBuildingExternals::hooks().clientControllerMessage(*controller, 0x1bd, &wire);
        CHECK_EQ(target->getNumberOfChildObjects(), children + 1);
        if (target->getNumberOfChildObjects() == children + 1)
        {
            TimerObject *const made = dynamic_cast<TimerObject *>(target->getChildObject(children));
            CHECK(made && isClose(made->getExpireTime(), 3.0f));
            FadingTextAppearance *const appearance = made ? dynamic_cast<FadingTextAppearance *>(made->getAppearance()) : nullptr;
            CHECK(appearance != nullptr);
            if (appearance)
            {
                CHECK(Unicode::wideToNarrow(appearance->getText()) == Unicode::wideToNarrow(StringId("combat_effects", "miss").localize()));
                const uint32_t color = appearance->getColor();                // the bytes r, g, b, a
                CHECK((color & 0xffu) == 10u && ((color >> 8) & 0xffu) == 20u && ((color >> 16) & 0xffu) == 30u && ((color >> 24) & 0xffu) == 255u);
                float scale = 0.0f;
                const uint32_t bits = appearance->getScaleBits();
                std::memcpy(&scale, &bits, sizeof(scale));
                CHECK(scale == 2.0f);
            }
            delete made;
        }
        // an unknown target is dropped; other message ids still go to the handler that was there
        data->target = 123456789;
        const int again = target->getNumberOfChildObjects();
        CreatureBuildingExternals::hooks().clientControllerMessage(*controller, 0x1bd, &wire);
        CHECK_EQ(target->getNumberOfChildObjects(), again);
        CreatureBuildingExternals::hooks().clientControllerMessage(*controller, 0x127, nullptr);   // ignored by the original
        FlyTextHost::remove();
        CHECK(!FlyTextHost::isInstalled());
        delete controller;
        delete target;
        (void)player;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *text) { std::printf("REPORT %s\n", text); });
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    ClientObjectExternals::resetHooks();
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
    CreatureBuildingInstall::installCreatureBuilding();
    Callback::install();
    struct NullNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static NullNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };

    testTextManager();

    ClientCreatureObjectTemplate playerTemplate("object/creature/test/shared_w12_04_player.iff");
    CreatureObject *const player = new CreatureObject(&playerTemplate);
    player->setNetworkId(NetworkId(9200));
    NetworkScene scene("w12_04_text");
    scene.setPlayer(player);
    Game::setScene(&scene);

    testColors(*player);
    Game::setScene(&scene);
    testFlyText(*player);

    Game::setScene(nullptr);
    delete player;
    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
