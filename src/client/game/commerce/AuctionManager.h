// AuctionManager.h -- sharedGame's AuctionManager: the splitter of an auction "location" string.
//
#ifndef SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGER_H
#define SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGER_H

#include "NetworkId.h"

#include <string>

class AuctionManager
{
public:
    static bool separateLocation(const std::string &location, std::string &planet, std::string &region, std::string &name, NetworkId &id, int &x, int &z);

private:
    AuctionManager();
};

#endif
