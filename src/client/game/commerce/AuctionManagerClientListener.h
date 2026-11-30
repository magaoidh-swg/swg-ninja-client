// AuctionManagerClientListener.h -- the MessageDispatch receiver that feeds the commodities server's answers to AuctionManagerClient.
//
#ifndef SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTLISTENER_H
#define SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTLISTENER_H

namespace MessageDispatch
{
    class Receiver;
}

class AuctionManagerClientListener
{
public:
    static void install();
    static void remove();
    static MessageDispatch::Receiver *getReceiver();   // the Listener -- lets the host and the tests deliver messages to it
};

#endif
