// CuiSecureTradeManager.h -- the user interface half of the secure trade start: dragging an item onto a player.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUISECURETRADEMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUISECURETRADEMANAGER_H

class NetworkId;

namespace CuiSecureTradeManager
{
    void initiateTrade(const NetworkId &player, const NetworkId &item);
}

#endif
