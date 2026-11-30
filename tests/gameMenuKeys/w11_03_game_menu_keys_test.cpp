// w11_03_game_menu_keys_test -- the game menu and window key routes.  Expectations are derived by hand from the behaviour of the original client
// (SwgCuiHudAction::performAction, SwgCuiGameMenu):
//   * the default input map binds Shift + Escape to "/ui action gameMenuActivate" and the window keys to /ui action characterSheet / community / dataPad /
//     holocron / inventoryClose / options / persistentMessageBrowser / planetMap / questJournal / service / skills ...: the router registers those ids;
//   * the route gameMenuActivate activates "GameMenu": when the menu is up the HUD is deactivated, else the menu is closed and the HUD activated; the menu's
//     Resume puts the HUD back, Exit calls Game::setDone unless the install argument is 1, Logout leaves for AvatarSelection;
//   * the key pairs and the toggles of the router that live in other libraries answer true (the original answers true whatever the window did).
#include "CuiCoreTestSupport.h"
#include "TestHarness.h"

#include "AbstractFile.h"
#include "Callback.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "CuiActionManager.h"
#include "CuiChatBubbleManager.h"
#include "CuiManagerManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiPreferences.h"
#include "Fatal.h"
#include "GroundHudBindings.h"
#include "LocalMachineOptionManager.h"
#include "LocalizationManager.h"
#include "PerThreadData.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiGameMenu.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiHudAction.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginSetup.h"
#include "SwgCuiToolbarHost.h"
#include "UIButton.h"
#include "UILoaderSetup.h"
#include "UIPage.h"
#include "UnicodeUtils.h"
#include <cctype>
#include <cstdlib>

#include <windows.h>

