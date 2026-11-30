// SetupSharedThread.cpp -- see SetupSharedThread.h.
#include "SetupSharedThread.h"

#include "PerThreadData.h"
#include "Thread.h"

void SetupSharedThread::install()
{
    PerThreadData::install();
    Thread::install();
}

void SetupSharedThread::remove()
{
    PerThreadData::remove();
}
