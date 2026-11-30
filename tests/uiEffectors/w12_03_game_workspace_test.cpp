// w12_03_game_workspace_test -- the permanent game workspace (CuiWorkspace::setGameWorkspace, called by SwgCuiHud's constructor) and the
// windows that open in it by name (CuiMediatorFactory::activateInWorkspace / toggleInWorkspace, which the HUD window manager's window keys and by-name routes
// reach), with the UI effectors the workspace and its windows run (CuiWorkspace::setEffectors / updateOpacities / addMediator).
//
// The service CuiMediatorHost::services().getGameWorkspace used to be bound only while HudTargeting::examineObject ran, so these routes answered true
// and opened nothing; the test pins that the binding exists as soon as a game workspace has been set and that a window opens, toggles and animates.
#include "TestHarness.h"
#include "CuiCoreTestSupport.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiWorkspace.h"
#include "UIClock.h"
#include "UIColorEffector.h"
#include "UIManager.h"
#include "UIOpacityEffector.h"
#include "UIPage.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace CuiTest;

namespace
{
    class W12Mediator : public TestMediator
    {
    public:
        explicit W12Mediator(UIPage &page) : TestMediator("W12Mediator", page) {}
    };

    const char *const kDoc =
        "<Page Name='top' Size='800,600'>"
        "<Page Name='glowFocused' Size='10,10' Visible='true'/>"
        "<Page Name='w12template' Size='100,50' Location='10,10' Visible='false'/>"
        "<Page Name='effectors'>"
        "<OpacityEffector Name='enable' TargetOpacity='1' Speed='3'/>"
        "<OpacityEffector Name='disable' TargetOpacity='0.5' Speed='3'/>"
        "</Page>"
        "</Page>";

    void advance(unsigned long &now, int heartbeats)
    {
        for (int i = 0; i < heartbeats; ++i)
        {
            now += 17;
            UIManager::gUIManager().Update();
        }
    }

    void testBinding()
    {
        std::printf("the game workspace binding\n");
        CuiMediatorHost::reset();
        CHECK(!CuiMediatorHost::services().getGameWorkspace);                        // nothing is bound before a workspace exists
        unsigned long now = 5000;
        UIManager::SetTimeSource([&now]() { return now; });

        UIPage *top = loadPage(kDoc, nullptr);
        CHECK(top != nullptr);
        top->Attach(nullptr);
        UIManager::gUIManager().SetRootPage(top);

        CuiWorkspace *ws = new CuiWorkspace(*top, true);
        CuiWorkspace::setGameWorkspace(ws);                                           // SwgCuiHud's constructor
        CHECK(CuiMediatorHost::services().getGameWorkspace);                          // ... binds the service for good
        CHECK(CuiMediatorHost::services().getGameWorkspace() == static_cast<CuiWorkspaceHost *>(ws));
        ws->setEnabled(true);

        // the HUD window manager's effectors (SwgCuiHudWindowManager::activate: effectorEnable / effectorDisable): real opacity effectors
        UIBaseObject *enable = top->GetObjectFromPath("/effectors.enable", TUIEffector);
        UIBaseObject *disable = top->GetObjectFromPath("/effectors.disable", TUIEffector);
        CHECK(enable != nullptr && disable != nullptr && enable->IsA(TUIOpacityEffector));
        ws->setEffectors(enable, disable);
        CHECK(ws->getEffectorEnabled() == enable && ws->getEffectorDisabled() == disable);
        ws->updateOpacities(0.75f, 0.25f);                                            // UIOpacityEffector::SetTargetOpacity
        CHECK_EQ(static_cast<UIOpacityEffector *>(enable)->GetTargetOpacity(), 0.75f);
        CHECK_EQ(static_cast<UIOpacityEffector *>(disable)->GetTargetOpacity(), 0.25f);

        // a window opens in the workspace by name
        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("WS_W12Test", new CuiMediatorFactory::Constructor<W12Mediator>("/w12template", true));
        CHECK(CuiMediatorFactory::isValidName("WS_W12Test"));
        CuiMediator *m = CuiMediatorFactory::activateInWorkspace("WS_W12Test", false, true);
        CHECK(m != nullptr);                                                          // before null (no workspace behind the service)
        if (m)
        {
            if (!m->isActive())
                m->open();                                                            // the frame update that follows openNextFrame
            CHECK(m->isActive());
            CHECK(ws->hasMediator(*m));
            CHECK(ws->findMediatorByType(typeid(W12Mediator)) == m);
            // addMediator wired the window's enable / disable effectors: OnEnableEffector names the enable effector's path
            UIString path;
            CHECK(m->getPage().GetProperty(UILowerString("OnEnableEffector"), path) && UIUnicode::wideToNarrow(path) == enable->GetFullPath());
            CHECK(m->getPage().GetProperty(UILowerString("OnDisableEffector"), path) && UIUnicode::wideToNarrow(path) == disable->GetFullPath());

            // enabling / disabling the window runs the opacity effector: the page fades to the target
            m->getPage().SetEnabled(true);                                            // (the window may start disabled while the pointer is hidden)
            m->getPage().SetEnabled(false);
            CHECK(UIManager::gUIManager().HasEffector(static_cast<UIOpacityEffector *>(disable), &m->getPage()));
            m->getPage().SetOpacity(1.0f);
            advance(now, 40);
            CHECK(std::fabs(m->getPage().GetOpacity() - 0.25f) < 1e-5f);              // speed 3 = 0.05 per heartbeat: 1.0 -> 0.25 in 15 heartbeats, then it holds
            m->getPage().SetEnabled(true);
            CHECK(UIManager::gUIManager().HasEffector(static_cast<UIOpacityEffector *>(enable), &m->getPage()));
            CHECK(!UIManager::gUIManager().HasEffector(static_cast<UIOpacityEffector *>(disable), &m->getPage()));   // OnEnable cancelled the OnDisable one
            advance(now, 40);
            CHECK(std::fabs(m->getPage().GetOpacity() - 0.75f) < 1e-5f);

            // the window key toggles (toggleInWorkspace): active -> closes next frame; closed -> opens
            CuiMediatorFactory::clearActivatedThisFrame();
            CHECK(CuiMediatorFactory::toggleInWorkspace("WS_W12Test") == m);
            CHECK(m->isCloseNextFrame());
            m->update(0.0f);
            CHECK(!m->isActive());
            CuiMediatorFactory::clearActivatedThisFrame();
            CHECK(CuiMediatorFactory::toggleInWorkspace("WS_W12Test") == m);
            m->update(0.0f);
            if (!m->isActive())
                m->open();
            CHECK(m->isActive());
        }

        // destroying the HUD takes the workspace away: the routes answer nothing again, the service stays bound
        CuiMediatorFactory::clearActivatedThisFrame();
        delete ws;
        CHECK(CuiWorkspace::getGameWorkspace() == nullptr);
        CHECK(CuiMediatorHost::services().getGameWorkspace);
        CHECK(CuiMediatorHost::services().getGameWorkspace() == nullptr);
        CHECK(CuiMediatorFactory::activateInWorkspace("WS_W12Test", false, true) == nullptr);
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
        UIManager::SetTimeSource([]() { return 0ul; });
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testBinding();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
