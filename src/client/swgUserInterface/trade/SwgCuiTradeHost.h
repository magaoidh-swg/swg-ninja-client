// SwgCuiTradeHost.h -- what the secure trade window, its panels and the resource splitter need from neighbours in other libraries.
//
//
// The two views at the bottom are the seam to SwgCuiInventoryContainer and SwgCuiInventoryInfo, which live in ../inventory and ../examine
// the trade panel (SwgCuiTrade::Panel) creates one of each on its "container" and "info" pages, hands the container the trade provider and connects the info to the
// container's selection transceiver.  The splitter's 3D object preview is a CuiWidget3dObjectListViewer (cuiWidgets3d): SwgCuiSplitterViewer lists what the
// splitter calls beyond the CuiIconViewer interface.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADEHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADEHOST_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>

class Object;
class SwgCuiContainerProvider;
class UIPage;
class UIWidget;

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiInventoryContainer (the object grid of one side of the trade) as the trade panel uses it
class SwgCuiTradeContainerView
{
public:
    virtual ~SwgCuiTradeContainerView() {}
    virtual void activate() = 0;                                              // CuiMediator::activate
    virtual void deactivate() = 0;                                            // CuiMediator::deactivate
    virtual void setContainerProvider(SwgCuiContainerProvider *provider) = 0;
    virtual UIWidget *getVolumePage() = 0;                                    // the page the object icons are children of
};

// SwgCuiInventoryInfo (the description of the selected object)
class SwgCuiTradeInfoView
{
public:
    virtual ~SwgCuiTradeInfoView() {}
    virtual void activate() = 0;
    virtual void deactivate() = 0;
    virtual void connectToSelection(SwgCuiTradeContainerView &container) = 0;       // the container's selection transceiver, container + 0xbc
    virtual void disconnectFromSelection(SwgCuiTradeContainerView &container) = 0;
};

// The members of CuiWidget3dObjectListViewer the splitter calls that CuiIconViewer (cuiGame/icons) does not have.  The bound viewer of cuiWidgets3d/bindings derives from this
// interface as well; the splitter finds the viewer with dynamic_cast<CuiIconViewer *> / dynamic_cast<SwgCuiSplitterViewer *> on the widget named "viewer".
class SwgCuiSplitterViewer
{
public:
    virtual ~SwgCuiSplitterViewer() {}
    virtual void setObject(Object *object) = 0;
    virtual void setCameraZoomInWhileTurn(bool b) = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
class SwgCuiTradeHost
{
public:
    virtual ~SwgCuiTradeHost() {}

    // ---- the player and the trade partner (SwgCuiTrade) ----------------------------------------------------------------------------------------------
    // the player's cash (+0x250 of the client player object) and bank (+0x26c) balance; false and 0 / 0 without a player
    virtual bool getPlayerMoney(int &cash, int &bank);
    // Game::getClientPlayer -> ClientObject::getLocalizedName; false without a player
    virtual bool getPlayerName(Unicode::String &name);

    struct OtherFacts
    {
        OtherFacts() : exists(false), name(), playerExists(false), distance(0.0f), appearanceRadius(0.0f) {}
        bool exists;                  // ClientSecureTradeManager::getOther.getObject is a ClientObject (dynamic_cast)
        Unicode::String name;         // its localized name
        bool playerExists;            // Game::getPlayer
        float distance;               // the distance between the two world positions (Object::findPosition_w), the square root of the squared sums as a float
        float appearanceRadius;       // Object::getAppearanceSphereRadius of the other object
    };
    virtual OtherFacts getOtherFacts();

    // RadialMenuManager::getRangeForMenuType.  The default host has no radial menu range table: it returns false, so the trade range stays 0 and the
    // window closes at its first range check unless the partner is within its appearance radius (what the original does when the lookup fails).
    virtual bool getRangeForMenuType(int menuType, float &range);

    // ---- messages the windows raise -----------------------------------------------------------------------------------------------------------------
    virtual void showInfoBox(const Unicode::String &text);                   // CuiMessageBox::createInfoBox, modal
    virtual void sendSystemMessage(const Unicode::String &text);             // CuiSystemMessageManager::sendFakeSystemMessage, chat box only false
    virtual void performAction(const std::string &action, const Unicode::String &params);   // CuiActionManager::performAction

    // ---- the inventory views of the trade panel ----------------------------------------------------------------------------------------------------
    // the default host answers null (after logging UNIMPLEMENTED)
    virtual SwgCuiTradeContainerView *createContainerView(UIPage &page);
    virtual SwgCuiTradeInfoView *createInfoView(UIPage &page);

    // ---- the resource splitter -------------------------------------------------------------------------------------------------------------------------
    struct SplitSource
    {
        SplitSource() : kind(K_none), quantity(0), object(nullptr), resourceType(), containedName(), hasContained(false), name() {}
        enum Kind { K_none, K_resourceContainer, K_factoryCrate };
        Kind kind;                    // dynamic_cast<ResourceContainerObject *> / dynamic_cast<FactoryObject *> of NetworkIdManager::getObjectById
        int quantity;                 // ResourceContainerObject::getQuantity / FactoryObject::getCount (+0x378)
        Object *object;               // the container object (the viewer's object)
        NetworkId resourceType;       // ResourceContainerObject::getResourceType
        bool hasContained;            // FactoryObject::getContainedObject is not null
        Unicode::String containedName;   // its localized name
        Unicode::String name;         // the container object's own localized name
    };
    virtual SplitSource findSplitSource(const NetworkId &id);
    // ResourceTypeManager::createTypeDisplayLabel
    virtual Unicode::String getResourceTypeLabel(const NetworkId &resourceType);
    // ClientCommandQueue::enqueueCommand: the split command
    virtual void enqueueSplitCommand(unsigned int commandHash, const NetworkId &target, const Unicode::String &params);

    static void unimplemented(const char *what);   // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(SwgCuiTradeHost *host);
    static SwgCuiTradeHost &get();                 // the installed host, else the default
};

#endif
