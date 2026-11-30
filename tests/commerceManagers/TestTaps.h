// TestTaps.h -- TEST-ONLY: listeners on all 22 AuctionManagerClient transceivers that append a canonical text of every emitted payload to a log, and the
// canonical text of an AuctionManagerClientData.
#ifndef SWG_TESTS_COMMERCEMANAGERS_TESTTAPS_H
#define SWG_TESTS_COMMERCEMANAGERS_TESTTAPS_H

#include "AuctionManagerClient.h"
#include "TestHost.h"
#include "Transceiver.h"

#include <memory>
#include <string>
#include <vector>

namespace CommerceTest
{
    inline std::string dumpHeader(const NetAuctionItemDataHeader &h)
    {
        std::string s;
        s += "id=" + std::to_string(h.itemId);
        s += ",name=" + hexOf(h.itemName);
        s += ",min=" + std::to_string(h.minBid);
        s += ",high=" + std::to_string(h.highBid);
        s += ",timer=" + std::to_string(h.timer);
        s += ",b20=" + std::to_string(static_cast<int>(h.byte20));
        s += ",loc=" + h.location;
        s += ",owner=" + std::to_string(h.ownerId);
        s += ",ownerName=" + h.ownerName;
        s += ",hb=" + std::to_string(h.highBidderId);
        s += ",hbName=" + h.highBidderName;
        s += ",proxy=" + std::to_string(h.maxProxyBid);
        s += ",my=" + std::to_string(h.myBid);
        s += ",type=" + std::to_string(h.itemType);
        s += ",f68=" + std::to_string(h.resourceContainerClassCrc);
        s += ",f6c=" + std::to_string(h.flags);
        return s;
    }
    inline std::string dumpDetails(const NetAuctionItemDataDetails &d)
    {
        std::string s = "did=" + std::to_string(d.itemId) + ",desc=" + hexOf(d.userDescription) + ",props=[";
        for (size_t i = 0; i < d.propertyList.size(); ++i)
            s += d.propertyList[i].first + "=" + hexOf(d.propertyList[i].second) + ";";
        s += "],tmpl=" + d.templateName + ",app=" + d.appearanceString;
        return s;
    }
    inline std::string dumpData(const AuctionManagerClientData &d)
    {
        return "{has=" + std::to_string(d.hasDetails ? 1 : 0) + ",rt=" + std::to_string(d.receiptTime) + "," + dumpHeader(d.header) + "," +
               dumpDetails(d.details) + ",locId=" + std::to_string(d.locationId.getValue()) + "}";
    }

    inline std::string fmtPayload(const unsigned char &) { return ""; }
    inline std::string fmtPayload(const AuctionManagerClientData &d) { return dumpData(d); }
    inline std::string fmtPayload(const std::pair<NetworkId, std::pair<int, Unicode::String> > &p)
    {
        return std::to_string(p.first.getValue()) + "," + std::to_string(p.second.first) + "," + dump(p.second.second);
    }
    inline std::string fmtPayload(const NetworkId &id) { return std::to_string(id.getValue()); }
    inline std::string fmtPayload(const bool &b) { return b ? "1" : "0"; }
    inline std::string fmtPayload(const std::pair<NetworkId, std::pair<std::pair<int, int>, std::string> > &p)
    {
        return std::to_string(p.first.getValue()) + "," + std::to_string(p.second.first.first) + "," + std::to_string(p.second.first.second) + "," + p.second.second;
    }
    inline std::string fmtPayload(const std::string &s) { return s; }

    template <class Msg>
    class Tap : public MessageDispatch::Transceiver<const typename Msg::Payload &, Msg>
    {
    public:
        Tap(std::vector<std::string> &log, const char *tag) : m_log(log), m_tag(tag) { this->listenForAny(); }
        void receiveMessage(const typename Msg::Payload &payload) override { m_log.push_back(m_tag + ":" + fmtPayload(payload)); }

    private:
        std::vector<std::string> &m_log;
        std::string m_tag;
    };

    // all 22 taps; the tags are the transceiver names
    class Taps
    {
    public:
        typedef AuctionManagerClient AMC;
        explicit Taps(std::vector<std::string> &log)
            : listAll(log, "listAll"), listSales(log, "listSales"), listBids(log, "listBids"), listAvailable(log, "listAvailable"),
              listVendorSelling(log, "listVendorSelling"), listVendorOffers(log, "listVendorOffers"), listVendorStockroom(log, "listVendorStockroom"),
              listLocation(log, "listLocation"), details(log, "details"), createResponse(log, "createResponse"), bidResponse(log, "bidResponse"),
              cancelResponse(log, "cancelResponse"), viewChanged(log, "viewChanged"), bidOnChanged(log, "bidOnChanged"), setPriceOnChanged(log, "setPriceOnChanged"),
              traverse(log, "traverse"), retrieved(log, "retrieved"), retrieveRequested(log, "retrieveRequested"), withdrawRequested(log, "withdrawRequested"),
              acceptBid(log, "acceptBid"), vendorOwner(log, "vendorOwner"), itemTypeList(log, "itemTypeList")
        {
        }

        Tap<AMC::Messages::ListAllChanged> listAll;
        Tap<AMC::Messages::ListSalesChanged> listSales;
        Tap<AMC::Messages::ListBidsChanged> listBids;
        Tap<AMC::Messages::ListAvailableChanged> listAvailable;
        Tap<AMC::Messages::ListVendorSellingChanged> listVendorSelling;
        Tap<AMC::Messages::ListVendorOffersChanged> listVendorOffers;
        Tap<AMC::Messages::ListVendorStockroomChanged> listVendorStockroom;
        Tap<AMC::Messages::ListVendorLocationChanged> listLocation;
        Tap<AMC::Messages::DetailsReceived> details;
        Tap<AMC::Messages::CreateAuctionResponse> createResponse;
        Tap<AMC::Messages::BidResponse> bidResponse;
        Tap<AMC::Messages::CancelLiveAuctionResponse> cancelResponse;
        Tap<AMC::Messages::AuctionToViewChanged> viewChanged;
        Tap<AMC::Messages::AuctionToBidOnChanged> bidOnChanged;
        Tap<AMC::Messages::AuctionToSetPriceOnChanged> setPriceOnChanged;
        Tap<AMC::Messages::TraverseAuctionToView> traverse;
        Tap<AMC::Messages::Retrieved> retrieved;
        Tap<AMC::Messages::RetrieveRequested> retrieveRequested;
        Tap<AMC::Messages::WithdrawRequested> withdrawRequested;
        Tap<AMC::Messages::AcceptBidResponse> acceptBid;
        Tap<AMC::Messages::VendorOwnerResponse> vendorOwner;
        Tap<AMC::Messages::ItemTypeListChanged> itemTypeList;
    };
}

#endif
