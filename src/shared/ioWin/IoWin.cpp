// IoWin.cpp -- see IoWin.h.
#include "IoWin.h"
#include "IoWinManager.h"

#include <cstring>

// duplicates the debug name (operator new + byte copy); a null name stays null.
IoWin::IoWin(const char *debugName)
: ioDebugName(nullptr), ioNext(nullptr)
{
    if (debugName)
    {
        const size_t length = std::strlen(debugName) + 1;
        ioDebugName = new char[length];
        std::memcpy(ioDebugName, debugName, length);
    }
}

// frees the name and clears ioNext
IoWin::~IoWin()
{
    delete[] ioDebugName;
    ioDebugName = nullptr;
    ioNext = nullptr;
}

// mov eax,1; ret 4
IoResult IoWin::processEvent(IoEvent *)
{
    return IOR_Pass;
}

// if (ioNext) ioNext->draw
void IoWin::draw() const
{
    if (ioNext)
        ioNext->draw();
}

void IoWin::open()
{
    IoWinManager::open(this);
}

void IoWin::close()
{
    IoWinManager::close(this);
}
