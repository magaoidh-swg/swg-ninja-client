// AuctionManagerClientHistory.h -- what the client asked the commodities server for: which bids were buy-now purchases and which sales
// were auctions (the answer messages carry only a result code).
//
#ifndef SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTHISTORY_H
#define SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTHISTORY_H

class NetworkId;

class AuctionManagerClientHistory
{
public:
    static void bidAdd(const NetworkId &itemId, bool isBuying);
    static bool bidRemove(const NetworkId &itemId, bool &isBuying);

    static void saleAdd(const NetworkId &itemId, bool isAuction);
    static bool saleRemove(const NetworkId &itemId, bool &isAuction);

    static void clear();   // test isolation only (the original never clears the maps)
};

#endif
