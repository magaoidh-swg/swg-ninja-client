// DbgHelpLock.h -- the one process-wide lock around dbghelp.dll.
#ifndef SWG_SHARED_DEBUG_DBGHELPLOCK_H
#define SWG_SHARED_DEBUG_DBGHELPLOCK_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace DbgHelpLock
{
    inline CRITICAL_SECTION &section()
    {
        struct Holder
        {
            CRITICAL_SECTION cs;
            Holder() { InitializeCriticalSection(&cs); }
        };
        static Holder holder;   // never destroyed before the process ends (a crash report may run during the exit)
        return holder.cs;
    }

    inline volatile LONG &closedFlag()
    {
        static volatile LONG closed = 0;
        return closed;
    }

    inline void enter() { EnterCriticalSection(&section()); }
    inline void leave() { LeaveCriticalSection(&section()); }

    // waits at most timeoutMilliseconds; true when the calling thread now holds the lock
    inline bool tryEnter(DWORD timeoutMilliseconds)
    {
        const DWORD start = GetTickCount();
        for (;;)
        {
            if (TryEnterCriticalSection(&section()))
                return true;
            if (GetTickCount() - start >= timeoutMilliseconds)
                return false;
            Sleep(1);
        }
    }

    inline void closeForCrash() { InterlockedExchange(&closedFlag(), 1); }
    inline bool isClosedForCrash() { return closedFlag() != 0; }

    class Guard
    {
    public:
        Guard() { enter(); }
        ~Guard() { leave(); }
        Guard(const Guard &) = delete;
        Guard &operator=(const Guard &) = delete;
    };
}

#endif
