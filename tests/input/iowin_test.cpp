// iowin_test.cpp -- IoWin / IoWinManager behaviour.
#include "TestSupport.h"

#include "ConfigFile.h"
#include "ExitChain.h"
#include "IoWin.h"
#include "IoWinManager.h"
#include "IoWinOsHooks.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "SetupSharedIoWin.h"

#include <cstdint>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> g_log;
    int g_destroyed = 0;

    const char *typeName(IoEventType t)
    {
        static const char *names[] = {"Open", "Close", "Kill", "Prepare", "Update", "Reset", "Char", "KeyDown", "KeyUp", "JoyMove", "JoyDown", "JoyUp", "Pov",
                                      "Slider", "MouseMove", "MouseDown", "MouseUp", "Cursor", "ImeC", "ImeCh", "ImeCl", "ImeE", "Count"};
        return names[t];
    }

    struct TestWin : IoWin
    {
        std::string name;
        IoResult resultFor[IOET_Count];
        explicit TestWin(const char *n, IoResult dflt = IOR_Pass) : IoWin(n), name(n)
        {
            for (int i = 0; i < IOET_Count; ++i) resultFor[i] = dflt;
        }
        ~TestWin() { ++g_destroyed; g_log.push_back("~" + name); }
        IoResult processEvent(IoEvent *e) override
        {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%s:%s(%d,%d)", name.c_str(), typeName(e->type), e->arg1, e->arg2);
            g_log.push_back(buf);
            return resultFor[e->type];
        }
        void draw() const override
        {
            g_log.push_back("draw " + name);
            IoWin::draw();
        }
    };

    std::vector<std::string> g_inactivity;
    bool inactivityCb(bool inactive) { g_inactivity.push_back(inactive ? "inactive" : "active"); return true; }
    bool imeEatsKey65(int key) { return key == 65; }

    void freshInstall()
    {
        g_log.clear();
        g_destroyed = 0;
        IoWinManager::install();
    }
    void shutdown()
    {
        IoWinManager::remove();
        g_log.clear();
    }

    bool logIs(const std::vector<std::string> &expect)
    {
        return g_log == expect;
    }
}

static void testInstallRemove()
{
    CHECK(IoWinOsHooks::getQueueCharacterHookFunction() == nullptr);
    freshInstall();
    CHECK(IoWinManager::installed);
    CHECK(IoWinManager::eventBlockManager != nullptr);
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
    CHECK_EQ(IoWinManager::eventBlockManager->getElementSize(), 0x14);
#endif
    CHECK(IoWinOsHooks::getQueueCharacterHookFunction() != nullptr);
    CHECK(IoWinOsHooks::getSetSystemMouseCursorPositionHookFunction() != nullptr);
    // the Os hooks feed the event queue: character hook -> IOET_Character, cursor hook -> IOET_SetSystemMouseCursorPosition
    TestWin w("w");
    w.open();
    g_log.clear();
    IoWinOsHooks::getQueueCharacterHookFunction()(0, 'x');
    IoWinOsHooks::getSetSystemMouseCursorPositionHookFunction()(10, 20);
    IoWinManager::processEvents(0.0f);
    CHECK(logIs({"w:Prepare(0,0)", "w:Char(0,120)", "w:Cursor(10,20)", "w:Update(0,0)"}));
    w.close();
    shutdown();
    CHECK(!IoWinManager::installed);
    CHECK(IoWinOsHooks::getQueueCharacterHookFunction() == nullptr);
    CHECK(IoWinOsHooks::getSetSystemMouseCursorPositionHookFunction() == nullptr);
}

static void testOpenCloseOrder()
{
    freshInstall();
    TestWin a("a"), b("b");
    a.open();
    b.open();
    CHECK(IoWinManager::top == &b);
    CHECK(logIs({"a:Open(0,0)", "b:Open(0,0)"}));
    CHECK(a.getNext() == nullptr);
    CHECK(b.getNext() == &a);
    g_log.clear();
    IoWinManager::draw();
    CHECK(logIs({"draw b", "draw a"}));     // draw chains down the stack
    g_log.clear();
    a.close();                               // not the top: unlinked from the middle
    CHECK(IoWinManager::top == &b);
    CHECK(b.getNext() == nullptr);
    CHECK(logIs({"a:Close(0,0)"}));
    g_log.clear();
    b.close();
    CHECK(!IoWinManager::haveWindow());
    g_log.clear();
    shutdown();
}

