// AuctionManagerClientBinding.h -- binds AuctionManagerClient::Host (the neighbours of the commodities market client) to the reconstructed Game, GameNetwork, TextManager,
// CuiStringVariablesManager and CuiAuctionManager, and installs both managers.
//
#ifndef SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTBINDING_H
#define SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTBINDING_H

#include "AuctionManagerClient.h"

class AuctionManagerClientBinding : public AuctionManagerClient::Host
{
public:
    // sets the host, then runs AuctionManagerClient::install and CuiAuctionManager::install
    static void install();
    // CuiAuctionManager::remove, AuctionManagerClient::remove and the host is dropped
    static void remove();
    static AuctionManagerClientBinding &get();

    virtual bool getSinglePlayer();
    virtual bool getPlayerId(NetworkId &id);
    virtual std::string getSceneId();
    virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable);
    virtual bool isProfanityFiltered();
    virtual Unicode::String filterText(const Unicode::String &text);
    virtual bool getMarketObjectName(const NetworkId &marketObjectId, std::string &name);
    virtual ClientObject *createObject(const std::string &templateName);
    virtual void setObjectName(ClientObject *object, const Unicode::String &name);
    virtual void loadCustomization(ClientObject *object, const std::string &appearanceString);
    virtual void endBaselines(ClientObject *object);
    virtual void destroyObject(ClientObject *object);
    virtual Unicode::String process(const StringId &id, const Unicode::String &oob, const Unicode::String &actor, const Unicode::String &target, int digitInteger, float digitFloat);
    virtual void handleItemRetrieve(const NetworkId &itemId);
};

#endif
