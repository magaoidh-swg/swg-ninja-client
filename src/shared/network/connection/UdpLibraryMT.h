// UdpLibraryMT.h -- install/remove, the library mutex and the (optional) network thread of the sharedNetwork MT layer.
//
#ifndef SWG_NETWORK_CONNECTION_UDPLIBRARYMT_H
#define SWG_NETWORK_CONNECTION_UDPLIBRARYMT_H

#include "LogicalPacket.h"
#include "NetworkSupport.h"
#include "UdpConnectionMT.h"
#include "UdpHandlerMT.h"
#include "UdpManagerMT.h"
#include "UdpMiscMT.h"

class UdpManager;
class UdpManagerMT;

class UdpLibraryMT
{
public:
    static void install();
    static void remove();

    static SharedNetworkSupport::RecursiveMutex &getMutex();
    static bool getUseNetworkThread() { return ms_useNetworkThread; }
    static void registerUdpManager(UdpManager *udpManager);
    static void unregisterUdpManager(UdpManager *udpManager);
    // Drops one reference on a registered UdpManager (the original's `if (--*(mgr+0x2A0) == 0) { ~UdpManager; free }`);
    // the library's UdpManager has no reference count of its own, so the registry keeps it.  The manager is deleted at zero.
    static void releaseUdpManager(UdpManager *udpManager);

    static void mainThreadUpdate();
    static void networkThreadUpdate();

    // test access
    static bool isNetworkThreadRunning();
    // the Win32 priority the network thread reported (GetThreadPriority) right after it applied getNetworkThreadPriority()
    static int getNetworkThreadPriorityForTesting();

private:
    UdpLibraryMT();
    UdpLibraryMT(UdpLibraryMT const &);
    UdpLibraryMT &operator=(UdpLibraryMT const &);

    static bool ms_useNetworkThread;
};

#endif
