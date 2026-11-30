// SwgCuiShipManagementHost.h -- what the ship management screens need from the rest of the client: the player, the command queue, the message boxes, the group launch
// window and the config key of the ship parking check.
//
// The screens (SwgCuiShipView, SwgCuiShipChoose, SwgCuiShipComponentManagement, SwgCuiShipComponentDetail, SwgCuiWeaponGroupAssignment) talk to classes that live elsewhere
// (Game, ClientCommandQueue, CuiActionManager, CuiMessageBox, GroupManager, SwgCuiSpaceGroupLaunch).  Those neighbours are reached through this single interface, like the
// other screens do with their Host classes (SwgCuiDroidCommandHost, SwgCuiTravelHost).  The library default calls the neighbour where this library links it
// (Game, ClientCommandQueue, CuiActionManager, CuiMessageBox, CuiSystemMessageManager, the ticket purchase window) and logs "UNIMPLEMENTED: <what>" once where it does not (the
// GroupManager launch counter and the accepted member set of the space group launch window, both in space/radarGroup); the production host
// (src/client/cuiGame/hosts/ShipScreenHost.cpp) binds those and the config key.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPMANAGEMENTHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPMANAGEMENTHOST_H

#include "NetworkId.h"
#include "Unicode.h"

#include <functional>
#include <set>
#include <string>

class CreatureObject;
class Object;
class ShipObject;
class TangibleObject;

class SwgCuiShipManagementHost
{
public:
    virtual ~SwgCuiShipManagementHost() {}

    virtual CreatureObject *getPlayerCreature();
    virtual Object *getPlayer();
    virtual ShipObject *getPlayerPilotedShip();                                                      // ShipObject::getPlayerPilotedShip (Game)
    virtual const std::string &getSceneId();
    virtual bool isAdmin();
    virtual bool getValidateShipParkingLocation();                                                   // the default of the original key: true
    virtual bool hasCertificationsForItem(const TangibleObject &item);

    virtual void enqueueCommand(const std::string &commandName, const NetworkId &target, const Unicode::String &params);
    virtual bool performAction(const std::string &action, const Unicode::String &params);
    virtual void createInfoBox(const Unicode::String &text);
    virtual void sendFakeSystemMessage(const Unicode::String &text);

    virtual void resetAcceptedLaunchMembers();
    virtual const std::set<NetworkId> &getAcceptedLaunchMembers();
    virtual void openedLaunchIntoSpaceUI();
    virtual void closedLaunchIntoSpaceUI();
    virtual void openTicketPurchaseForShip(bool shipPresent, const NetworkId &terminal, bool shipHasContainer, const NetworkId &shipControlDevice);

    // the production host binds the config key (the default answers the original's default)
    std::function<bool()> validateShipParkingLocationSource;

    static SwgCuiShipManagementHost &get();
    static void setHost(SwgCuiShipManagementHost *host);                                             // null restores the library default
    static void unimplemented(const char *what);                                                     // logs "UNIMPLEMENTED: <what>" once per text
    static bool wasUnimplementedLogged(const char *what);
    static void resetUnimplementedForTests();
};

#endif
