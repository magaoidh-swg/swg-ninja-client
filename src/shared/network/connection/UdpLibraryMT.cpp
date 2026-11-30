// UdpLibraryMT.cpp -- see UdpLibraryMT.h.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "UdpLibraryMT.h"

#include "ConfigSharedNetwork.h"
#include "Events.h"
#include "Os.h"
#include "UdpManager.h"

#include <atomic>
#include <map>
#include <set>
#include <thread>
#include <vector>

bool UdpLibraryMT::ms_useNetworkThread;

namespace
{
    // registry: the set iterated by networkThreadUpdate (header) plus the reference count the original kept inside UdpManager
    std::set<UdpManager *> s_udpManagers;
    std::map<UdpManager *, int> s_udpManagerRefs;
    std::vector<UdpManager *> s_udpManagerPendingRemoves;
    bool s_updating;
    std::atomic<bool> s_threadRunning(false);
    std::atomic<bool> s_threadShutdown(false);
    std::thread s_thread;
    std::atomic<int> s_threadPriorityObserved(THREAD_PRIORITY_ERROR_RETURN);   // test seam: GetThreadPriority after the set

    // Thread::setPriority maps its argument through the 5-entry table (read from the image)
    // { -15 IDLE, -2 LOWEST, 0 NORMAL, 2 HIGHEST, 15 TIME_CRITICAL }.  The original indexes it unchecked; the dwords after the
    // table (0, 0x56413F2E) are either not valid priorities (SetThreadPriority fails, nothing changes) or 0 (NORMAL
    // which a new thread already has), so an out-of-range index leaves the priority unchanged here as well.
    const int s_threadPriorityTable[5] = { THREAD_PRIORITY_IDLE, THREAD_PRIORITY_LOWEST, THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_HIGHEST,
                                           THREAD_PRIORITY_TIME_CRITICAL };

    void networkThreadFunc()
    {
        // the current thread object (TLS slot) ->setPriority(ConfigSharedNetwork::getNetworkThreadPriority)
        const int priority = ConfigSharedNetwork::getNetworkThreadPriority();
        if (priority >= 0 && priority < 5)
            SetThreadPriority(GetCurrentThread(), s_threadPriorityTable[priority]);
        s_threadPriorityObserved = GetThreadPriority(GetCurrentThread());

        while (!s_threadShutdown)
        {
            Os::sleep(static_cast<unsigned>(ConfigSharedNetwork::getNetworkThreadSleepTimeMs()));
            UdpLibraryMT::networkThreadUpdate();
        }
        s_threadRunning = false;
    }

    void startNetworkThread()
    {
        s_threadShutdown = false;
        if (!s_threadRunning)
        {
            if (s_thread.joinable())
                s_thread.join();
            s_threadRunning = true;
            s_thread = std::thread(networkThreadFunc);
        }
    }

    void stopNetworkThread()
    {
        s_threadShutdown = true;
        while (s_threadRunning)
            Os::sleep(1);
        if (s_thread.joinable())
            s_thread.join();
        s_threadShutdown = false;
    }
}

void UdpLibraryMT::install()
{
    Events::install();
    ms_useNetworkThread = ConfigSharedNetwork::getUseNetworkThread();
    if (ms_useNetworkThread)
        startNetworkThread();
}

void UdpLibraryMT::remove()
{
    if (s_threadRunning)
        stopNetworkThread();

    SharedNetworkSupport::Guard lock(getMutex());
    Events::remove();
}

SharedNetworkSupport::RecursiveMutex &UdpLibraryMT::getMutex()
{
    static SharedNetworkSupport::RecursiveMutex mutex;
    return mutex;
}

void UdpLibraryMT::registerUdpManager(UdpManager *udpManager)
{
    s_udpManagers.insert(udpManager);
    if (s_udpManagerRefs.find(udpManager) == s_udpManagerRefs.end())
        s_udpManagerRefs[udpManager] = 1;
}

void UdpLibraryMT::unregisterUdpManager(UdpManager *udpManager)
{
    if (s_updating)
    {
        ++s_udpManagerRefs[udpManager];                 // the original increments the reference count inside the UdpManager
        s_udpManagerPendingRemoves.push_back(udpManager);
    }
    else
    {
        std::set<UdpManager *>::iterator i = s_udpManagers.find(udpManager);
        if (i != s_udpManagers.end())
            s_udpManagers.erase(i);
    }
}

void UdpLibraryMT::releaseUdpManager(UdpManager *udpManager)
{
    std::map<UdpManager *, int>::iterator i = s_udpManagerRefs.find(udpManager);
    if (i == s_udpManagerRefs.end())
        return;
    if (--i->second == 0)
    {
        s_udpManagerRefs.erase(i);
        delete udpManager;
    }
}

void UdpLibraryMT::mainThreadUpdate()
{
    SharedNetworkSupport::Guard lock(getMutex());
    Events::processIncoming();
}

void UdpLibraryMT::networkThreadUpdate()
{
    SharedNetworkSupport::Guard lock(getMutex());

    Events::processOutgoing();

    s_updating = true;
    for (std::set<UdpManager *>::iterator i = s_udpManagers.begin(); i != s_udpManagers.end(); ++i)
        (*i)->GiveTime();
    s_updating = false;

    for (std::vector<UdpManager *>::iterator i = s_udpManagerPendingRemoves.begin(); i != s_udpManagerPendingRemoves.end(); ++i)
    {
        unregisterUdpManager(*i);
        releaseUdpManager(*i);
    }
    s_udpManagerPendingRemoves.clear();
}

bool UdpLibraryMT::isNetworkThreadRunning()
{
    return s_threadRunning;
}

int UdpLibraryMT::getNetworkThreadPriorityForTesting()
{
    return s_threadPriorityObserved;
}