static void testEventOrderAndPassBlock()
{
    freshInstall();
    TestWin low("low"), high("high");
    low.open();
    high.open();
    g_log.clear();
    IoWinManager::queueKeyDown(0, 30);
    IoWinManager::queueKeyUp(0, 30);
    IoWinManager::queueMouseButtonDown(0, 1);
    IoWinManager::processEvents(0.25f);
    // Prepare is put in front of the queued events, Update (enqueued by processEvents first) comes after them
    CHECK(logIs({"high:Prepare(0,0)", "low:Prepare(0,0)", "high:KeyDown(0,30)", "low:KeyDown(0,30)", "high:KeyUp(0,30)", "low:KeyUp(0,30)",
                 "high:MouseDown(0,1)", "low:MouseDown(0,1)", "high:Update(0,0)", "low:Update(0,0)"}));
    CHECK_EQ(IoWinManager::eventBlockManager->getAllocatedCount(), 0);

    g_log.clear();
    high.resultFor[IOET_KeyDown] = IOR_Block;
    IoWinManager::queueKeyDown(0, 31);
    IoWinManager::queueKeyUp(0, 31);
    IoWinManager::processEvents(0.0f);
    CHECK(logIs({"high:Prepare(0,0)", "low:Prepare(0,0)", "high:KeyDown(0,31)", "high:KeyUp(0,31)", "low:KeyUp(0,31)", "high:Update(0,0)", "low:Update(0,0)"}));
    low.close();
    high.close();
    shutdown();
}

static void testKillMe()
{
    freshInstall();
    TestWin *low = new TestWin("low");
    TestWin *mid = new TestWin("mid");
    TestWin *high = new TestWin("high");
    low->open();
    mid->open();
    high->open();
    g_log.clear();
    mid->resultFor[IOET_KeyDown] = IOR_PassKillMe;
    IoWinManager::queueKeyDown(0, 5);
    IoWinManager::processEvents(0.0f);
    // mid answers KillMe: it gets WindowClose then is deleted, and the event still passes to low
    CHECK(logIs({"high:Prepare(0,0)", "mid:Prepare(0,0)", "low:Prepare(0,0)", "high:KeyDown(0,5)", "mid:KeyDown(0,5)", "mid:Close(0,0)", "~mid", "low:KeyDown(0,5)",
                 "high:Update(0,0)", "low:Update(0,0)"}));
    CHECK(high->getNext() == low);
    // shutdown sends Kill to every window, top first; a window that answers KillMe is deleted by remove
    g_log.clear();
    low->resultFor[IOET_WindowKill] = IOR_PassKillMe;
    high->resultFor[IOET_WindowKill] = IOR_Pass;
    IoWinManager::remove();
    CHECK(logIs({"high:Kill(0,0)", "high:Close(0,0)", "low:Kill(0,0)", "low:Close(0,0)", "~low"}));
    CHECK(!IoWinManager::haveWindow());
    delete high;
    g_log.clear();
}

static void testOpenKillMeDeletesNextWindow()
{
    // retail quirk: a window answering WindowOpen with *KillMe is closed, then the window UNDER it is deleted -- and `top`
    // keeps pointing at the freed window (use after free in the original; it is only compared here, never dereferenced)
    freshInstall();
    TestWin *under = new TestWin("under");
    TestWin *doomed = new TestWin("doomed");
    under->open();
    doomed->resultFor[IOET_WindowOpen] = IOR_BlockKillMe;
    g_log.clear();
    const uintptr_t underAddress = reinterpret_cast<uintptr_t>(under);
    doomed->open();
    CHECK(logIs({"doomed:Open(0,0)", "doomed:Close(0,0)", "~under"}));
    CHECK_EQ(reinterpret_cast<uintptr_t>(IoWinManager::top), underAddress);
    IoWinManager::top = nullptr;      // do not let remove() walk the freed window
    delete doomed;
    g_log.clear();
    shutdown();
}

