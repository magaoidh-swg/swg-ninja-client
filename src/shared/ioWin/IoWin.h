// IoWin.h -- base class of every input/output window (the IoWinManager stack element).
#ifndef SWG_SHARED_IOWIN_IOWIN_H
#define SWG_SHARED_IOWIN_IOWIN_H

#include "IoEvent.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class IoWin
{
    friend class IoWinManager;
private:
    IoWin();
    IoWin(const IoWin &);
    IoWin &operator=(const IoWin &);

    char  *ioDebugName;   // +4
    IoWin *ioNext;        // +8

public:
    explicit IoWin(const char *debugName);
    virtual ~IoWin();
    virtual IoResult processEvent(IoEvent *event);         // returns IOR_Pass
    virtual void     draw() const;                         // forwards to the next window down the stack

    void open();
    void close();

    const char *getDebugName() const { return ioDebugName; }
    const IoWin *getNext() const { return ioNext; }
};

SWG_ORIGINAL_LAYOUT(sizeof(IoWin) == 0x0c, "IoWin is 0x0c bytes (vptr, name, next)");

#endif
