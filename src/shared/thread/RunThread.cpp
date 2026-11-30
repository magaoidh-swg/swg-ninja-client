// RunThread.cpp -- see RunThread.h.
#include "RunThread.h"

// new FuncPtrThreadZero(function) (0x18 bytes: Thread + function at +0x14), then TypedThreadHandle(T *): ref + start.
FuncPtrThreadZeroHandle runThread(FuncPtrThreadZero::Function function)
{
    return FuncPtrThreadZeroHandle(new FuncPtrThreadZero(function));
}

FuncPtrThreadZeroHandle runNamedThread(const std::string &name, FuncPtrThreadZero::Function function)
{
    return FuncPtrThreadZeroHandle(new FuncPtrThreadZero(name, function));
}