static void testDiscardInput()
{
    freshInstall();
    TestWin w("w");
    w.open();
    g_log.clear();
    IoWinManager::queueKeyDown(0, 1);
    IoWinManager::queueCharacter(0, 'a');
    IoWinManager::queueSetSystemMouseCursorPosition(3, 4);
    IoWinManager::queueInputReset();
    IoWinManager::queueIMEComposition();
    IoWinManager::queueJoystickSlider(0, 0, 1.0f);
    IoWinManager::discardUserInputUntilNextProcessEvents();
    IoWinManager::processEvents(0.0f);
    // only events that are not user input survive: Prepare, Cursor, InputReset, Update
    CHECK(logIs({"w:Prepare(0,0)", "w:Cursor(3,4)", "w:Reset(0,0)", "w:Update(0,0)"}));
    CHECK(!IoWinManager::discardInput);
    g_log.clear();
    IoWinManager::queueKeyDown(0, 2);
    IoWinManager::processEvents(0.0f);
    CHECK(logIs({"w:Prepare(0,0)", "w:KeyDown(0,2)", "w:Update(0,0)"}));
    w.close();
    shutdown();
}

static void testCaptured()
{
    freshInstall();
    TestWin cap("cap", IOR_Block), w("w");
    w.open();
    IoWinManager::captured = &cap;
    g_log.clear();
    IoWinManager::queueKeyDown(0, 9);
    IoWinManager::processEvents(0.0f);
    // the captured window sees every event first and its Block result does not stop the stack
    CHECK(logIs({"cap:Prepare(0,0)", "w:Prepare(0,0)", "cap:KeyDown(0,9)", "w:KeyDown(0,9)", "cap:Update(0,0)", "w:Update(0,0)"}));
    IoWinManager::captured = nullptr;
    w.close();
    shutdown();
}

static void testImeConsumesKeyDown()
{
    freshInstall();
    TestWin w("w");
    w.open();
    g_log.clear();
    IoWinManager::registerIMEFunction(imeEatsKey65);
    IoWinManager::queueKeyDown(0, 64);
    IoWinManager::queueKeyDown(0, 65);   // consumed by the IME function
    IoWinManager::queueKeyDown(0, 66);   // never delivered: the retail code returns from processEvents at once
    IoWinManager::discardUserInputUntilNextProcessEvents();
    IoWinManager::discardInput = false;
    IoWinManager::processEvents(0.0f);
    CHECK(logIs({"w:Prepare(0,0)", "w:KeyDown(0,64)"}));
    CHECK(IoWinManager::firstEvent == nullptr);
    IoWinManager::registerIMEFunction(nullptr);
    w.close();
    shutdown();
}

static void testJoystickDiscard()
{
    freshInstall();
    TestWin w("w");
    w.open();
    CHECK(!IoWinManager::isDiscardIdenticalJoystickMotionEvents());
    IoWinManager::queueJoystickTranslateX(0, 0.5f);
    IoWinManager::queueJoystickTranslateX(0, 0.5f);
    IoWinManager::processEvents(0.0f);     // flag off: both delivered
    int moves = 0;
    for (size_t i = 0; i < g_log.size(); ++i) if (g_log[i].find("JoyMove") != std::string::npos) ++moves;
    CHECK_EQ(moves, 2);

    g_log.clear();
    IoWinManager::setDiscardIdenticalJoystickMotionEvents(true);
    CHECK(IoWinManager::isDiscardIdenticalJoystickMotionEvents());
    IoWinManager::queueJoystickTranslateX(0, 0.59375f);   // |diff to 0.5| = 0.09375 < 0.1 -> dropped
    IoWinManager::queueJoystickTranslateX(0, 0.625f);     // 0.125 away from 0.5 -> kept (and becomes the new reference)
    IoWinManager::queueJoystickTranslateX(0, 0.6875f);    // 0.0625 from 0.625 -> dropped
    IoWinManager::queueJoystickTranslateY(0, 0.6875f);    // other axis: reference is 0 -> kept
    IoWinManager::queueJoystickSlider(0, 3, 0.05f);       // |0.05 - 0| < 0.1 -> dropped
    IoWinManager::queueJoystickSlider(0, 3, 0.2f);        // kept
    IoWinManager::queueJoystickTranslateX(3, 0.0f);       // joystick index out of range: never filtered
    IoWinManager::queueJoystickTranslateX(3, 0.0f);
    IoWinManager::processEvents(0.0f);
    CHECK(logIs({"w:Prepare(0,0)", "w:JoyMove(0,0)", "w:JoyMove(0,1)", "w:Slider(0,3)", "w:JoyMove(3,0)", "w:JoyMove(3,0)", "w:Update(0,0)"}));
    IoWinManager::setDiscardIdenticalJoystickMotionEvents(false);
    w.close();
    shutdown();
}