#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
        }
    private:
        UIStandardLoader<CuiTest::TestData> m_data;
        UIStandardLoader<CuiTest::TestButton> m_button;
    };

    UIPage *load(const std::string &doc, const char *name)
    {
        static std::vector<UIBaseObject *> keepAlive;
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        keepAlive.push_back(tops.front());
        return dynamic_cast<UIPage *>(tops.front()->GetObjectFromPath(name));
    }

    // a factory entry that hands out one prepared mediator (the pages of the real client are not part of this test)
    class FixedConstructor : public CuiMediatorFactory::ConstructorBase
    {
    public:
        FixedConstructor(CuiMediator *mediator, const std::type_info &type) : ConstructorBase(false, std::string()), m_mediator(mediator), m_type(type) {}
        virtual CuiMediator *get(bool) { return m_mediator; }
        virtual CuiMediator *create(UIPage &) const { return m_mediator; }
        virtual CuiMediator *createInto(UIPage &) const { return m_mediator; }
        virtual const std::type_info &getTypeId() const { return m_type; }
        virtual void detachMediator() {}
    private:
        CuiMediator *m_mediator;
        const std::type_info &m_type;
    };

    std::vector<std::string> g_log;

    // ---- the routes ------------------------------------------------------------------------------------------------------------------------------------------
    // a fake QPC for Clock (1000 ticks per second: the counter is the time in ms)
    int64_t g_fakeMs = 0;
    struct FakeClock
    {
        static bool frequency(int64_t *f) { *f = 1000; return true; }
        static bool counter(int64_t *c) { *c = g_fakeMs; return true; }
        static void sleepMs(unsigned) {}
    };
    const Clock::Platform s_fakeClock = { &FakeClock::frequency, &FakeClock::counter, &FakeClock::sleepMs };

    int g_setDone = 0;
    int g_disconnects = 0;
    int g_gameMode = 0;

    bool perform(const char *id, const char *params = "")
    {
        return CuiActionManager::performAction(id, Unicode::narrowToWide(params));
    }

    void testRoutes()
    {
        std::printf("-- the base router: gameMenuActivate, the key pairs, the toggles\n");
        CuiMediatorHost::reset();
        SwgCuiToolbarHost::reset();
        SwgCuiHudServices::reset();
        SwgCuiGroundRadarHost::reset();
        SwgCuiHudGround::resetHooks();
        if (!CuiMediatorFactory::isInstalled())
            CuiMediatorFactory::install();

        ConfigFile config;
        config.loadString("[ClientGame]\n\thudDisabled=0\n", ".", "<game menu keys test>");
        GroundHudBindings::install(config);
        CuiManagerManager::install(nullptr);
        CHECK(SwgCuiToolbarHost::services().routeAction != nullptr);

        SwgCuiCoreHost::services().isSpaceInterface = []() { return false; };
        SwgCuiCoreHost::services().setDone = []() { ++g_setDone; };
        SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
        login.getGameMode = []() { return g_gameMode; };
        login.hasScene = []() { return false; };
        login.getSinglePlayer = []() { return false; };
        login.disconnectConnectionServer = []() { ++g_disconnects; };

        // the pages: the game menu (five buttons), the ground HUD stand-in and the character selection stand-in
        UIPage *menuPage = load("<Page Name='top'><Page Name='gm'><Data Name='CodeData'/><Button Name='ResumeButton'/><Button Name='DisconnectButton'/><Button Name='ExitButton'/>"
                                "<Button Name='locationsButton'/><Button Name='buttonCredits'/></Page><Page Name='hud'/><Page Name='avsel'/></Page>", "gm");
        UIPage *hudPage = dynamic_cast<UIPage *>(menuPage->GetParent()->GetChild("hud"));
        UIPage *avselPage = dynamic_cast<UIPage *>(menuPage->GetParent()->GetChild("avsel"));
        CHECK(menuPage && hudPage && avselPage);
        if (!menuPage || !hudPage || !avselPage)
            return;
        SwgCuiGameMenu *const menu = new SwgCuiGameMenu(*menuPage);
        menu->fetch();
        CuiTest::TestMediator *const hud = new CuiTest::TestMediator("HudGround", *hudPage);
        hud->fetch();
        CuiTest::TestMediator *const avsel = new CuiTest::TestMediator("AvatarSelection", *avselPage);
        avsel->fetch();
        CuiMediatorFactory::addConstructor("GameMenu", new FixedConstructor(menu, typeid(SwgCuiGameMenu)));
        CuiMediatorFactory::addConstructor("HudGround", new FixedConstructor(hud, typeid(CuiTest::TestMediator)));
        CuiMediatorFactory::addConstructor(SwgCuiLoginSetup::MediatorNames::AvatarSelection, new FixedConstructor(avsel, typeid(CuiTest::TestMediator)));

        // the router, as the HUD creates it: ids registered with the action manager
        SwgCuiHudAction *const router = new SwgCuiHudAction(nullptr, nullptr);
        CHECK(CuiActionManager::hasAction("gameMenuActivate") && CuiActionManager::hasAction("holocron") && CuiActionManager::hasAction("planetMap"));
        SwgCuiToolbarHost::clearUnimplementedReports();

        // Esc: the menu opens over the hidden HUD
        hud->activate();
        CHECK(hud->isActive() && !menu->isActive());
        CHECK(perform("gameMenuActivate"));
        CHECK(menu->isActive());
        CHECK(!hud->isActive());
        CHECK(menu->getPointerInputActive());                                           // performActivate: the menu takes the pointer

        // Resume (which closes the menu): the HUD is back and the menu gone
        menu->OnButtonPressed(menu->getButtonResume());
        CHECK(!menu->isActive());
        CHECK(hud->isActive());

        // Esc again while it is closed opens it again
        CHECK(perform("gameMenuActivate"));
        CHECK(menu->isActive() && !hud->isActive());

        // Exit: Game::setDone, unless the install argument is 1
        g_setDone = 0;
        menu->OnButtonPressed(menu->getButtonExit());
        CHECK_EQ(g_setDone, 1);
        g_gameMode = 1;
        menu->OnButtonPressed(menu->getButtonExit());
        CHECK_EQ(g_setDone, 1);
        g_gameMode = 0;

        // Logout: the connection server is dropped and the character selection comes up, the menu goes away
        g_disconnects = 0;
        menu->OnButtonPressed(menu->getButtonDisconnect());
        CHECK_EQ(g_disconnects, 1);
        CHECK(avsel->isActive());
        CHECK(!menu->isActive());

        // the chat bubbles keys: the minimized flag flips (~(flags >> 3) & 1), the clear route needs nothing
        const bool minimized = CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_minimized);
        CHECK(perform("toggleChatBubblesMinimized"));
        CHECK(CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_minimized) == !minimized);
        CHECK(perform("toggleChatBubblesMinimized"));
        CHECK(CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_minimized) == minimized);
        CHECK(perform("chatBubblesClear"));

        // the object names key: down toggles at once; up after a short press leaves it, after a hold (> 0.05 s) toggles back.  A fake clock (1000 ticks per second, frame
        // time 0) makes the times exact: Clock::timeMs is the counter in ms (the retail client's is the QPC uptime).  The key time of the original is
        // `fild qword (low 32 bits of timeMs); fmul dword 0.001f; fstp dword`: one rounding of the exact product to a float.
        g_fakeMs = 1000000;                                                             // 1000 s
        Clock::setPlatform(&s_fakeClock);
        Clock::install(false, false);
        bool names = CuiPreferences::getDrawObjectNames();
        CHECK(perform("toggleObjectNamesDown"));                                        // 1000.0000610 s
        CHECK(CuiPreferences::getDrawObjectNames() == !names);
        g_fakeMs += 10;
        CHECK(perform("toggleObjectNamesUp"));                                          // 1000.0100708 - 1000.0000610 = 0.0100098 <= 0.05: stays
        CHECK(CuiPreferences::getDrawObjectNames() == !names);
        names = CuiPreferences::getDrawObjectNames();
        CHECK(perform("toggleObjectNamesDown"));
        CHECK(CuiPreferences::getDrawObjectNames() == !names);
        g_fakeMs += 150;
        CHECK(perform("toggleObjectNamesUp"));                                          // held 0.15 s > 0.05: toggles back
        CHECK(CuiPreferences::getDrawObjectNames() == names);
        // 3e9 ms (about 35 days of uptime): 3000000000 * 0.001f = 3000000.1425 and 3000000150 * 0.001f = 3000000.2925 both round to the float 3000000.25, so a 150 ms
        // hold measures 0 and the names stay toggled (rounding the int to a float first, or multiplying by the double 0.001, would measure 0.25 and toggle back)
        g_fakeMs = 3000000000LL;
        names = CuiPreferences::getDrawObjectNames();
        CHECK(perform("toggleObjectNamesDown"));
        g_fakeMs += 150;
        CHECK(perform("toggleObjectNamesUp"));
        CHECK(CuiPreferences::getDrawObjectNames() == !names);
        Clock::remove();
        Clock::setPlatform(nullptr);

        // the pointer key pair, the console, planetMap (no ship, no workspace), holocronClosed: all answer true
        CHECK(perform("pointerToggleDown"));
        CHECK(perform("pointerToggleUp"));
        CHECK(perform("console"));
        CHECK(perform("planetMap"));
        CHECK(perform("holocronClosed"));
        CHECK(perform("holocron"));
        CHECK(perform("holocron", "welcome"));

        // none of these ids is still reported as unimplemented
        const std::set<std::string> &reports = SwgCuiToolbarHost::unimplementedReports();
        const char *const handled[] = { "gameMenuActivate", "planetMap", "holocron", "holocronClosed", "pointerToggleDown", "pointerToggleUp", "toggleObjectNamesDown", "toggleObjectNamesUp",
            "toggleChatBubblesMinimized", "chatBubblesClear", "console" };
        for (std::set<std::string>::const_iterator it = reports.begin(); it != reports.end(); ++it)
            for (size_t i = 0; i < sizeof(handled) / sizeof(handled[0]); ++i)
                if (it->find(std::string("the \"") + handled[i] + "\" action") != std::string::npos)
                {
                    std::printf("   still UNIMPLEMENTED: %s\n", it->c_str());
                    CHECK(false);
                }

        // without the hook the router falls back to its documented answer (false + UNIMPLEMENTED)
        SwgCuiToolbarHost::Services &t = SwgCuiToolbarHost::services();
        const auto saved = t.routeAction;
        t.routeAction = nullptr;
        CHECK(!perform("gameMenuActivate"));
        t.routeAction = saved;

        delete router;
        CHECK(!CuiActionManager::hasAction("gameMenuActivate"));
    }
}

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (!LocalizationManager::isInstalled())
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        Callback::install();
        CurrentUserOptionManager::install();
        LocalMachineOptionManager::install();
        testRoutes();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    if (TestHarness::failures())
    {
        std::printf("%d FAILURES of %d checks\n", TestHarness::failures(), TestHarness::checks());
        return 1;
    }
    std::printf("w11_03_game_menu_keys_test: %d checks passed\n", TestHarness::checks());
    return 0;
}
