// cui_core_unit_test -- behaviour of the CUI core (CuiMediator, CuiMediatorFactory, CuiManagerManager, CuiMessageBox registry, CuiLoadingManager, CuiSoundManager /
// SoundCanvas, CuiIoWin state, CuiManager input claims).  Every expected value is derived by hand.
#include "TestHarness.h"
#include "Audio.h"
#include "CuiCoreTestSupport.h"

#include "CuiIoWin.h"
#include "CuiLoadingManager.h"
#include "CuiManager.h"
#include "CuiManagerManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiSoundCanvas.h"
#include "CuiSoundManager.h"
#include "DataTableManager.h"
#include "DebugFlags.h"
#include "Emitter.h"
#include "Fatal.h"
#include "IffSource.h"
#include "Message.h"
#include "NetworkId.h"
#include "PerThreadData.h"
#include "Receiver.h"
#include "UIManager.h"

#include <cstring>
#include <limits>
#include <string>

using namespace CuiTest;

namespace
{
    int g_destroyed = 0;

    class CountedMediator : public TestMediator
    {
    public:
        explicit CountedMediator(UIPage &page) : TestMediator("CountedMediator", page) {}
        virtual ~CountedMediator() { ++g_destroyed; }
    };

    // settings / popup help / checkbox hooks record into this log
    std::vector<std::string> g_log;

    void installHooks()
    {
        CuiMediatorHost::Services &s = CuiMediatorHost::services();
        s.settingsClearDataForOwner = [](const std::string &o) { g_log.push_back("clear:" + o); };
        s.settingsSaveBoolean = [](const std::string &o, const char *n, bool v) { g_log.push_back("saveBool:" + o + ":" + n + ":" + (v ? "1" : "0")); };
        s.settingsLoadBoolean = [](const std::string &o, const char *n, bool &) { g_log.push_back("loadBool:" + o + ":" + n); };
        s.settingsSaveSize = [](const std::string &o, const UISize &z) { g_log.push_back("saveSize:" + o + ":" + std::to_string(z.x) + "x" + std::to_string(z.y)); };
        s.settingsSaveLocation = [](const std::string &o, const UIPoint &p) { g_log.push_back("saveLoc:" + o + ":" + std::to_string(p.x) + "," + std::to_string(p.y)); };
        s.settingsLoadSize = [](const std::string &, UISize &z) { z = UISize(30, 20); };
        s.settingsLoadLocation = [](const std::string &, UIPoint &p) { p = UIPoint(-5, 7); };
        s.settingsSetDirty = [](bool d) { g_log.push_back(d ? "dirty1" : "dirty0"); };
        s.checkboxSetChecked = [](UIWidget &, bool c, bool cb) { g_log.push_back(std::string("check:") + (c ? "1" : "0") + (cb ? "1" : "0")); };
        s.popContextWidgetsFor = [](UIPage &) { g_log.push_back("popContext"); };
        s.getShowPopupHelp = []() { return true; };
        s.popupHelpSetData = [](CuiMediator &, CuiMediator &, UIBaseObject &d) { g_log.push_back("popupData:" + d.GetName()); };
        s.popupHelpSetForceClose = [](CuiMediator &, bool f) { g_log.push_back(f ? "forceClose1" : "forceClose0"); };
        s.popupHelpAutoPosition = [](CuiMediator &) { g_log.push_back("popupAutoPosition"); };
        s.textboxSelectAllAtEnd = [](UIWidget &) { g_log.push_back("textboxSelect"); };
    }

    void resetHooks()
    {
        CuiMediatorHost::reset();
        g_log.clear();
        installHooks();
    }

    std::string log() { std::string s; for (size_t i = 0; i < g_log.size(); ++i) s += (i ? "|" : "") + g_log[i]; return s; }