static void testInactivity()
{
    freshInstall();
    g_inactivity.clear();
    CHECK(IoWinManager::isInactive());   // statically initialised to true
    IoWinManager::registerInactivityCallback(inactivityCb, 10.0f);
    TestWin w("w");
    w.open();
    IoWinManager::processEvents(1.0f);   // no activity yet, still inactive
    CHECK(g_inactivity.empty());
    IoWinManager::queueMouseTranslateX(0, 1.0f);
    IoWinManager::processEvents(0.0f);   // mouse move is activity
    CHECK(!IoWinManager::isInactive());
    CHECK_EQ(g_inactivity.size(), static_cast<size_t>(1));
    CHECK_STR(g_inactivity[0], "active");
    IoWinManager::processEvents(9.0f);   // 9 < 10
    CHECK(!IoWinManager::isInactive());
    IoWinManager::queueCharacter(0, 'a');
    IoWinManager::processEvents(0.5f);   // Character is not activity: the timer keeps running (9.5)
    CHECK(!IoWinManager::isInactive());
    IoWinManager::processEvents(0.5f);   // reaches 10.0
    CHECK(IoWinManager::isInactive());
    CHECK_EQ(g_inactivity.size(), static_cast<size_t>(2));
    CHECK_STR(g_inactivity[1], "inactive");
    IoWinManager::queueJoystickSlider(0, 0, 1.0f);   // slider: not activity
    IoWinManager::processEvents(0.0f);
    CHECK(IoWinManager::isInactive());
    w.close();
    shutdown();    // remove() unregisters the callback
    g_inactivity.clear();
}

static void testSetup()
{
    g_log.clear();
    ConfigFile cfg;
    cfg.loadString("[SharedIoWin]\nsample=true\n", ".");
    ConfigSharedIoWin::install(cfg);
    CHECK(ConfigSharedIoWin::getSample());
    ConfigFile empty;
    SetupSharedIoWin::install(empty);
    CHECK(IoWinManager::installed);
    CHECK(!ConfigSharedIoWin::getSample());
    IoWinManager::remove();
}

static void testIoWinBase()
{
    IoWin plain("plain");
    CHECK_STR(plain.getDebugName(), "plain");
    IoEvent *e = nullptr;
    CHECK_EQ(plain.processEvent(e), IOR_Pass);   // the base class returns IOR_Pass without touching the event
    CHECK(IoWinManager::isPass(IOR_Pass) && !IoWinManager::isBlock(IOR_Pass) && !IoWinManager::isKill(IOR_Pass));
    CHECK(!IoWinManager::isPass(IOR_Block) && IoWinManager::isBlock(IOR_BlockKillMe) && IoWinManager::isKill(IOR_BlockKillMe));
    CHECK(IoWinManager::isPass(IOR_PassKillMe) && IoWinManager::isKill(IOR_PassKillMe));
    IoWin nameless(nullptr);
    CHECK(nameless.getDebugName() == nullptr);
}

#define RUN(f) do { std::puts("-- " #f); f(); } while (0)

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    MemoryBlockManager::install(false);
    RUN(testIoWinBase);
    RUN(testInactivity);   // first: relies on the statically initialised 'inactive' state
    RUN(testInstallRemove);
    RUN(testOpenCloseOrder);
    RUN(testEventOrderAndPassBlock);
    RUN(testKillMe);
    RUN(testOpenKillMeDeletesNextWindow);
    RUN(testDiscardInput);
    RUN(testCaptured);
    RUN(testImeConsumesKeyDown);
    RUN(testJoystickDiscard);
    RUN(testSetup);
    return TestSupport::finish("iowin_test");
}
