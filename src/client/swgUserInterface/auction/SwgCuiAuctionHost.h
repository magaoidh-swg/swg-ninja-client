// SwgCuiAuctionHost.h -- what the bazaar windows need from code this library does not link.
//
// Every method has a default that logs UNIMPLEMENTED once and returns a neutral value; the executable (or a test) installs a host with SwgCuiAuctionHost::setHost.
// The original function behind every method is named.
//   * the list pane (SwgCuiAuctionListPane ..): the base window creates one per tab through createListPane and drives it through
//     SwgCuiAuctionPaneLink (activate, deactivate, requestUpdate, showDetails + fetch / release)
//   * the object type tree of the filter (UITreeView, widget type 0x25) through SwgCuiAuctionTypeTree;
//   * RadialMenuManager::getRangeForMenuType, the player (Game::getPlayer) and the frame clock
//   * for the list pane and view: the GameObjectTypes name tables of the type tree builder, the details window's buy button
//     (SwgCuiAuctionDetails) and the waypoint request of the "show on map" button (ClientWaypointObject).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONHOST_H

#include "NetworkId.h"
#include "ObjectAttributeManager.h"

#include "Unicode.h"

#include <string>
#include <vector>

class ClientObject;
class CuiMediator;
class SwgCuiAuctionListBase;
class UIBaseObject;
class UIPage;

// the pane a tab of the list window owns
class SwgCuiAuctionPaneLink
{
public:
    virtual ~SwgCuiAuctionPaneLink() {}
    virtual void fetch() = 0;
    virtual void release() = 0;                                  // the last release deletes the pane
    virtual void activate() = 0;
    virtual void deactivate() = 0;
    virtual void requestUpdate(bool optional, int startingIndex) = 0;
    virtual void showSelectedDetails() = 0;                      // showDetails(findSelectedAuction(true))
};

// the "treeTypes" widget of the filter (a UITreeView over a UIDataSourceContainer whose nodes carry the integer properties ItemGot and ItemTemplateCrc)
class SwgCuiAuctionTypeTree
{
public:
    virtual ~SwgCuiAuctionTypeTree() {}
    virtual UIBaseObject *getWidgetObject() = 0;                         // the widget itself (registered with the mediator:(this, tree, 1)); may be null
    virtual int getSelectedRow() = 0;
    virtual const void *getRowToken(int row) = 0;                        // the node of a row (identity only)
    virtual bool getRowProperty(int row, bool templateCrc, int &value) = 0;   // false when the row or the property is absent
    virtual void rebuild(bool includeAllNode) = 0;                       // detach the container, clear it, fill it, re-attach
    virtual bool selectNodeByType(int itemGot) = 0;                      // a depth first search; false when no node has that type
    virtual void selectRow(int row) = 0;
};

class SwgCuiAuctionHost
{
public:
    virtual ~SwgCuiAuctionHost() {}

    static SwgCuiAuctionHost &get();
    static void setHost(SwgCuiAuctionHost *host);
    static void unimplemented(const char *what);

    virtual bool getRangeForMenuType(int menuType, float &range);                  // RadialMenuManager::getRangeForMenuType
    virtual bool getPlayerNetworkId(NetworkId &id);                                // Game::getPlayer() != 0, its NetworkId
    virtual bool getPlayerPosition(float &x, float &y, float &z);                  // Game::getPlayer()->getPosition_w()
    virtual std::string getNonInstanceSceneId();
    virtual Unicode::String getGameObjectTypeLocalizedName(int gameObjectType);    // GameObjectTypes::getLocalizedName
    virtual int getElapsedSeconds();                                               // the Game elapsed time, truncated to int
    virtual SwgCuiAuctionPaneLink *createListPane(const char *name, UIPage &page, int type, SwgCuiAuctionListBase &base, bool disableBuyInDetails);   // the default builds a SwgCuiAuctionListPane
    virtual SwgCuiAuctionTypeTree *createTypeTree(UIPage &page);                   // wraps the optional "treeTypes" widget of the page; null when it has none

    // ---- the list pane and view ----------------------------------------------------------------------------------------------------------------------
    virtual std::vector<int> getGameObjectTypeKeys();                              // the keys of the GameObjectTypes name map (a std::map<int, std::string>), in ascending order
    virtual std::string getGameObjectTypeName(int gameObjectType);                 // GameObjectTypes::getName: the map entry, the "unknown" string when absent
    virtual void setDetailsBuyEnabled(CuiMediator &details, bool enabled);         // SwgCuiAuctionDetails::setBuyButtonEnabled; the default calls the details window
    virtual void requestWaypoint(const Unicode::String &name, const std::string &planet, float x, float y, float z);   // ClientWaypointObject::requestWaypoint

    // ---- the buy / bid / details / sell windows -------------------------------------------------------------------------------------------------------------
    // the player's cash (+0x250 of the client player object) and bank (+0x26c) balance; false and 0 / 0 without a player
    virtual bool getPlayerMoney(int &cash, int &bank);
    // ObjectAttributeManager::populateMergedAttributes: the attributes of the displayed object merged with the list the server sent.  The default hands
    // the server list through unchanged.
    virtual void populateMergedAttributes(ClientObject *object, const ObjectAttributeManager::AttributeVector &serverList, ObjectAttributeManager::AttributeVector &merged);
    virtual ClientObject *getPlayerInventory();                                    // CuiInventoryManager::getPlayerInventory
    virtual ClientObject *getPlayerDatapad();                                      // CuiInventoryManager::getPlayerDatapad
    virtual bool hasPlayerCreature();                                              // Game::getPlayerCreature() != 0
    virtual bool playerHasCommand(const std::string &commandName);                 // CreatureObject::getCommands of the player creature holds the name
};

#endif
