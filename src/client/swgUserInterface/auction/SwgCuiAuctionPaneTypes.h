// SwgCuiAuctionPaneTypes.h -- the ten list pane types of the bazaar / vendor windows and their mapping to AuctionManagerClient::AuctionListType.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONPANETYPES_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONPANETYPES_H

#include "AuctionManagerClient.h"

namespace SwgCuiAuctionPaneTypes
{
    enum Type
    {
        T_all,
        T_mySales,
        T_myBids,
        T_available,
        T_vendorSellerSelling,
        T_vendorSellerOffers,
        T_vendorSellerStockroom,
        T_vendorBuyerSelling,
        T_vendorBuyerOffers,
        T_location,
        T_numTypes
    };

    // the AuctionManagerClient list a pane type reads (the switch); AuctionManagerClient::T_numTypes for a value outside 0..9
    inline int getAuctionListType(int paneType)
    {
        switch (paneType)
        {
        case T_all: return AuctionManagerClient::T_all;
        case T_mySales: return AuctionManagerClient::T_mySales;
        case T_myBids: return AuctionManagerClient::T_myBids;
        case T_available: return AuctionManagerClient::T_available;
        case T_vendorSellerSelling:
        case T_vendorBuyerSelling: return AuctionManagerClient::T_vendorSelling;
        case T_vendorSellerOffers:
        case T_vendorBuyerOffers: return AuctionManagerClient::T_vendorOffers;
        case T_vendorSellerStockroom: return AuctionManagerClient::T_vendorStockroom;
        case T_location: return AuctionManagerClient::T_location;
        default: return AuctionManagerClient::T_numTypes;
        }
    }
}

#endif
