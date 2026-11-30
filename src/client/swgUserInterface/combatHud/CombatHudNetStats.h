// CombatHudNetStats.h -- the once-a-second network throughput sample the Game loop takes and SwgCuiNetStatus displays.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDNETSTATS_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDNETSTATS_H

namespace CombatHud
{
    namespace NetStats
    {
        // the four NetworkHandler totals; replaceable for tests
        struct Source
        {
            int (*recvCompressed)();       // NetworkHandler::getRecvTotalCompressedByteCount
            int (*recvUncompressed)();     // NetworkHandler::getRecvTotalUncompressedByteCount
            int (*sendCompressed)();       // NetworkHandler::getSendTotalCompressedByteCount
            int (*sendUncompressed)();     // NetworkHandler::getSendTotalUncompressedByteCount
        };

        void update(float frameTime);
        int getRecvBytesPerSecond();           // compressed bytes received in the last sampled second
        int getSendBytesPerSecond();           // compressed bytes sent
        int getRecvUncompressedBytesPerSecond();
        int getSendUncompressedBytesPerSecond();

        int getUpdateCount();                  // the update calls so far (the Game loop makes one per frame)
        void setSource(const Source *source);  // nullptr = the NetworkHandler counters
        void reset();                          // tests: zero the statics
    }
}

#endif
