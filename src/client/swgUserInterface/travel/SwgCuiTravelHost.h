// SwgCuiTravelHost.h -- the neighbours the travel terminal window (SwgCuiTicketPurchase) reaches through a seam instead of calling them directly: the scheduler that
// delays the offline (single player) answers, the terrain object whose map width places the travel points on the planet page, and the space group launch window whose
// accepted members go into the launch command.  The game and network side (player id, command queue, GameNetwork::send, offline flag) goes through CuiManagersHost.
//
// Every method has a default; the application (or a test) installs a host with SwgCuiTravelHost::setHost.  The defaults read the TerrainObject when this
// library was built with it and log UNIMPLEMENTED (once per distinct text) otherwise.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRAVEL_SWGCUITRAVELHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRAVEL_SWGCUITRAVELHOST_H

#include "NetworkId.h"

#include <functional>
#include <vector>

class SwgCuiTravelHost
{
public:
    virtual ~SwgCuiTravelHost() {}

    // TerrainObject::getConstInstance->getMapWidthInMeters: the width of the planet the player is on; false without a terrain object
    virtual bool getTerrainMapWidth(float &widthInMeters);

    // GameScheduler::addCallback: runs `callback` on a later frame.  Only the offline (single player) answer of performActivate uses it.  Returns false
    // when nothing was scheduled (the caller then drops the work).
    virtual bool scheduleCallback(const std::function<void()> &callback);

    // SwgCuiSpaceGroupLaunch::getAcceptedMembers (the std::set<NetworkId> of the group members that accepted the launch): ascending order of the set.  The
    // default is an empty set; SpaceRadarGroupSetup::installLaunchBindings installs a host that answers from the launch window.
    virtual void getSpaceGroupLaunchMembers(std::vector<NetworkId> &members);

    static void setHost(SwgCuiTravelHost *host);        // nullptr restores the default; the caller keeps ownership
    static SwgCuiTravelHost &get();
    static void unimplemented(const char *what);        // logs "UNIMPLEMENTED: <what>" once per distinct text
};

#endif
