// AuctionManagerClientListener.cpp -- see AuctionManagerClientListener.h.
#include "AuctionManagerClientListener.h"

#include "AuctionManagerClient.h"
#include "AuctionMessages.h"
#include "ClientLoginMessages.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "InstallTimer.h"
#include "ItemTypeListArchive.h"
#include "Message.h"
#include "Receiver.h"

namespace
{
    // the anonymous-namespace Listener of the original
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            connectToMessage("AcceptAuctionResponseMessage");
            connectToMessage("AuctionQueryHeadersResponseMessage");
            connectToMessage("BidAuctionResponseMessage");
            connectToMessage("CancelLiveAuctionResponseMessage");
            connectToMessage("CreateAuctionResponseMessage");
            connectToMessage("GetAuctionDetailsResponse");
            connectToMessage("IsVendorOwnerResponseMessage");
            connectToMessage("RetrieveAuctionItemResponseMessage");
            connectToMessage("CommoditiesItemTypeListResponse");
        }

        void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
            if (!envelope)
                return;

            if (message.isType("GetAuctionDetailsResponse"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const GetAuctionDetailsResponse msg(ri);
                AuctionManagerClient::receiveDetails(msg.getDetails());
            }
            else if (message.isType("AuctionQueryHeadersResponseMessage"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const AuctionQueryHeadersResponseMessage msg(ri);

                switch (msg.getTypeFlag())
                {
                case AuctionManagerClient::AST_ByAll:
                    AuctionManagerClient::receiveHeaders(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    break;
                case AuctionManagerClient::AST_ByPlayerSales:
                    AuctionManagerClient::receiveHeadersSales(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    break;
                case AuctionManagerClient::AST_ByPlayerBids:
                    AuctionManagerClient::receiveHeadersBids(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    break;
                case AuctionManagerClient::AST_ByPlayerStockroom:
                    AuctionManagerClient::receiveHeadersAvailable(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    break;
                case AuctionManagerClient::AST_ByVendorSelling:
                    AuctionManagerClient::receiveHeadersVendorSelling(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    AuctionManagerClient::receiveHeadersLocation(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    break;
                case AuctionManagerClient::AST_ByVendorStockroom:
                    AuctionManagerClient::receiveHeadersVendorStockroom(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    break;
                case AuctionManagerClient::AST_ByVendorOffers:
                case AuctionManagerClient::AST_ByPlayerOffersToVendor:
                    AuctionManagerClient::receiveHeadersVendorOffers(msg.getAuctionData(), msg.getQueryOffset(), msg.getHasMorePages());
                    break;
                default:
                    break;
                }
            }
            else if (message.isType("CreateAuctionResponseMessage"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const CreateAuctionResponseMessage msg(ri);
                AuctionManagerClient::receiveCreateAuctionResponse(NetworkId(msg.getItemId()), msg.getResult());
            }
            else if (message.isType("CancelLiveAuctionResponseMessage"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const CancelLiveAuctionResponseMessage msg(ri);
                AuctionManagerClient::receiveCancelLiveAuctionResponse(NetworkId(msg.getItemId()), msg.getResult());
            }
            else if (message.isType("AcceptAuctionResponseMessage"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const AcceptAuctionResponseMessage msg(ri);
                AuctionManagerClient::receiveAcceptAuctionResponseMessage(NetworkId(msg.getItemId()), msg.getResult());
            }
            else if (message.isType("BidAuctionResponseMessage"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const BidAuctionResponseMessage msg(ri);
                AuctionManagerClient::receiveBidResponse(NetworkId(msg.getItemId()), msg.getResult());
            }
            else if (message.isType("RetrieveAuctionItemResponseMessage"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const RetrieveAuctionItemResponseMessage msg(ri);
                AuctionManagerClient::receiveRetrieveResponse(NetworkId(msg.getItemId()), msg.getResult());
            }
            else if (message.isType("IsVendorOwnerResponseMessage"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const IsVendorOwnerResponseMessage msg(ri);
                AuctionManagerClient::receiveVendorOwnerResponseMessage(msg.getOwnerResult(), msg.getResult(), NetworkId(msg.getContainerId()), msg.getMarketName());
            }
            else if (message.isType("CommoditiesItemTypeListResponse"))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const GenericValueTypeMessage<std::pair<std::string, AuctionManagerClient::ItemTypeListServer> > msg("CommoditiesItemTypeListResponse", ri);
                AuctionManagerClient::receiveItemTypeList(msg.getValue().first, msg.getValue().second);
            }
        }
    };

    Listener *s_listener = 0;
}

void AuctionManagerClientListener::install()
{
    InstallTimer const installTimer("AuctionManagerClientListener::install");

    s_listener = new Listener;
}

void AuctionManagerClientListener::remove()
{
    delete s_listener;
    s_listener = 0;
}

MessageDispatch::Receiver *AuctionManagerClientListener::getReceiver() { return s_listener; }
