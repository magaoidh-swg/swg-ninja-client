// X87ControlWordShadow.cpp -- see X87ControlWordShadow.h.
#include "X87ControlWordShadow.h"
#include "X87Precision.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    X87ControlWordShadow::Mode s_mode = X87ControlWordShadow::M_off;
    unsigned long s_mainThread = 0;

    unsigned long long s_resyncs = 0;
    unsigned long long s_invalidations = 0;
    unsigned long long s_setsMade = 0;
    unsigned long long s_setsSkipped = 0;
    unsigned long long s_setsRedundant = 0;
    unsigned long long s_setsStale = 0;      // sets of the word the shadow held while the hardware had another (an untold change): made

    // ---- the DLL notification (ntdll's LdrRegisterDllNotification, Windows Vista and later) ------------------------------------------------------------------
    // A DLL's C runtime start-up may set the control word of the loading thread (s207_r.dll's sets 53 bit precision, Direct3d9Support.cpp shaderCompiler); the
    // loader calls back before LoadLibrary returns, so the shadow is off before any code of this module reads the word again.
    typedef VOID(CALLBACK *DllNotificationFunction)(ULONG reason, const void *data, PVOID context);
    typedef LONG(NTAPI *RegisterFunction)(ULONG flags, DllNotificationFunction function, PVOID context, PVOID *cookie);
    typedef LONG(NTAPI *UnregisterFunction)(PVOID cookie);
    PVOID s_cookie = nullptr;

    VOID CALLBACK dllNotification(ULONG, const void *, PVOID)
    {
        if (s_mainThread != 0 && X87::shadow::currentThread() == s_mainThread)
        {
            X87::shadow::invalidate();
            ++s_invalidations;
        }
    }

    void registerNotification()
    {
        if (s_cookie)
            return;
        HMODULE ntdll = GetModuleHandleA("ntdll.dll");
        RegisterFunction reg = ntdll ? reinterpret_cast<RegisterFunction>(reinterpret_cast<void *>(GetProcAddress(ntdll, "LdrRegisterDllNotification"))) : nullptr;
        if (!reg || reg(0, &dllNotification, nullptr, &s_cookie) != 0)
            s_cookie = nullptr;
    }

    void unregisterNotification()
    {
        if (!s_cookie)
            return;
        HMODULE ntdll = GetModuleHandleA("ntdll.dll");
        UnregisterFunction unreg = ntdll ? reinterpret_cast<UnregisterFunction>(reinterpret_cast<void *>(GetProcAddress(ntdll, "LdrUnregisterDllNotification"))) : nullptr;
        if (unreg)
            unreg(s_cookie);
        s_cookie = nullptr;
    }
}

void X87ControlWordShadow::install(Mode mode)
{
    X87::shadow::invalidate();
    X87::shadow::s_verifyThread = 0;
    s_mode = mode;
    s_mainThread = X87::shadow::currentThread();
    if (mode == M_off)
    {
        unregisterNotification();
        s_mainThread = 0;
        return;
    }
    registerNotification();
    if (!s_cookie)
    {
        // without the notification a DLL's start-up could leave the shadow wrong: stay with the hardware reads
        s_mode = M_off;
        s_mainThread = 0;
        return;
    }
    if (mode == M_verify)
        X87::shadow::s_verifyThread = s_mainThread;
    resync();
}

void X87ControlWordShadow::remove() { install(M_off); }

X87ControlWordShadow::Mode X87ControlWordShadow::getMode() { return s_mode; }

void X87ControlWordShadow::setFastForMeasurement(bool fast)
{
    if (s_mainThread == 0 || s_mode == M_verify)
        return;
    s_mode = fast ? M_fast : M_off;
    if (fast)
        resync();
    else
        X87::shadow::invalidate();
}

void X87ControlWordShadow::resync()
{
    if (s_mode == M_off || s_mainThread == 0 || X87::shadow::currentThread() != s_mainThread)
        return;
    X87::shadow::resyncCurrentThread(s_mode == M_fast);
    ++s_resyncs;
}

bool X87ControlWordShadow::skipRedundantSet(uint16_t controlWord)
{
    if (s_mode == M_off)
        return false;
    const unsigned long thread = X87::shadow::currentThread();
    if (thread != s_mainThread || X87::shadow::s_validThread != thread || X87::shadow::s_word != controlWord)
    {
        ++s_setsMade;
        return false;
    }
    // The word must really be in force.  A set is often a RESTORE after a change the shadow was not told about (FloatingPointUnit::update sets
    // only when the hardware differs from its word; Report.cpp restores the word OutputDebugString changed under a debugger), and then the shadow still holds
    // exactly the word being set: leaving that fldcw out would keep the wrong precision in force.  One fnstcw (sets are rare: about one a run is redundant) keeps
    // the skip exact; a stale shadow is counted and the set made (noteSet re-reads the word afterwards).
    if (X87::hardwareControlWord() != controlWord)
    {
        ++s_setsStale;
        ++s_setsMade;
        return false;
    }
    if (s_mode == M_fast && X87::shadow::s_fastThread == thread)
    {
        ++s_setsSkipped;
        return true;
    }
    ++s_setsRedundant;
    ++s_setsMade;
    return false;
}

void X87ControlWordShadow::noteSet()
{
    if (s_mode != M_off)
        X87::shadow::noteControlWordChanged();
}

X87ControlWordShadow::Statistics X87ControlWordShadow::getStatistics()
{
    Statistics s = {};
    s.resyncs = s_resyncs;
    s.invalidations = s_invalidations;
    s.setsMade = s_setsMade;
    s.setsSkipped = s_setsSkipped;
    s.setsRedundant = s_setsRedundant;
    s.setsStale = s_setsStale;
    s.verifiedReads = X87::shadow::s_verifiedReads;
    s.mismatches = X87::shadow::s_mismatches;
    s.mismatchSites = X87::shadow::s_mismatchSiteCount;
    for (unsigned i = 0; i < 8; ++i)
        s.mismatchSite[i] = X87::shadow::s_mismatchSites[i];
    return s;
}
