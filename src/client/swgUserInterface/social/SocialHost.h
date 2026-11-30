// SocialHost.h -- what the mail, group and group loot screens of this library need from the rest of the client.
//
// The mail browser / composer, the group window and the group loot lottery window talk to classes that are reconstructed by other packages (the inventory
// container viewer SwgCuiInventoryContainer, the attachment icon widgets, the datapad, the member status screens of the space HUD) or not at all yet.  Those
// neighbours are reached through this single interface, like the earlier packages do with their Host classes (CuiManagersHost, SwgCuiCharacterHost,
// CombatHudHost).  Every method has a default that logs "UNIMPLEMENTED: <what>" once (CuiMediatorHost::reportUnimplemented) and answers neutrally, or -- where the
// neighbour IS reconstructed (Game::isSpace, the ground status screen, NetworkIdManager, CreatureObject::setLookAtTarget, CuiRadialMenuManager::createMenu) --
// calls it; nothing ever succeeds silently.  The original function behind every method is named.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SOCIALHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SOCIALHOST_H

#include "NetworkId.h"
#include "UITypes.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class AttachmentData;
class CuiMediator;
class SwgCuiContainerProvider;
class SwgCuiInventoryContainerFilter;
class GroupObject;
class Object;
class SwgCuiMfdStatus;
class UIPage;
class UIWidget;
class WaypointDataBase;

class SocialHost
{
public:
    virtual ~SocialHost() {}

    // ---- Game ----------------------------------------------------------------------------------------------------------------------------------------------------
    // the interface in use is the space one.  The default answers Game::isSpace (the scene id starts with "space_"); the original also
    // consults the player's seat and the camera mode of the scene, which the host of the executable can add.
    virtual bool isSpaceInterface();
    // the group object of the local player: Game::getPlayerCreature -> CreatureObject::getGroup (+0x7b8) -> CachedNetworkId::getObject
    // null when there is none or the object is not a GroupObject.
    virtual GroupObject *getPlayerGroup();
    // the id of the local player (Game::getPlayerCreature->getNetworkId); the invalid id without a player creature
    virtual NetworkId getPlayerId();
    // false without a player creature
    virtual bool hasPlayerCreature();
    // CreatureObject::getLookAtTarget (+0x598 CachedNetworkId, the intended target) of the player creature; the invalid id when it has none or the object is gone
    virtual NetworkId getPlayerLookAtTarget();
    // CreatureObject::setLookAtTarget of the player creature
    virtual void setPlayerLookAtTarget(const NetworkId &id);
    // NetworkIdManager::getObjectById != 0
    virtual bool isObjectInWorld(const NetworkId &id);
    // CuiRadialMenuManager::createMenu: the radial / popup menu of an object in the world; false when it could not be created
    virtual bool openObjectMenu(const NetworkId &id, const UIPoint &point, bool usePopup);

    // group member status screens -
    // a member status mediator built on a (duplicated) sample page: SwgCuiStatusGround (ground) or SwgCuiStatusSpace (space).  The default
    // builds the ground one and reports the space one as UNIMPLEMENTED (null).
    virtual SwgCuiMfdStatus *createMemberStatus(bool space, UIPage &page);

    // ---- mail attachments ------------------------------------------------------------------------------------------------------------------------------------------
    // the icon widget of one attachment (a CuiDragInfo / CuiIconManager "AttachmentData" icon, drag enabled when `draggable`); null when the icon
    // system is not installed
    virtual UIWidget *createAttachmentWidget(const AttachmentData &attachment, bool draggable);
    // the window is about to drop the icons of `page` (the attachment volume page; it calls CuiIconManager::unregisterIconsForPage = SwgCuiAttachmentList
    // Renderable::releaseIconsForPage right before).  The host that made the icons also owns the client waypoint object each one shows (the Renderable of held it
    // beside the AttachmentData copy), and frees them here.  The default has nothing to free.
    virtual void releaseAttachmentWidgets(UIPage &page);
    // creates the waypoint of an attachment in the player's datapad (after CuiPersistentMessageManager::checkDatapadSaveOk)
    virtual void createWaypointInDatapad(const WaypointDataBase &waypoint);
    // the attachment a dragged waypoint object (ClientWaypointObject) stands for -- a WaypointDataBase with the object's location (scene crc of its planet
    // no cell), the object's name, packed with OutOfBandPackager::pack and unpacked into `out`.  False when the object is no waypoint.
    virtual bool makeAttachmentFromObject(Object &object, AttachmentData &out);

    // ---- group loot lottery ----------------------------------------------------------------------------------------------------------------------------------------
    // the container viewer the lottery window embeds in its "ContainerPage" (SwgCuiInventoryContainer, reconstructed).  The window gives it the provider
    // and the filter it builds itself and asks it for the icons the player selected.
    struct LotteryViewer
    {
        virtual ~LotteryViewer() {}
        virtual CuiMediator &getMediator() = 0;                                              // activate / deactivate / fetch / release
        virtual void setProvider(SwgCuiContainerProvider *provider) = 0;
        virtual void setFilter(SwgCuiInventoryContainerFilter *filter) = 0;
        virtual void getSelectedObjects(std::vector<Object *> &out) const = 0;              // the objects of the selected icons (viewer +0xb0)
    };
    virtual LotteryViewer *createLotteryViewer(UIPage &containerPage);
    // the GroupLotteryWindowCloseResults controller message (NetworkIdAndListData: the container's id and the ids
    // of the chosen objects), sent reliably to the authoritative server
    virtual void sendLotterySelection(const NetworkId &containerId, const std::vector<NetworkId> &selectedIds);

    static void unimplemented(const char *what);   // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(SocialHost *host);         // nullptr restores the default
    static SocialHost &get();                      // the installed host, else the default
};

#endif
