// w10j_02_loading_unit_test -- the zone transition loading screen: SwgCuiLoadingSpace (the "/SpaceLoading" page) and the login -> world transition of
// SwgCuiManager (the backdrop goes with the login pages, the HUD is built by the next update, the special first loading page).  Every expected value is derived by hand.
#include "TestHarness.h"
#include "CuiCoreTestSupport.h"
#include "SwgCuiLoginTestSupport.h"
#include "PerThreadData.h"

#include "CuiLoadingManager.h"
#include "CuiLoadingPicker.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Emitter.h"
#include "Fatal.h"
#include "IffSource.h"
#include "Message.h"
#include "Random.h"
#include "LocalizationManager.h"
#include "StringId.h"
#include "TreeFileFactory.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiLoadingGround.h"
#include "SwgCuiLoadingSpace.h"
#include "UIPie.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginSetup.h"
#include "SwgCuiManager.h"
#include "SwgCuiMediatorFactorySetup.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UIText.h"
#include "DataTableManager.h"

#include <string>
#include <vector>

namespace
{
    LayeredProvider g_prov;

    std::vector<std::string> g_events;
    void ev(const std::string &s) { g_events.push_back(s); }
    bool has(const std::string &e)
    {
        for (size_t i = 0; i < g_events.size(); ++i)
            if (g_events[i] == e)
                return true;
        return false;
    }
    std::string joined()
    {
        std::string s;
        for (size_t i = 0; i < g_events.size(); ++i)
            s += (i ? "|" : "") + g_events[i];
        return s;
    }

    void resetAll()
    {
        g_events.clear();
        SwgCuiCoreHost::reset();
        SwgCuiLoginHost::reset();
        SwgCuiManager::resetStateForTesting();
        SwgCuiManager::setFadeWaitSeconds(0.0f);
        CuiLoadingPicker::resetForTesting();
        CuiLoadingStages::setLoadingGroundShowing(false);
        CuiLoadingStages::setGenericLoadingData(false);
        CuiLoadingManager::setFirstLoadingScreenHasBeenShown(false);
    }

    // the page of /SpaceLoading with the six code data entries looks up ("pie" is a UIPie, a placeholder page here: the UI library has no UIPie)
    const char *const kSpaceDoc =
        "<Page Name='top' Size='800,600'><Page Name='SpaceLoading' Size='800,600'>"
        "<Data Name='CodeData' screenshotname='screenshotname' text='text' pie='pie' backbutton='backbutton' screenshot='screenshot' textprogress='textprogress'/>"
        "<Text Name='screenshotname'/><Text Name='text'/><Pie Name='pie'/><Button Name='backbutton'/><Image Name='screenshot'/><Text Name='textprogress'/>"
        "</Page></Page>";

    std::vector<std::string> g_textureQueries;

