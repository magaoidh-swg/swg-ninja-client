// AuctionManagerClientHistory.cpp -- see AuctionManagerClientHistory.h.
#include "AuctionManagerClientHistory.h"

#include "NetworkId.h"

#include <map>

namespace
{
    typedef std::map<NetworkId, bool> BoolMap;
    BoolMap s_bid;
    BoolMap s_sale;

    // share the body: find, copy the value out, erase
    bool removeFromMap(BoolMap &theMap, const NetworkId &itemId, bool &ret)
    {
        const BoolMap::iterator it = theMap.find(itemId);
        if (it != theMap.end())
        {
            ret = it->second;
            theMap.erase(it);
            return true;
        }
        return false;
    }
}

void AuctionManagerClientHistory::bidAdd(const NetworkId &itemId, bool isBuying) { s_bid[itemId] = isBuying; }
bool AuctionManagerClientHistory::bidRemove(const NetworkId &itemId, bool &isBuying) { return removeFromMap(s_bid, itemId, isBuying); }
void AuctionManagerClientHistory::saleAdd(const NetworkId &itemId, bool isAuction) { s_sale[itemId] = isAuction; }
bool AuctionManagerClientHistory::saleRemove(const NetworkId &itemId, bool &isAuction) { return removeFromMap(s_sale, itemId, isAuction); }

void AuctionManagerClientHistory::clear()
{
    s_bid.clear();
    s_sale.clear();
}
