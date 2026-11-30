// cui_runtime_unit_test -- MouseCursor (acceleration). Hand-derived expectations:
// acceleration speed 2 with thresholds 6 / 10: |v| > 10 -> x4, |v| > 6 -> x2, else unchanged; positions clamp to 0 .. size-1.
#include "TestHarness.h"
#include "IoEvent.h"
#include "MouseCursor.h"

#include <cstring>

namespace
{
    IoEvent makeEvent(IoEventType type, int a1, int a2, float a3)
    {
        IoEvent e;
        std::memset(&e, 0, sizeof(e));
        e.type = type;
        e.arg1 = a1;
        e.arg2 = a2;
        e.arg3 = a3;
        return e;
    }
}

int main()
{
    MouseCursor::setFrameBufferSizeSource([](int &w, int &h) { w = 800; h = 600; });
    int sinkX = -1, sinkY = -1;
    MouseCursor::setSystemCursorSink([&](int x, int y) { sinkX = x; sinkY = y; });

    MouseCursor::setAcceleration(2, 6, 10);
    CHECK_EQ(MouseCursor::accelerate(5), 5);
    CHECK_EQ(MouseCursor::accelerate(7), 14);
    CHECK_EQ(MouseCursor::accelerate(11), 44);
    CHECK_EQ(MouseCursor::accelerate(-11), -44);
    MouseCursor::setAcceleration(1, 6, 10);
    CHECK_EQ(MouseCursor::accelerate(11), 22);
    MouseCursor::setAcceleration(0, 6, 10);
    CHECK_EQ(MouseCursor::accelerate(11), 11);
    MouseCursor::setAcceleration(9, 6, 10);            // the speed clamps to 2
    CHECK_EQ(MouseCursor::accelerate(11), 44);
    MouseCursor::setAcceleration(0x101, 6, 10);        // the original masks with `and eax, 0FFh`: only the low byte counts (1)
    CHECK_EQ(MouseCursor::accelerate(11), 22);
    MouseCursor::setAcceleration(-1, 6, 10);           // low byte 0xff, clamped to 2 (a negative acceleration is never 0)
    CHECK_EQ(MouseCursor::accelerate(11), 44);

    {
        MouseCursor sys(0, MouseCursor::S_system);
        IoEvent e = makeEvent(IOET_SetSystemMouseCursorPosition, 1000, -5, 0.0f);
        sys.processEvent(&e);
        CHECK_EQ(sys.getX(), 799);
        CHECK_EQ(sys.getY(), 0);
        sys.gotoXY(10, 20);
        CHECK_EQ(sys.getX(), 10);
        CHECK_EQ(sys.getY(), 20);
        CHECK_EQ(sinkX, 10);
        CHECK_EQ(sinkY, 20);
        sys.center();
        CHECK_EQ(sys.getX(), 400);
        CHECK_EQ(sys.getY(), 300);
        IoEvent move = makeEvent(IOET_MouseMove, 0, IOMT_TranslateX, 3.0f);
        sys.processEvent(&move);                        // the system style ignores relative movement
        CHECK_EQ(sys.getX(), 400);
    }
    MouseCursor::setAcceleration(0, 6, 10);
    {
        MouseCursor abs(1, MouseCursor::S_absolute);
        CHECK_EQ(abs.getX(), 400);                      // the constructor centers an absolute cursor
        IoEvent dx = makeEvent(IOET_MouseMove, 1, IOMT_TranslateX, 500.0f);
        abs.processEvent(&dx);
        CHECK_EQ(abs.getX(), 799);
        IoEvent other = makeEvent(IOET_MouseMove, 2, IOMT_TranslateY, 50.0f);   // another mouse
        abs.processEvent(&other);
        CHECK_EQ(abs.getY(), 300);
        IoEvent dy = makeEvent(IOET_MouseMove, 1, IOMT_TranslateY, -1000.0f);
        abs.processEvent(&dy);
        CHECK_EQ(abs.getY(), 0);
    }
    {
        MouseCursor rel(0, MouseCursor::S_relative);
        IoEvent dx = makeEvent(IOET_MouseMove, 0, IOMT_TranslateX, 4.0f);
        rel.processEvent(&dx);
        rel.processEvent(&dx);
        CHECK_EQ(rel.getX(), 8);
        IoEvent prepare = makeEvent(IOET_Prepare, 0, 0, 0.0f);
        rel.processEvent(&prepare);                     // relative cursors reset every frame
        CHECK_EQ(rel.getX(), 0);
    }
    std::printf("cui_runtime_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