    UIPage *makePage(const char *medName = "med")
    {
        return loadPage(std::string("<Page Name='top' Size='200,100'><Page Name='") + medName + "' Size='50,40' Visible='true'/></Page>", medName);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testBasicLifecycle()
    {
        std::printf("-- CuiMediator: construction, activate, deactivate\n");
        resetHooks();
        UIPage *page = makePage();
        CHECK(page && page->IsVisible());
        const int pendingBefore = static_cast<int>(CuiMediator::getPendingMediatorCount());
        const int listedBefore = CuiMediator::getRemainingMediatorCount();
        TestMediator *m = new TestMediator(*page);
        CHECK_EQ(m->getStates(), 0x101001bu);                        // the initial states
        CHECK(!page->IsVisible());                                   // the constructor hides the page
        CHECK_EQ(m->getRefCount(), 0);
        CHECK_EQ(static_cast<int>(CuiMediator::getPendingMediatorCount()), pendingBefore + 1);      // pushed on the "add next" list
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), listedBefore);
        CuiMediator::updateAll(0.1f);                                // pending -> list
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), listedBefore + 1);
        CHECK_EQ(static_cast<int>(CuiMediator::getPendingMediatorCount()), 0);
        CHECK(m->getSettingsEnabled() && m->isMaximizable() && m->isMovable() && m->isResizable() && m->isIconifiable() && !m->isCloseable());

        m->activate("prev");
        CHECK(m->isActive() && page->IsVisible());
        CHECK_EQ(m->activateCalls, 1);
        CHECK(std::strcmp(m->getPreviousMediator(), "prev") == 0);
        CHECK_EQ(m->loadCalls, 1);                                   // settings enabled and not yet loaded -> loadSettings once
        CHECK(m->hasState(CuiMediator::MS_settingsLoaded));
        m->activate();
        CHECK_EQ(m->activateCalls, 1);                               // an active mediator is not activated again
        CHECK_EQ(m->loadCalls, 1);

        g_log.clear();
        m->deactivate();
        CHECK(!m->isActive() && !page->IsVisible());
        CHECK_EQ(m->deactivateCalls, 1);
        CHECK_EQ(m->saveCalls, 1);                                   // settings enabled -> saveSettings
        CHECK_EQ(log(), "popContext|clear:TestMediator");           // popup menus released first; saveSettings clears the owner's data
        m->deactivate();
        CHECK_EQ(m->deactivateCalls, 1);

        // activate again: settings are loaded only once
        m->activate();
        CHECK_EQ(m->loadCalls, 1);
        // a disabled workspace defers the activation
        m->deactivate();
        RecordingWorkspace ws(*page);
        ws.enabled = false;
        m->setContainingWorkspace(&ws);
        m->activate("ignored");
        CHECK(!m->isActive() && m->wasVisible());
        CHECK(m->getPreviousMediator() == nullptr || std::strcmp(m->getPreviousMediator(), "prev") == 0);   // previous is NOT updated before the check
        ws.enabled = true;
        ws.events.clear();
        m->activate();
        CHECK(m->isActive() && !m->wasVisible());                    // setWasVisible(false) on a real activation
        CHECK_EQ(ws.joined(), "updateGlow");
        ws.events.clear();
        m->deactivate();
        CHECK_EQ(ws.joined(), "updateGlow");
        m->setContainingWorkspace(nullptr);

        CuiMediator::garbageCollect(true);
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), listedBefore);
    }

    void testStatesAndFlags()
    {
        std::printf("-- CuiMediator: state bits, enabling, aspect ratio, restore rect\n");
        resetHooks();
        UIPage *page = makePage("states");
        TestMediator *m = new TestMediator(*page);
        CHECK(m->setState(CuiMediator::MS_closeable));               // returns whether the bit changed
        CHECK(!m->setState(CuiMediator::MS_closeable));
        CHECK(m->removeState(CuiMediator::MS_closeable));
        CHECK(!m->removeState(CuiMediator::MS_closeable));
        m->setIconified(true);
        CHECK(m->isIconified());
        m->setStickyVisible(true);
        CHECK(m->isStickyVisible());
        m->setIsUpdating(true);
        CHECK(m->isUpdating());
        m->setSettingsEnabled(false);
        CHECK(!m->getSettingsEnabled());
        m->setSettingsAutoSizeLocation(true, false);
        CHECK(m->hasState(CuiMediator::MS_settingsAutoSize) && !m->hasState(CuiMediator::MS_settingsAutoLoc));
        m->setEnabled(true);
        CHECK(m->isEnabled() && page->IsEnabled());
        m->setEnabled(false);
        CHECK(!m->isEnabled() && !page->IsEnabled());

        UIFloatPoint ratio(9.0f, 9.0f);
        CHECK(!m->getLockedAspectRatio(ratio) && ratio.x == 0.0f && ratio.y == 0.0f);
        m->setLockedAspectRatio(UIFloatPoint(4.0f, 3.0f));
        CHECK(m->getLockedAspectRatio(ratio) && ratio.x == 4.0f && ratio.y == 3.0f);
        m->setLockedAspectRatio(UIFloatPoint(4.0f, 0.0f));
        CHECK(!m->getLockedAspectRatio(ratio) && ratio.x == 4.0f);   // the value is returned either way

        UIPoint loc;
        CHECK(!m->getIconLocation(loc));
        UIBaseObject *iconObj = loadPage("<Page Name='icon' Location='7,9' Size='4,4'/>", nullptr);
        UIWidget *icon = dynamic_cast<UIWidget *>(iconObj);
        class IconCallback : public UIEventCallback {} iconCallback;
        m->setIcon(icon, &iconCallback);
        CHECK(m->getIconLocation(loc) && loc.x == 7 && loc.y == 9);
        CHECK(icon->HasCallback(&iconCallback));
        m->setIcon(nullptr, nullptr);
        CHECK(!m->getIconLocation(loc));

        m->setRestoreRect(UIRect(1, 2, 3, 4));
        CHECK(m->getRestoreRect() == UIRect(1, 2, 3, 4));
        m->fetch();
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void testInputClaims()
    {
        std::printf("-- CuiMediator: pointer / keyboard / toggle claims\n");
        resetHooks();
        UIPage *page = makePage("claims");
        TestMediator *m = new TestMediator(*page);
        const int p0 = CuiMediator::getCountPointerInputActive(), k0 = CuiMediator::getCountKeyboardInputActive(), t0 = CuiMediator::getCountInputToggleActive();
        m->activate();
        m->setPointerInputActive(true);
        m->setPointerInputActive(true);                              // idempotent: the bit did not change
        m->setKeyboardInputActive(true);
        m->setInputToggleActive(true);
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), p0 + 1);
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), k0 + 1);
        CHECK_EQ(CuiMediator::getCountInputToggleActive(), t0 + 1);
        CHECK(m->getPointerInputActive() && m->getKeyboardInputActive() && m->getInputToggleActive());
        m->deactivate();                                             // releases all three
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), p0);
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), k0);
        CHECK_EQ(CuiMediator::getCountInputToggleActive(), t0);
        CHECK(!m->getPointerInputActive() && !m->getKeyboardInputActive() && !m->getInputToggleActive());

        CuiMediator::incrementPointerInputActiveCount(2);
        CuiMediator::incrementKeyboardInputActiveCount(3);
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), p0 + 2);
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), k0 + 3);
        CuiMediator::incrementPointerInputActiveCount(-2);
        CuiMediator::incrementKeyboardInputActiveCount(-3);
        m->fetch();
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    const char *const kCodeDataDoc =
        "<Page Name='top' Size='200,100'>"
        "<Page Name='med' Size='50,40' Visible='true'>"
        "<Data Name='CodeData' ButtonClose='ButtonClose' StickyVisible='true' FocusGlow='false' KeyboardInputActive='true' WidgetToFocus='wf'/>"
        "<Button Name='ButtonClose'/><Button Name='ButtonMaximize'/><Button Name='ButtonMinimize'/><Checkbox Name='checkPopupHelp'/><Page Name='wf'/>"
        "<DataSource Name='PopupHelp'><Data Name='d0'/><Data Name='d1'/></DataSource>"
        "</Page></Page>";

    void testCodeData()
    {
        std::printf("-- CuiMediator: CodeData (buttons, check box, popup help, sticky, keyboard)\n");
        resetHooks();
        UIPage *page = loadPage(kCodeDataDoc, "med");
        CHECK(page != nullptr);
        CallbackMediator *m = new CallbackMediator(*page);
        // iconifiable|maximizable|movable|resizable|settingsEnabled|popupHelpOk + stickyVisible (CodeData) + getsKeyboardInput (KeyboardInputActive)
        CHECK_EQ(m->getStates(), 0x101001bu | CuiMediator::MS_stickyVisible | CuiMediator::MS_getsKeyboardInput);
        CHECK(!m->getShowFocusedGlowRect());                         // FocusGlow=false
        CHECK(!m->hasState(CuiMediator::MS_hasStartSize));           // the start size is read from the StickyVisible property: "true" is not a point
        CHECK(m->getButtonClose() != nullptr);
        CHECK_EQ(log(), "check:00");                                 // the check box is reset (SetChecked(false, false)) once
        TestButton *close = dynamic_cast<TestButton *>(page->GetChild("ButtonClose"));
        TestButton *maxi = dynamic_cast<TestButton *>(page->GetChild("ButtonMaximize"));
        TestButton *mini = dynamic_cast<TestButton *>(page->GetChild("ButtonMinimize"));
        TestCheckbox *check = dynamic_cast<TestCheckbox *>(page->GetChild("checkPopupHelp"));
        CHECK(close && maxi && mini && check);
        CHECK_EQ(static_cast<int>(close->GetRefCount()), 2);         // the page + the mediator

        m->fetch();
        CuiMediator::updateAll(0.0f);
        const int k0 = CuiMediator::getCountKeyboardInputActive();
        g_log.clear();
        m->activate();
        CHECK(m->isActive());
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), k0 + 1);   // MS_getsKeyboardInput claims the keyboard
        CHECK(m->getKeyboardInputActive());
        // button handling: close -> closeThroughWorkspace -> close() (no workspace)
        close->press();
        CHECK_EQ(m->closeCalls, 1);
        // the object callback list is empty, the mediator itself is a UIEventCallback: registering a widget adds it
        m->registerMediatorObject(*maxi, true);
        CHECK(m->isRegisteredMediatorObject(*maxi) && !m->isRegisteredMediatorObject(*mini));
        maxi->press();
        CHECK_EQ(m->buttonPresses, 1);                               // the mediator is now a callback of the maximize button
        m->registerMediatorObject(*mini, false);                    // an active mediator adds itself whatever the flag says; the flag only matters for activate / deactivate
        mini->press();
        CHECK_EQ(m->buttonPresses, 2);
        // popup help: checkbox set starts it (needs a workspace), unset stops it
        g_log.clear();
        check->unset();
        CHECK(m->getStates() & CuiMediator::MS_settingsEnabled);
        CHECK_EQ(log().substr(0, 8), "check:00");                    // stopPopupHelp unchecks the box, then saves the settings
        CHECK_EQ(m->saveCalls, 3);                                   // activate() (startPopupHelp -> stopPopupHelp), close() and the unset each saved once
        m->deactivate();
        CHECK(!m->getKeyboardInputActive());
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), k0);
        // enabling disables the three buttons too, the check box stays
        m->setEnabled(false);
        CHECK(!close->IsEnabled() && !maxi->IsEnabled() && !mini->IsEnabled() && check->IsEnabled());
        m->release();
        CuiMediator::garbageCollect(true);
        CHECK_EQ(static_cast<int>(close->GetRefCount()), 1);         // the mediator dropped its references in the destructor
    }

    void testPopupHelp()
    {
        std::printf("-- CuiMediator: popup help sequence\n");
        resetHooks();
        UIPage *page = loadPage(kCodeDataDoc, "med");
        UIPage *wsPage = loadPage("<Page Name='ws' Size='300,300'><Page Name='PopupHelp' Size='20,20'/></Page>", "ws");
        UIManager::gUIManager().SetRootPage(wsPage);
        TestMediator *m = new TestMediator(*page);
        RecordingWorkspace ws(*wsPage);
        CuiMediator::updateAll(0.0f);
        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("PopupHelp", new CuiMediatorFactory::Constructor<TestMediator>("PopupHelp", true));   // duplicate only: created inside the workspace
        CuiMediatorHost::services().getGameWorkspace = [&ws]() -> CuiWorkspaceHost * { return &ws; };
        m->setContainingWorkspace(&ws);
        m->fetch();
        g_log.clear();
        m->activate();
        // loadSettings (loadBoolean), then startPopupHelp: stopPopupHelp (uncheck, save), index 0, check, create the popup, setData(entry 0)
        CHECK_EQ(log(), "loadBool:TestMediator:popupHelpEnabled|check:00|clear:TestMediator|saveBool:TestMediator:popupHelpEnabled:0|check:10|popupData:d0");
        CHECK(m->hasState(CuiMediator::MS_popupHelpOk));
        CuiMediator *popup = CuiMediatorFactory::activateInWorkspace("PopupHelp", true, false);     // the instance made this frame
        CHECK(popup != nullptr && popup->getRefCount() == 1 && popup->isOpenNextFrame());

        // closing the first popup with okNext shows entry 1
        g_log.clear();
        m->onPopupHelpClose(*popup, true);
        CHECK_EQ(log(), "popupData:d1|check:10|clear:TestMediator|saveBool:TestMediator:popupHelpEnabled:1");
        CHECK(m->hasState(CuiMediator::MS_popupHelpOk));
        // the second close runs out of entries: the help ends, the box is unchecked
        g_log.clear();
        m->onPopupHelpClose(*popup, true);
        CHECK_EQ(log(), "check:00|clear:TestMediator|saveBool:TestMediator:popupHelpEnabled:0");
        CHECK(!m->hasState(CuiMediator::MS_popupHelpOk));
        CHECK_EQ(popup->getRefCount(), 0);                           // released by onPopupHelpClose twice, fetched twice
        // a close from a mediator that is not the current popup is ignored
        g_log.clear();
        m->onPopupHelpClose(*popup, true);
        CHECK(g_log.empty());

        // deactivation closes a running popup through the force-close hook and closeNextFrame
        m->stopPopupHelp();
        m->startPopupHelp();
        CHECK(m->hasState(CuiMediator::MS_popupHelpOk));
        g_log.clear();
        m->deactivate();
        CHECK(log().find("forceClose1") != std::string::npos);
        m->setContainingWorkspace(nullptr);
        m->release();
        popup->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CuiMediatorFactory::remove();
        CuiMediatorHost::services().getGameWorkspace = nullptr;
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    void testNextFrameAndGarbage()
    {
        std::printf("-- CuiMediator: open / close next frame, garbage collection\n");
        resetHooks();
        g_destroyed = 0;
        UIPage *p1 = makePage("a1");
        UIPage *p2 = makePage("a2");
        UIPage *p3 = makePage("a3");
        CountedMediator *a = new CountedMediator(*p1);
        CountedMediator *b = new CountedMediator(*p2);
        CountedMediator *c = new CountedMediator(*p3);
        CuiMediator::updateAll(0.0f);
        a->fetch();
        // a has a reference: openNextFrame -> the next updateAll opens it
        a->openNextFrame();
        CHECK(a->isOpenNextFrame());
        CuiMediator::updateAll(0.0f);
        CHECK(a->isActive() && !a->isOpenNextFrame());
        a->closeNextFrame();                                         // deactivates at once, the flag stays until the next frame
        CHECK(!a->isActive() && a->isCloseNextFrame());
        CuiMediator::updateAll(0.0f);
        CHECK(!a->isCloseNextFrame());
        CHECK_EQ(a->closeCalls, 1);                                  // closeThroughWorkspace without a workspace -> close()
        // opening a again and closing through the workspace-less path leaves openNextFrame cleared
        a->open();
        CHECK(a->isActive());
        a->closeThroughWorkspace();
        CHECK_EQ(a->closeCalls, 2);
        a->setState(CuiMediator::MS_closeDeactivates);
        a->closeThroughWorkspace();                                  // close(): closeDeactivates -> deactivate
        CHECK(!a->isActive());

        // b: refcount 0 and openNextFrame -> not collected unless forced; c: refcount 0 -> collected
        b->openNextFrame();
        CuiMediator::garbageCollect(false);
        CHECK_EQ(g_destroyed, 1);                                    // only c
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), 2);       // a, b
        CuiMediator::garbageCollect(true);
        CHECK_EQ(g_destroyed, 2);                                    // b too; a is referenced
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), 1);
        a->release();
        CuiMediator::garbageCollect(false);
        CHECK_EQ(g_destroyed, 3);
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), 0);
        (void)c;

        // a mediator created and flagged openNextFrame before its first updateAll is opened by the merge loop
        UIPage *p4 = makePage("a4");
        TestMediator *d = new TestMediator(*p4);
        d->openNextFrame();
        CuiMediator::updateAll(0.0f);
        CHECK(d->isActive() && !d->isOpenNextFrame());
        CuiMediator::garbageCollect(true);                           // deactivates, then deletes
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), 0);

        // debugPrintMediators format: list, (add), (addNext)
        UIPage *p5 = makePage("a5");
        UIPage *p6 = makePage("a6");
        TestMediator *e = new TestMediator("Eee", *p5);
        CuiMediator::updateAll(0.0f);
        TestMediator *f = new TestMediator("Fff", *p6);
        e->fetch();
        e->fetch();
        e->activate();
        std::string text;
        CuiMediator::debugPrintMediators(text);
        char expected[512];
        std::snprintf(expected, sizeof(expected), "          %40s ref=%2d active=%d\n(addNext) %40s ref=%2d active=%d\n", "Eee", 2, 1, "Fff", 0, 0);
        CHECK_EQ(text, std::string(expected));
        e->release();
        e->release();
        (void)f;
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void testWorkspacePaths()
    {
        std::printf("-- CuiMediator: workspace, maximize / restore, open\n");
        resetHooks();
        UIPage *top = loadPage("<Page Name='top' Size='200,100'><Page Name='med' Location='10,20' Size='50,40'/><Page Name='ws' Size='300,300'/></Page>", nullptr);
        UIPage *page = dynamic_cast<UIPage *>(top->GetChild("med"));
        TestMediator *m = new TestMediator(*page);
        // no workspace: maximize fills the parent
        m->maximizeThroughWorkspace();
        CHECK(m->isMaximized());
        CHECK(page->GetSize() == UISize(200, 100) && page->GetLocation() == UIPoint(0, 0));
        CHECK(m->getRestoreRect() == UIRect(10, 20, 60, 60));
        m->maximizeThroughWorkspace();                               // maximized -> restore: the saved rect comes back
        CHECK(!m->isMaximized());
        CHECK(page->GetSize() == UISize(50, 40) && page->GetLocation() == UIPoint(10, 20));

        RecordingWorkspace ws(*dynamic_cast<UIPage *>(top->GetChild("ws")));
        m->setContainingWorkspace(&ws);
        m->maximizeThroughWorkspace();
        m->setState(CuiMediator::MS_maximized);
        m->maximizeThroughWorkspace();
        m->closeThroughWorkspace();
        CHECK_EQ(ws.joined(), "maximize,restore,close");
        CHECK_EQ(m->closeCalls, 1);                                  // the workspace calls back into close()

        // open(): the workspace gets the mediator, focuses it, then it is activated
        ws.events.clear();
        m->setContainingWorkspace(&ws);
        m->open();
        CHECK(m->isActive());
        CHECK_EQ(ws.joined(), "add,focus1,updateGlow");
        ws.events.clear();
        m->deactivate();
        m->open();                                                   // already a member: no add
        CHECK_EQ(ws.joined().substr(0, 12), "updateGlow,f");
        m->setContainingWorkspace(nullptr);
        m->deactivate();

        // loadSizeLocation: the settings values are clamped into the parent and handed to the workspace
        m->setContainingWorkspace(&ws);
        m->setSettingsAutoSizeLocation(true, true);
        ws.events.clear();
        m->loadSizeLocation(true, true);                             // hooks: size 30x20, location (-5,7) -> left clamped to 0, right 25, bottom 27
        CHECK_EQ(ws.joined(), "autoPosition");
        CHECK(ws.lastRect == UIRect(0, 7, 25, 27));
        m->setContainingWorkspace(nullptr);
        m->loadSizeLocation(true, true);
        CHECK(page->GetRect() == UIRect(0, 7, 25, 27));
        m->loadSizeLocation(false, false);                           // nothing to do
        m->fetch();
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void testAssociatedObject()
    {
        std::printf("-- CuiMediator: associated object range check\n");
        resetHooks();
        UIPage *page = makePage("assoc");
        TestMediator *m = new TestMediator(*page);
        RecordingWorkspace ws(*page);
        float now = 0.0f;
        int lostCalls = 0;
        Object *lostObject = reinterpret_cast<Object *>(1);
        CuiMediatorHost::services().getElapsedTime = [&now]() { return now; };
        CuiMediatorHost::services().getPlayer = []() -> Object * { return nullptr; };
        CuiMediatorHost::services().reportObjectOutOfRange = [&lostCalls, &lostObject](Object *o) { ++lostCalls; lostObject = o; };

        m->setContainingWorkspace(&ws);
        m->activate();
        m->setAssociatedObjectId(NetworkId(77));
        CHECK(!m->isUpdating());                                     // no range yet
        m->setMaxRangeFromObject(5.0f);
        CHECK(m->isUpdating());                                      // active + valid id + range > 0 -> updating
        now = 0.5f;
        m->update(0.0f);                                             // less than a second since the last check (0): nothing
        CHECK_EQ(lostCalls, 0);
        now = 1.0f;
        m->update(0.0f);                                             // 1.0 <= 1.0 - 0: checked; the player is missing -> lost
        CHECK_EQ(lostCalls, 1);
        CHECK(lostObject == nullptr);
        CHECK_EQ(ws.joined().find("close") != std::string::npos ? 1 : 0, 1);   // closeThroughWorkspace
        now = 1.5f;
        m->update(0.0f);                                             // only 0.5 s since the check
        CHECK_EQ(lostCalls, 1);
        // fcomp 1.0 / test ah,5 / jnp: only "less than one second" skips the check; an unordered (NaN) difference runs it
        now = std::numeric_limits<float>::quiet_NaN();
        m->update(0.0f);
        CHECK_EQ(lostCalls, 2);
        // without a workspace nothing is checked
        m->setContainingWorkspace(nullptr);
        now = 10.0f;
        m->update(0.0f);
        CHECK_EQ(lostCalls, 2);
        // an invalid id never updates
        TestMediator *n = new TestMediator("other", *makePage("assoc2"));
        n->setMaxRangeFromObject(5.0f);
        n->activate();
        CHECK(!n->isUpdating());
        n->fetch();
        n->release();
        m->fetch();
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void testCodeDataErrors()
    {
        std::printf("-- CuiMediator: CodeData error paths\n");
        resetHooks();
        UIPage *page = loadPage(
            "<Page Name='top'><Page Name='med'><Data Name='CodeData' Missing='nowhere' Wrong='tb' Direct='x'/><Page Name='tb'/><Button Name='x'/></Page></Page>", "med");
        TestMediator *m = new TestMediator(*page);
        UIBaseObject *codeData = page->GetChild("CodeData");
        FoundationDebug::resetWarningCount();
        UIBaseObject *r = m->getCodeDataObject(codeData, TUIButton, "Missing", true);
        CHECK(r == nullptr && FoundationDebug::getWarningCount() == 1);          // an unresolvable path is only a warning when optional
        bool threw = false;
        try { m->getCodeDataObject(codeData, TUIButton, "Missing", false); } catch (const FatalException &) { threw = true; }
        CHECK(threw);
        // a wrong type is always fatal
        threw = false;
        try { m->getCodeDataObject(codeData, TUIButton, "Wrong", true); } catch (const FatalException &e) { threw = std::string(e.what()).find("type mismatch") != std::string::npos; }
        CHECK(threw);
        // no property at all: the child of the page with that name
        CHECK(m->getCodeDataObject(codeData, TUIButton, "x", false) == page->GetChild("x"));
        CHECK(m->getCodeDataObject(codeData, TUIButton, "absent", true) == nullptr);
        threw = false;
        try { m->getCodeDataObject(codeData, TUIButton, "absent", false); } catch (const FatalException &e) { threw = std::string(e.what()).find("Unable to find CodeData property 'absent'") != std::string::npos; }
        CHECK(threw);
        // no code data
        threw = false;
        try { m->getCodeDataObject(nullptr, TUIButton, "x", false); } catch (const FatalException &e) { threw = std::string(e.what()).find("CuiMediator no code data for [") != std::string::npos; if (!threw) std::printf("   fatal text: %s\n", e.what()); }
        CHECK(threw);
        CHECK(m->getCodeDataObject(nullptr, TUIButton, "x", true) == nullptr);
        UIString text;
        CHECK(m->getCodeDataString("Direct", text) && text == UIUnicode::narrowToWide("x"));
        CHECK(!m->getCodeDataString("nothing", text));
        m->fetch();
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testFactory()
    {
        std::printf("-- CuiMediatorFactory\n");
        resetHooks();
        UIPage *top = loadPage("<Page Name='top' Size='200,100'><Page Name='p1'/><Page Name='p2'/><Page Name='dup'/></Page>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        CHECK(CuiMediatorFactory::isInstalled());
        CuiMediatorFactory::addConstructor("Alpha", new CuiMediatorFactory::Constructor<CountedMediator>("p1"));
        CuiMediatorFactory::addConstructor("beta", new CuiMediatorFactory::Constructor<CountedMediator>("p2"));
        CuiMediatorFactory::addConstructor("Alpha", new CuiMediatorFactory::Constructor<CountedMediator>("p2"));   // std::map::insert keeps the first (and leaks the second)
        CHECK(CuiMediatorFactory::isValidName("alpha") && CuiMediatorFactory::isValidName("BETA") && !CuiMediatorFactory::isValidName("gamma"));
        CHECK(CuiMediatorFactory::findConstructor("ALPHA") != nullptr && CuiMediatorFactory::findConstructor("zzz") == nullptr);

        g_destroyed = 0;
        CHECK(CuiMediatorFactory::get("alpha", false) == nullptr);   // not created yet
        CuiMediator *a = CuiMediatorFactory::get("alpha");
        CHECK(a != nullptr && a->getRefCount() == 1);                // Constructor::get fetches
        CHECK(CuiMediatorFactory::get("ALPHA", false) == a);
        CHECK(CuiMediatorFactory::getType<CountedMediator>("Alpha") == a);

        // activate: the previous-mediator pointer, the activation and the console focus (no console here)
        CuiMediator *act = CuiMediatorFactory::activate("alpha", "beta");
        CHECK(act == a && a->isActive() && std::strcmp(a->getPreviousMediator(), "beta") == 0);
        CHECK(CuiMediatorFactory::toggle("alpha") == false && !a->isActive());     // active -> deactivate, returns false
        CHECK(CuiMediatorFactory::toggle("alpha") == true && a->isActive());       // inactive -> activate, returns true
        CHECK(CuiMediatorFactory::deactivate("alpha") && !a->isActive());
        CHECK(!CuiMediatorFactory::deactivate("nothing"));
        CHECK(CuiMediatorFactory::activate("nothing") == nullptr);

        std::vector<std::string> names;
        CuiMediatorFactory::getMediatorNames(names);
        CHECK(names.size() == 2 && names[0] == "Alpha" && names[1] == "beta");      // case-insensitive order
        std::vector<CuiMediator *> live;
        CuiMediatorFactory::getMediators(live);
        CHECK(live.size() == 1 && live[0] == a);
        CuiMediatorFactory::get("beta");
        live.clear();
        CuiMediatorFactory::getMediators(live);
        CHECK_EQ(static_cast<int>(live.size()), 2);
        std::string canonical;
        CHECK(CuiMediatorFactory::findMediatorCanonicalName("AL", canonical) && canonical == "Alpha");
        CHECK(CuiMediatorFactory::findMediatorCanonicalName("b", canonical) && canonical == "beta");
        CHECK(!CuiMediatorFactory::findMediatorCanonicalName("c", canonical));

        // deactivateAll + attemptRelease
        CuiMediatorFactory::activate("alpha");
        CuiMediatorFactory::activate("beta");
        CuiMediatorFactory::deactivateAll();
        CHECK(!a->isActive() && !CuiMediatorFactory::get("beta", false)->isActive());
        FoundationDebug::resetWarningCount();
        CHECK(!CuiMediatorFactory::attemptRelease("unknown") && FoundationDebug::getWarningCount() == 1);
        CHECK(CuiMediatorFactory::attemptRelease("alpha"));
        CHECK_EQ(a->getRefCount(), 0);
        CHECK(CuiMediatorFactory::get("alpha", false) == nullptr);   // detached: the next get builds a new one

        // create(): a mediator on any page, not stored
        CuiMediator *standalone = CuiMediatorFactory::create("beta", *dynamic_cast<UIPage *>(top->GetChild("p1")));
        CHECK(standalone != nullptr && standalone->getRefCount() == 0 && CuiMediatorFactory::create("none", *top) == nullptr);

        std::string testResult;
        CHECK(!CuiMediatorFactory::test(testResult));                // every mediator activates, test() is false, then all are detached
        CHECK(CuiMediatorFactory::get("beta", false) == nullptr);

        CuiMediator::updateAll(0.0f);
        CuiMediatorFactory::remove();
        CHECK(!CuiMediatorFactory::isInstalled());
        CuiMediator::garbageCollect(true);
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), 0);
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    void testFactoryWorkspace()
    {
        std::printf("-- CuiMediatorFactory: workspace entry points\n");
        resetHooks();
        UIPage *top = loadPage("<Page Name='top' Size='200,100'><Page Name='ws' Size='300,300'><Page Name='tpl' Size='11,12'/></Page></Page>", nullptr);
        UIPage *wsPage = dynamic_cast<UIPage *>(top->GetChild("ws"));
        UIManager::gUIManager().SetRootPage(top);
        RecordingWorkspace ws(*wsPage);
        CuiMediatorHost::services().getGameWorkspace = [&ws]() -> CuiWorkspaceHost * { return &ws; };
        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("Dup", new CuiMediatorFactory::Constructor<CountedMediator>("tpl", true));
        // getInWorkspace without create: asks the workspace for an existing mediator of that type
        CHECK(CuiMediatorFactory::getInWorkspace("Dup", false) == nullptr && ws.joined() == "findByType");
        ws.events.clear();
        CuiMediator *m = CuiMediatorFactory::activateInWorkspace("Dup");
        CHECK(m != nullptr);
        CHECK_EQ(ws.joined(), "findByType");                          // not yet a member -> openNextFrame
        CHECK(m->isOpenNextFrame());
        CHECK(m->hasState(CuiMediator::MS_settingsAutoSize) && m->hasState(CuiMediator::MS_settingsAutoLoc));
        CHECK(m->getPage().GetSize() == UISize(11, 12));
        CHECK_EQ(static_cast<int>(wsPage->GetChildCount()), 1);       // the copy was added to the workspace page, then removed again (only the template remains)
        // the same name in the same frame returns the same mediator without asking the workspace again
        ws.events.clear();
        CHECK(CuiMediatorFactory::activateInWorkspace("Dup") == m && ws.events.empty());
        // get() of a duplicate-only name goes through the workspace
        ws.typeResult = m;
        ws.events.clear();
        CHECK(CuiMediatorFactory::get("Dup", false) == m);
        // deactivate(): duplicate only -> deactivateInWorkspace -> closeNextFrame
        m->openNextFrame();
        CHECK(CuiMediatorFactory::deactivate("Dup"));
        CHECK(m->isCloseNextFrame() && !m->isOpenNextFrame());
        // toggle: an inactive mediator is activated again (the activated-this-frame map is empty after updateAll)
        CuiMediator::updateAll(0.0f);                                // clearActivatedThisFrame
        ws.events.clear();
        CHECK(CuiMediatorFactory::toggleInWorkspace("Dup") == m);    // inactive -> activateInWorkspace -> openNextFrame again
        CHECK(m->isOpenNextFrame() && !m->isCloseNextFrame());
        m->deactivate();
        ws.typeResult = nullptr;
        CuiMediator::updateAll(0.0f);
        CuiMediatorFactory::remove();
        CuiMediator::garbageCollect(true);
        CuiMediatorHost::services().getGameWorkspace = nullptr;
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    struct StepLog
    {
        std::vector<std::string> steps;
    };

    void testManagerManager()
    {
        std::printf("-- CuiManagerManager\n");
        resetHooks();
        CuiManagerManager::clearHandlers();
        const std::vector<unsigned int> &inst = CuiManagerManager::steps(CuiManagerManager::Install);
        const std::vector<unsigned int> &rem = CuiManagerManager::steps(CuiManagerManager::Remove);
        const std::vector<unsigned int> &upd = CuiManagerManager::steps(CuiManagerManager::Update);
        CHECK_EQ(static_cast<int>(inst.size()), 41);
        CHECK_EQ(static_cast<int>(rem.size()), 42);                   // 36 + the garbage collection marker + 5
        CHECK_EQ(static_cast<int>(upd.size()), 11);
        CHECK(inst[3] == 0x883ba0 && inst[14] == 0x895780 && rem[34] == 0x883cd0 && rem[23] == 0x895960 && rem[36] == 0);

        // handlers are set by step id; unknown ids are refused
        StepLog log;
        CHECK(!CuiManagerManager::setHandler(CuiManagerManager::Install, 0x123456, [](const CuiManagerManager::StepArgs &) {}));
        CHECK(!CuiManagerManager::setHandler(CuiManagerManager::Remove, 0, [](const CuiManagerManager::StepArgs &) {}));
        UIPage *rootPage = makePage("mm");
        for (size_t i = 0; i < inst.size(); ++i)
        {
            const unsigned int addr = inst[i];
            CHECK(CuiManagerManager::setHandler(CuiManagerManager::Install, addr, [&log, addr, rootPage](const CuiManagerManager::StepArgs &a) {
                log.steps.push_back("i" + std::to_string(addr));
                if (addr == 0x9530f0)
                    log.steps.push_back(a.rootPage == rootPage ? "root" : "noroot");
            }));
        }
        CuiManagerManager::install(rootPage);
        CHECK_EQ(static_cast<int>(log.steps.size()), 42);
        CHECK(log.steps.front() == std::string("i") + std::to_string(0x8cc0c0));
        CHECK(log.steps.back() == std::string("i") + std::to_string(0xa0d800));      // the last step
        CHECK(log.steps[log.steps.size() - 2] == std::string("i") + std::to_string(0x9430b0));
        CHECK(log.steps[13] == "i" + std::to_string(0x9530f0) && log.steps[14] == "root");
        CHECK(!CuiMediatorFactory::isInstalled());                    // the default factory handler was replaced by the logging one

        // the default handlers are restored by clearHandlers and install / remove the factory and the message box registry
        CuiManagerManager::clearHandlers();
        CuiManagerManager::install(rootPage);
        CHECK(CuiMediatorFactory::isInstalled());
        CHECK(CuiMediatorHost::unimplementedReports().count("CuiManagerManager install step 0x8cc0c0") == 1);
        CHECK(CuiMediatorHost::unimplementedReports().count("CuiManagerManager install step 0x883ba0") == 0);
        // install registers the two skill system debug flags; the self test is only reached when testSkillSystem is set
        CHECK(DebugFlags::findFlag("ClientUserInterface", "testSkillSystem") != nullptr);
        CHECK(DebugFlags::findFlag("ClientUserInterface", "testSkillSystemVerbose") != nullptr);
        CHECK(CuiMediatorHost::unimplementedReports().count("CuiManagerManager install: skill system test") == 0);
        CuiMessageBox::install();

        // remove: the garbage collection loop between the two halves of the list
        g_destroyed = 0;
        UIPage *p1 = makePage("mm1");
        CountedMediator *held = new CountedMediator(*p1);
        CountedMediator *free1 = new CountedMediator(*makePage("mm2"));
        CuiMediator::updateAll(0.0f);
        held->fetch();                                                // cannot be collected
        FoundationDebug::resetWarningCount();
        CuiManagerManager::remove();
        CHECK(!CuiMediatorFactory::isInstalled());
        CHECK_EQ(g_destroyed, 1);                                     // free1 only
        CHECK_EQ(FoundationDebug::getWarningCount(), 2);              // "Possibly unable to garbage collect all mediators:" + the mediator list
        CHECK_EQ(CuiMediator::getRemainingMediatorCount(), 1);
        held->release();
        CuiMediator::garbageCollect(true);
        (void)free1;
        FoundationDebug::resetWarningCount();
        CuiManagerManager::remove();                                  // everything collected: no warning
        CHECK_EQ(FoundationDebug::getWarningCount(), 0);

        // update steps run in order and receive the frame time
        CuiManagerManager::clearHandlers();
        StepLog ulog;
        float seen = 0.0f;
        for (size_t i = 0; i < upd.size(); ++i)
        {
            const unsigned int addr = upd[i];
            CuiManagerManager::setHandler(CuiManagerManager::Update, addr, [&ulog, addr, &seen](const CuiManagerManager::StepArgs &a) {
                ulog.steps.push_back(std::to_string(addr));
                seen = a.elapsedTime;
            });
        }
        CuiManagerManager::update(0.25f);
        CHECK_EQ(static_cast<int>(ulog.steps.size()), 11);
        CHECK(ulog.steps.front() == std::to_string(0x8a8a00) && ulog.steps.back() == std::to_string(0x943300) && seen == 0.25f);
        CuiManagerManager::clearHandlers();
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    struct RecordingReceiver : public MessageDispatch::Receiver
    {
        std::vector<unsigned long> types;
        std::vector<bool> values;
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &m)
        {
            types.push_back(m.getType());
            values.push_back(m.isType(CuiLoadingManager::Messages::FullscreenBackButtonEnabled) ? static_cast<const MessageDispatch::Message<bool> &>(m).getValue() : false);
        }
    };

    void testLoadingManager()
    {
        std::printf("-- CuiLoadingManager\n");
        RecordingReceiver rx;
        rx.connectToEmitter(CuiLoadingManager::getEmitter(), CuiLoadingManager::Messages::FullscreenLoadingEnabled);
        rx.connectToEmitter(CuiLoadingManager::getEmitter(), CuiLoadingManager::Messages::FullscreenLoadingDisabled);
        rx.connectToEmitter(CuiLoadingManager::getEmitter(), CuiLoadingManager::Messages::FullscreenBackButtonEnabled);

        CHECK(!CuiLoadingManager::getFullscreenLoadingEnabled());
        CuiLoadingManager::setFullscreenLoadingPercent(33);
        CuiLoadingManager::setFullscreenLoadingString(Unicode::String(1, 'x'));
        CuiLoadingManager::setFirstLoadingScreenHasBeenShown(true);
        CHECK_EQ(CuiLoadingManager::getFullscreenLoadingPercent(), 33);
        CuiLoadingManager::setFullscreenLoadingEnabled(false);       // unchanged value: nothing happens
        CHECK_EQ(CuiLoadingManager::getFullscreenLoadingPercent(), 33);
        CHECK(rx.types.empty());

        CuiLoadingManager::setFullscreenLoadingEnabled(true);
        CHECK(CuiLoadingManager::getFullscreenLoadingEnabled());
        CHECK_EQ(CuiLoadingManager::getFullscreenLoadingPercent(), 0);          // reset on a change
        CHECK(CuiLoadingManager::getFullscreenLoadingString().empty());
        CHECK(!CuiLoadingManager::getFirstLoadingScreenHasBeenShown());
        CHECK(rx.types.size() == 1 && rx.types[0] == MessageDispatch::MessageBase::makeMessageTypeFromString(CuiLoadingManager::Messages::FullscreenLoadingEnabled));
        CuiLoadingManager::setFullscreenLoadingEnabled(false);
        CHECK(rx.types.size() == 2 && rx.types[1] == MessageDispatch::MessageBase::makeMessageTypeFromString(CuiLoadingManager::Messages::FullscreenLoadingDisabled));
        CuiLoadingManager::setFullscreenBackButtonEnabled(true);
        CuiLoadingManager::setFullscreenBackButtonEnabled(false);
        CHECK(rx.types.size() == 4 && rx.values[2] == true && rx.values[3] == false);

        CuiLoadingManager::setPlanetName("yavin4");
        CHECK(CuiLoadingManager::getPlanetName() == "yavin");
        CuiLoadingManager::setPlanetName("Yavin4");                   // the comparison is exact
        CHECK(CuiLoadingManager::getPlanetName() == "Yavin4");
        CuiLoadingManager::setPlanetName("naboo");
        CHECK(CuiLoadingManager::getPlanetName() == "naboo");
    }

    void testSound()
    {
        std::printf("-- CuiSoundManager / SoundCanvas\n");
        // strip a leading "sound\\" (6 characters), prefix "sound/" when missing, suffix ".snd" when missing
        CHECK_EQ(CuiLayer::SoundCanvas::buildPath("click"), std::string("sound/click.snd"));
        CHECK_EQ(CuiLayer::SoundCanvas::buildPath("click.snd"), std::string("sound/click.snd"));
        CHECK_EQ(CuiLayer::SoundCanvas::buildPath("sound/ui/click"), std::string("sound/ui/click.snd"));
        CHECK_EQ(CuiLayer::SoundCanvas::buildPath("sound\\click"), std::string("sound/click.snd"));
        CHECK_EQ(CuiLayer::SoundCanvas::buildPath("xsound\\click"), std::string("sound/\\click.snd"));   // strstr finds "sound\\" anywhere; the first 6 characters are skipped
        CHECK_EQ(CuiLayer::SoundCanvas::buildPath("a.snd.b"), std::string("sound/a.snd.b"));           // ".snd" anywhere counts
        CHECK_EQ(CuiLayer::SoundCanvas::buildPath(""), std::string("sound/.snd"));
        {
            // the cache is keyed by the BUILT path and filled once per path with SoundTemplateList::fetch, whose result is null while
            // audio is disabled (its first test, Audio::isEnabled) -- the null entry is kept, so "click", "sound\\click" and "click.snd" share one
            // entry; only non-null entries are released.  Audio is not installed here: enabled, the template list would be used uninstalled.
            const bool audioWasEnabled = Audio::isEnabled();
            Audio::setEnabled(false);
            CuiLayer::SoundCanvas canvas;
            CHECK_EQ(static_cast<int>(canvas.getCacheSize()), 0);
            canvas.Play("click");
            canvas.Play("sound\\click");
            canvas.Play("click.snd");
            CHECK_EQ(static_cast<int>(canvas.getCacheSize()), 1);
            canvas.Play("ui/other");
            CHECK_EQ(static_cast<int>(canvas.getCacheSize()), 2);
            Audio::setEnabled(audioWasEnabled);
        }

        // the table: datatables/player/sounds.iff, column 0 name, column 1 path (an existing name keeps its first path)
        LayeredProvider prov;
        IffSource::setProvider(&prov);
        std::string rows;
        iffw::cstr(rows, "click"); iffw::cstr(rows, "sound/ui/click.snd");
        iffw::cstr(rows, "negative"); iffw::cstr(rows, "sound/ui/neg.snd");
        iffw::cstr(rows, "click"); iffw::cstr(rows, "sound/ui/other.snd");
        std::string cols;
        iffw::le32(cols, 2); iffw::cstr(cols, "name"); iffw::cstr(cols, "path");
        std::string types;
        iffw::cstr(types, "s"); iffw::cstr(types, "s");
        std::string rowsChunk;
        iffw::le32(rowsChunk, 3);
        rowsChunk += rows;
        prov.files["datatables/player/sounds.iff"] =
            iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", rowsChunk)));
        DataTableManager::install(false);
        CuiSoundManager::remove();
        CHECK(!CuiSoundManager::isInstalled());
        CHECK_EQ(CuiSoundManager::findSoundPath("click"), std::string("sound/ui/click.snd"));     // lazy install
        CHECK(CuiSoundManager::isInstalled());
        CHECK(!DataTableManager::isOpen("datatables/player/sounds.iff"));                          // closed again after the copy
        CHECK(CuiSoundManager::findSoundPath("").empty() && CuiSoundManager::findSoundPath("nothing").empty());
        CHECK_EQ(CuiSoundManager::findSoundPath("negative"), std::string("sound/ui/neg.snd"));
        FoundationDebug::resetWarningCount();
        CuiSoundManager::play("unknown");                             // WARNING "No path exists"
        CuiSoundManager::restart("unknown");
        CHECK_EQ(FoundationDebug::getWarningCount(), 2);
        DataTableManager::remove();
        IffSource::setProvider(nullptr);
    }

    void testMessageBoxRegistry()
    {
        std::printf("-- CuiMessageBox registry\n");
        resetHooks();
        struct Box : public CuiMessageBox
        {
            explicit Box(bool modal) : CuiMessageBox(modal, nullptr) {}
            virtual ~Box() { ++g_destroyed; }
        };
        CuiMessageBox::install();
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), 0);
        const int p0 = CuiMediator::getCountPointerInputActive(), k0 = CuiMediator::getCountKeyboardInputActive();
        g_destroyed = 0;
        Box *a = new Box(true);
        Box *b = new Box(true);
        CuiMessageBox::registerBox(a);
        CuiMessageBox::registerBox(b);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), 2);
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), p0 + 2);   // the constructor claims pointer and keyboard
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), k0 + 2);

        // update(): boxes that asked to be killed are deleted and removed from the list
        a->killMe();
        CuiMessageBox::update();
        CHECK_EQ(g_destroyed, 1);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), 1);
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), p0 + 1);   // the destructor releases the claims
        CuiMessageBox::update();                                       // nothing changed
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), 1);

        // ensureFocus focuses the top box's inner page, its close button and every default button
        UIPage *page = loadPage("<Page Name='top'><Page Name='box'><Page Name='inner'><Button Name='x'/></Page><Button Name='close'/><Button Name='b1'/><Button Name='b2'/></Page></Page>", "box");
        UIWidget *inner = dynamic_cast<UIWidget *>(page->GetChild("inner"));
        UIWidget *closeBtn = dynamic_cast<UIWidget *>(page->GetChild("close"));
        UIWidget *b1 = dynamic_cast<UIWidget *>(page->GetChild("b1"));
        UIWidget *b2 = dynamic_cast<UIWidget *>(page->GetChild("b2"));
        closeBtn->SetSelectable(true); b1->SetSelectable(true); b2->SetSelectable(true);   // a UIButton can take focus only when it is selectable
        b->setWidgets(page, inner, closeBtn);
        b->addButtonWidget(b1);
        b->addButtonWidget(b2);
        CuiMessageBox::setDefaultButtonTest([](const UIWidget &w) { return w.GetName() == "b2"; });
        CuiMessageBox::ensureFocus();
        CHECK(page->GetWidgetWithKeyboardFocus() == b2);              // the last SetFocus wins: inner, close, then the default button
        CuiMessageBox::setDefaultButtonTest(nullptr);

        b->killMe();
        CuiMessageBox::remove();                                       // deletes every box left
        CHECK_EQ(g_destroyed, 2);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), 0);
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), p0);
        CHECK_EQ(CuiMediator::getCountKeyboardInputActive(), k0);
        CHECK(CuiMessageBox::createInfoBox(UIUnicode::narrowToWide("x")) == nullptr);   // no registry after remove -> no box (with a registry but no /MsgBox page the box is not built either)
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testIoWin()
    {
        std::printf("-- CuiIoWin state + CuiManager input claims\n");
        resetHooks();
        CuiIoWin::Services &s = CuiIoWin::services();
        UISize target(800, 600);
        UISize rootSize(640, 480);
        UIPoint mouse(0, 0), cursor(0, 0);
        bool space = false, fixed = false, modeless = true, gameScene = true;
        std::vector<std::string> events;
        s.getRenderTargetSize = [&]() { return target; };
        s.getUiRootSize = [&]() { return rootSize; };
        s.getUiMouseLocation = [&]() { return mouse; };
        s.uiReleaseMouseLock = [&](const UIPoint &) { events.push_back("release"); };
        s.uiClearMouseCapture = [&]() { events.push_back("clear"); };
        s.mouseCursorSetPosition = [&](int x, int y) { cursor = UIPoint(x, y); events.push_back("warp"); };
        s.mouseCursorGetPosition = [&]() { return cursor; };
        s.uiSendMouseMove = [&](int, int) { events.push_back("move"); };
        s.isGameSceneActive = [&]() { return gameScene; };
        s.isHudSceneTypeSpace = [&]() { return space; };
        s.getUseModelessInterface = [&]() { return modeless; };
        s.getMouseModeDefault = []() { return false; };
        s.isScreenCenterFixed = [&]() { return fixed; };

        // the configured size equals the initial 101: the size is zeroed before setDeadZoneSize runs, so it is not skipped as unchanged and the
        // odd 101 is rounded up to 102
        CuiIoWin::setConfiguredDeadZone(101);
        CuiIoWin *w = new CuiIoWin;
        CHECK_EQ(CuiIoWin::getDeadZoneSize(), 102);
        // ground: the dead zone is centred on the render target centre
        CHECK(w->getDeadZone() == UIRect(400 - 51, 300 - 51, 400 + 51, 300 + 51));
        CHECK_EQ(CuiIoWin::getDeadZoneSizeUsable(), 102);
        space = true;
        w->resetDeadZone();                                           // space: max(size, the static minimum 101)
        CHECK_EQ(CuiIoWin::getDeadZoneSizeUsable(), 102);
        CuiIoWin::setDeadZoneSize(40);                                // in space: max(40, 101)
        CHECK_EQ(CuiIoWin::getDeadZoneSizeUsable(), 101);
        w->resetDeadZone();
        CHECK_EQ(CuiIoWin::getDeadZoneSizeUsable(), 101);
        CHECK(w->getDeadZone() == UIRect(400 - 50, 300 - 50, 400 - 50 + 101, 300 - 50 + 101));   // left = centre - size / 2, right = left + size
        space = false;
        CuiIoWin::setDeadZoneSize(40);
        CHECK_EQ(CuiIoWin::getDeadZoneSize(), 40);
        CuiIoWin::setDeadZoneSize(41);
        CHECK_EQ(CuiIoWin::getDeadZoneSize(), 42);
        CHECK(CuiIoWin::getDeadZoneFlashTime() == 2.0f);

        // screen centre
        UIPoint c;
        w->getScreenCenter(c);
        CHECK(c == UIPoint(400, 300));
        fixed = true;                                                 // pointer inactive + the scene wants the stored centre (initially the target centre)
        w->setScreenCenter(UIPoint(100, 90), false);
        w->getScreenCenter(c);
        CHECK(c == UIPoint(100, 90));
        fixed = false;
        w->getScreenCenter(c);
        CHECK(c == UIPoint(400, 300));
        UIPoint off;
        w->getScreenCenterOffset(off);
        CHECK(off == UIPoint(0, 0));
        space = true;                                                 // space always uses the stored centre
        w->getScreenCenter(c);
        CHECK(c == UIPoint(100, 90));
        w->getScreenCenterOffset(off);
        CHECK(off == UIPoint(100 - 400, 90 - 300));
        events.clear();
        cursor = UIPoint(130, 95);
        w->setScreenCenter(UIPoint(200, 150), true);                  // space + pointer inactive: the cursor keeps its offset from the old centre
        CHECK(cursor == UIPoint(200 + 30, 150 + 5));
        space = false;
        w->resetScreenCenter();
        w->getScreenCenterDefault(c);
        CHECK(c == UIPoint(400, 300));

        // claims
        CHECK(!w->getPointerInputActive() && !w->getKeyboardInputActive() && !w->getInputToggleActive());
        RecordingReceiver rx;
        rx.connectToEmitter(w->getEmitter(), CuiIoWin::Messages::KEYBOARD_INPUT_TOGGLED);
        rx.connectToEmitter(w->getEmitter(), CuiIoWin::Messages::POINTER_INPUT_TOGGLED);
        w->setKeyboardInputActive(true);
        w->setKeyboardInputActive(true);                              // unchanged: no second message
        w->setKeyboardInputActive(false);
        CHECK_EQ(static_cast<int>(rx.types.size()), 2);
        events.clear();
        w->setPointerInputActive(true);
        CHECK(w->getPointerInputActive());
        CHECK_EQ(static_cast<int>(rx.types.size()), 3);
        CHECK(events.size() == 2 && events[0] == "release" && events[1] == "clear");        // no warp when turning on
        // turning off while the cursor is outside the dead zone clamps it into the zone
        mouse = UIPoint(10, 10);
        events.clear();
        w->setPointerInputActive(false);
        CHECK(!w->getPointerInputActive());
        CHECK(cursor == UIPoint(w->getDeadZone().left, w->getDeadZone().top));
        // requestPointer / requestKeyboard counts
        CHECK(!w->getPointerToggledOn());
        w->requestPointer(true);
        w->requestPointer(true);
        CHECK(w->getPointerToggledOn() && w->getPointerToggledCount() == 2);
        w->requestPointer(false);
        CHECK(w->getPointerToggledOn());
        w->requestPointer(false);
        CHECK(!w->getPointerToggledOn() && w->getPointerToggledCount() == 0);
        w->requestKeyboard(true);
        CHECK(w->getKeyboardInputActive() && w->getKeyboardRequestCount() == 1);
        w->requestKeyboard(true);
        w->requestKeyboard(false);
        CHECK(w->getKeyboardInputActive());
        w->requestKeyboard(false);
        CHECK(!w->getKeyboardInputActive());

        // key classification
        CHECK(CuiIoWin::isChatFodder(2) && CuiIoWin::isChatFodder(0x3a) && !CuiIoWin::isChatFodder(1) && !CuiIoWin::isChatFodder(0x3b) && !CuiIoWin::isChatFodder(0xf)
              && !CuiIoWin::isChatFodder(0x29) && !CuiIoWin::isChatFodder(0x2a) && !CuiIoWin::isChatFodder(0x36) && !CuiIoWin::isChatFodder(0x1d)
              && !CuiIoWin::isChatFodder(0x9d) && !CuiIoWin::isChatFodder(0x38) && !CuiIoWin::isChatFodder(0xb8));

        // mouse look state keeps the previous one and shows the cursor only when disabled
        CuiIoWin::setMouseLookState(CuiIoWin::MouseLookState_Camera);
        CHECK(!UIManager::gUIManager().GetDrawCursor());
        CuiIoWin::setMouseLookState(CuiIoWin::MouseLookState_Disabled);
        CHECK(UIManager::gUIManager().GetDrawCursor() && CuiIoWin::getLastMouseLookState() == CuiIoWin::MouseLookState_Camera);

        // mediator claims reach the IoWin through CuiManager::InputManager once the IoWin is the manager's: unit-tested through the update functions
        rx.types.clear();
        delete w;
        CuiIoWin::services() = CuiIoWin::Services();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        testBasicLifecycle();
        testStatesAndFlags();
        testInputClaims();
        testCodeData();
        testPopupHelp();
        testNextFrameAndGarbage();
        testWorkspacePaths();
        testAssociatedObject();
        testCodeDataErrors();
        testFactory();
        testFactoryWorkspace();
        testManagerManager();
        testLoadingManager();
        testSound();
        testMessageBoxRegistry();
        testIoWin();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("cui_core_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