    void testLoadingSpacePage()
    {
        std::printf("-- SwgCuiLoadingSpace\n");
        resetAll();
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new MemoryFileFactory, locales, false);     // no string tables: StringId::localize answers false
        }
        UIPage *const page = LoginTest::loadPage(kSpaceDoc, "SpaceLoading");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiLoginHost::Services &host = SwgCuiLoginHost::services();
        host.renderUiOnce = []() { ev("renderUiOnce"); };
        host.setCharacterSelectedFlag = [](bool on) { ev(on ? "selected:1" : "selected:0"); };
        host.disconnectConnectionServer = []() { ev("disconnectConnectionServer"); };
        host.hasScene = []() { return true; };
        host.quitScene = []() { ev("quitScene"); };
        host.isTerrainFileValid = [](const std::string &name) { g_textureQueries.push_back(name); return name == "texture/loading/space/images/custom.dds"; };

        SwgCuiLoadingSpace *const m = new SwgCuiLoadingSpace(*page);
        m->fetch();
        CHECK(m->getPie() == page->GetChild("pie"));
        CHECK(m->getBackButton() == dynamic_cast<UIButton *>(page->GetChild("backbutton")));
        CHECK(m->getTextProgress() && m->getTextProgress()->GetText().empty());
        CHECK(m->getText() && m->getText()->GetText().empty() && m->getTextScreenshotName() && m->getTextScreenshotName()->GetText().empty());
        CHECK(!page->IsVisible());                                                          // the CuiMediator constructor hides the page

        // an invalid id or an empty picture: both ids and the picture are replaced by the defaults; the picture's existence test names "texture/<picture>.dds"
        // (the default's own name carries ".dds" in this build, so the test names it twice over and the default is used)
        g_textureQueries.clear();
        m->setupPage("tatooine", StringId(), StringId("loading/tips", "x"), "loading/space/images/custom");
        CHECK_EQ(static_cast<int>(g_textureQueries.size()), 1);
        CHECK_EQ(g_textureQueries[0], std::string("texture/loading/space/images/space_load_escapepod.dds.dds"));
        g_textureQueries.clear();
        m->setupPage("tatooine", StringId("loading/tips", "x"), StringId("loading/tips_n", "x"), "");
        CHECK_EQ(g_textureQueries[0], std::string("texture/loading/space/images/space_load_escapepod.dds.dds"));
        // valid ids and a picture: the picture itself is tested, and found
        g_textureQueries.clear();
        m->setupPage("tatooine", StringId("loading/tips", "x"), StringId("loading/tips_n", "x"), "loading/space/images/custom");
        CHECK_EQ(static_cast<int>(g_textureQueries.size()), 1);
        CHECK_EQ(g_textureQueries[0], std::string("texture/loading/space/images/custom.dds"));
        // a picture that is not there: the default replaces it (a second test is not made)
        g_textureQueries.clear();
        m->setupPage("tatooine", StringId("loading/tips", "x"), StringId("loading/tips_n", "x"), "loading/space/images/missing");
        CHECK_EQ(static_cast<int>(g_textureQueries.size()), 1);

        // the page is activated: the UI is drawn once, the connection flags are set, the loading flags follow
        CHECK(!CuiLoadingStages::isLoadingGroundShowing() && !CuiLoadingManager::getFirstLoadingScreenHasBeenShown());
        g_events.clear();
        m->activate(nullptr);
        CHECK(m->isActive() && page->IsVisible());
        CHECK_EQ(joined(), std::string("renderUiOnce|selected:1"));
        CHECK(CuiLoadingStages::isLoadingGroundShowing());
        CHECK(CuiLoadingManager::getFirstLoadingScreenHasBeenShown());

        // the status line follows the loading string; the text widget at +0x90 is the one it is compared with
        CuiLoadingManager::setFullscreenLoadingString(LoginTest::W("Connecting"));
        m->tick();
        CHECK_EQ(LoginTest::N(m->getTextProgress()->GetText()), std::string("Connecting"));
        CuiLoadingManager::setFullscreenLoadingString(LoginTest::W("Loading the scene"));
        m->tick();
        CHECK_EQ(LoginTest::N(m->getTextProgress()->GetText()), std::string("Loading the scene"));

        // a press of another widget does nothing; the Back button cancels the connection
        g_events.clear();
        m->OnButtonPressed(nullptr);
        CHECK(g_events.empty() && m->isActive());
        CuiLoadingManager::setFullscreenLoadingEnabled(true);
        m->OnButtonPressed(m->getBackButton());
        CHECK_EQ(joined(), std::string("selected:0|disconnectConnectionServer|quitScene"));
        CHECK(!m->isActive());
        CHECK(!CuiLoadingManager::getFullscreenLoadingEnabled());
        CHECK(!CuiLoadingStages::isLoadingGroundShowing());

        // without a scene the scene is not told to quit
        host.hasScene = []() { return false; };
        m->activate(nullptr);
        g_events.clear();
        m->OnButtonPressed(m->getBackButton());
        CHECK(!has("quitScene"));

        m->release();
        SwgCuiLoginHost::reset();
        CuiLoadingManager::setFullscreenLoadingEnabled(false);
        CuiLoadingManager::setFirstLoadingScreenHasBeenShown(false);
        CuiLoadingStages::setLoadingGroundShowing(false);
        LocalizationManager::remove();
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testRegistration()
    {
        std::printf("-- SwgCuiMediatorFactorySetup::install: \"LoadingSpace\" -> SwgCuiLoadingSpace\n");
        resetAll();
        UIPage *const top = LoginTest::loadPage("<Page Name='top' Size='200,100'/>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        SwgCuiMediatorFactorySetup::install();
        CuiMediatorFactory::ConstructorBase *const ctor = CuiMediatorFactory::findConstructor(SwgCuiLoginSetup::MediatorNames::LoadingSpace);
        CHECK(ctor != nullptr);
        CHECK(ctor && ctor->getPath() == "/SpaceLoading" && !ctor->isDuplicateOnly());
        const SwgCuiMediatorFactorySetup::Registration *const registration = SwgCuiMediatorFactorySetup::findRegistration("LoadingSpace");
        CHECK(registration && std::string(registration->path) == "/SpaceLoading" && std::string(registration->mediatorClass) == "SwgCuiLoadingSpace");
        const std::vector<std::string> pending = SwgCuiMediatorFactorySetup::getPendingNames();
        bool stillPending = false;
        for (size_t i = 0; i < pending.size(); ++i)
            stillPending = stillPending || pending[i] == "LoadingSpace";
        CHECK(!stillPending);
        SwgCuiMediatorFactorySetup::remove();
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    class RecMediator : public CuiTest::TestMediator
    {
    public:
        explicit RecMediator(UIPage &page) : TestMediator(page.GetName().c_str(), page) {}
        virtual ~RecMediator() {}
    protected:
        virtual void performActivate() { ev("activate:" + getPage().GetName()); }
        virtual void performDeactivate() { ev("deactivate:" + getPage().GetName()); }
    };
    typedef CuiMediatorFactory::Constructor<RecMediator> RecConstructor;

    bool g_hasScene = true;
    bool g_loading = true;

    void emitMessage(const MessageDispatch::Emitter &emitter, const char *name) { emitter.emitMessage(MessageDispatch::MessageBase(name)); }

    void testTransition()
    {
        std::printf("-- SwgCuiManager: the scene change deactivates the backdrop it created, the HUD is built by the next update\n");
        resetAll();
        g_hasScene = true;
        g_loading = true;
        UIPage *const top = LoginTest::loadPage(
            "<Page Name='top' Size='200,100'><Page Name='ServerDisconnected'/><Page Name='Backdrop'/><Page Name='AvatarSelection'/><Page Name='SceneSelection'/><Page Name='Console'/>"
            "<Page Name='GroundHUD'/><Page Name='HudSpace'/><Page Name='LoadingGround'/><Page Name='LoadingSpace'/></Page>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        const char *const fakes[] = { "ServerDisconnected", "Backdrop", "AvatarSelection", "SceneSelection", "Console", "LoadingGround", "LoadingSpace" };
        for (size_t i = 0; i < sizeof(fakes) / sizeof(fakes[0]); ++i)
            CuiMediatorFactory::addConstructor(fakes[i], new RecConstructor(std::string("/") + fakes[i], false));
        CuiMediatorFactory::addConstructor("HudGround", new RecConstructor("/GroundHUD", false));
        CuiMediatorFactory::addConstructor("HudSpace", new RecConstructor("/HudSpace", false));

        SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
        s.isSpaceInterface = []() { return false; };
        s.isSceneLoading = []() { return g_loading; };
        s.isSameCharacterAsLast = []() { return true; };
        s.getHudSceneType = []() { return 3; };
        s.alterAudio = [](float) {};
        s.formatCurrentDate = []() { return std::string("date"); };
        s.enqueueCommand = [](const std::string &c, const NetworkId &, const Unicode::String &) { ev("command:" + c); };
        s.printToChat = [](const std::string &t) { ev("chat:" + t); };
        SwgCuiLoginHost::Services &l = SwgCuiLoginHost::services();
        l.hasScene = []() { return g_hasScene; };
        l.getSceneId = []() { return std::string("tatooine"); };
        CuiLoadingStages::setLoadingGroundShowing(true);                // the loading page is up already: the scene change does not pick a loading screen

        SwgCuiManager::install();
        MessageDispatch::Emitter emitter;

        // The scene change with a scene: deactivateAll only reaches created mediators and there is no Backdrop call of its own: a never created backdrop stays uncreated
        CHECK(CuiMediatorFactory::get("Backdrop", false) == nullptr);
        g_events.clear();
        emitMessage(emitter, "Game::SCENE_CHANGED");
        CHECK(CuiMediatorFactory::get("Backdrop", false) == nullptr);
        CHECK(SwgCuiManager::isHudPending());

        // the first update after the scene change builds the HUD and sends the login lines, also while the scene is still loading (no test)
        g_events.clear();
        SwgCuiManager::update(0.0f);
        CHECK(!SwgCuiManager::isHudPending() && SwgCuiManager::isLoggedIn());
        CHECK(has("activate:GroundHUD"));
        CHECK(has("command:requestQuestTimersAndCounters"));

        // an active backdrop (the login flow activated it: without a scene) is deactivated by the next scene change
        CuiMediator *const backdrop = CuiMediatorFactory::activate("Backdrop", nullptr, true);
        CHECK(backdrop != nullptr && backdrop->isActive());
        g_events.clear();
        emitMessage(emitter, "Game::SCENE_CHANGED");
        CHECK(backdrop && !backdrop->isActive() && has("deactivate:Backdrop"));
        CHECK(backdrop && !backdrop->getPage().IsVisible());

        SwgCuiManager::remove();
        CuiMediator::garbageCollect(true);
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
        CuiLoadingStages::setLoadingGroundShowing(false);
        SwgCuiCoreHost::reset();
        SwgCuiLoginHost::reset();
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // the first loading page of the session.  With the special table ([ClientUserInterface] messageOfTheDayTable; "live_motd" in the live
    // config) and the first-screen flag still set the page is "LoadingSpace" even for a ground scene, the flag is cleared and
    // makes the next hide take LoadingSpace down; every later ground scene gets "LoadingGround".  Without the table the first page is LoadingGround.
    void testFirstLoadingPage()
    {
        std::printf("-- SwgCuiManager::showLoadingScreen: the special first loading page\n");
        for (int withTable = 1; withTable >= 0; --withTable)
        {
            resetAll();
            {
                Unicode::UnicodeNarrowStringVector locales;
                locales.push_back("en");
                LocalizationManager::install(new MemoryFileFactory, locales, false);     // the special page localizes "<table>:image" (no string tables here)
            }
            UIPage *const top = LoginTest::loadPage(
                "<Page Name='top' Size='200,100'><Page Name='LoadingGround'/><Page Name='LoadingSpace'/></Page>", nullptr);
            UIManager::gUIManager().SetRootPage(top);
            CuiMediatorFactory::install();
            CuiMediatorFactory::addConstructor("LoadingGround", new RecConstructor("/LoadingGround", false));
            CuiMediatorFactory::addConstructor("LoadingSpace", new RecConstructor("/LoadingSpace", false));
            SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
            s.isSpaceSceneId = [](const std::string &id) { return id.compare(0, 6, "space_") == 0; };
            if (withTable)
                s.getSpecialLoadingTable = []() { return std::string("live_motd"); };
            else
                s.getSpecialLoadingTable = []() { return std::string(); };
            SwgCuiLoginHost::services().getSceneId = []() { return std::string("tatooine"); };
            SwgCuiLoginHost::services().hasScene = []() { return true; };
            SwgCuiManager::install();
            MessageDispatch::Emitter emitter;

            CHECK(CuiLoadingPicker::isFirstLoadingScreenPending());
            g_events.clear();
            emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingEnabled");
            if (withTable)
            {
                CHECK(has("activate:LoadingSpace") && !has("activate:LoadingGround"));
                CHECK(!CuiLoadingPicker::isFirstLoadingScreenPending());
            }
            else
            {
                CHECK(has("activate:LoadingGround") && !has("activate:LoadingSpace"));
                CHECK(CuiLoadingPicker::isFirstLoadingScreenPending());                   // only the special branch clears the flag
            }
            CuiLoadingStages::setLoadingGroundShowing(true);                              // what the real page's performActivate does
            g_events.clear();
            emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingDisabled");
            CHECK(has(withTable ? "deactivate:LoadingSpace" : "deactivate:LoadingGround"));
            CuiLoadingStages::setLoadingGroundShowing(false);

            // the next zone-in (another character, the application still open): the planet's ground page
            g_events.clear();
            emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingEnabled");
            CHECK(has("activate:LoadingGround") && !has("activate:LoadingSpace"));
            CuiLoadingStages::setLoadingGroundShowing(true);
            emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingDisabled");

            SwgCuiManager::remove();
            CuiMediator::garbageCollect(true);
            CuiMediatorFactory::remove();
            UIManager::gUIManager().SetRootPage(nullptr);
            CuiLoadingStages::setLoadingGroundShowing(false);
            SwgCuiCoreHost::reset();
            SwgCuiLoginHost::reset();
            LocalizationManager::remove();
        }
        CuiLoadingPicker::resetForTesting();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        PerThreadData::install();
        IffSource::setProvider(&g_prov);
        DataTableManager::install(false);
        Random::install(77);
        testLoadingSpacePage();
        testRegistration();
        testTransition();
        testFirstLoadingPage();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
