// SwgCuiTravelHost.cpp -- the defaults of SwgCuiTravelHost; see SwgCuiTravelHost.h.
#include "SwgCuiTravelHost.h"

#ifdef SWG_TRAVEL_HAS_TERRAIN
#include "TerrainObject.h"
#endif

#include <cstdio>
#include <set>
#include <string>

namespace
{
    SwgCuiTravelHost *s_host = nullptr;
}

void SwgCuiTravelHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

bool SwgCuiTravelHost::getTerrainMapWidth(float &widthInMeters)
{
#ifdef SWG_TRAVEL_HAS_TERRAIN
    const TerrainObject *const terrain = TerrainObject::getConstInstance();
    if (!terrain)
        return false;
    widthInMeters = terrain->getMapWidthInMeters();
    return true;
#else
    (void)widthInMeters;
    unimplemented("SwgCuiTravelHost::getTerrainMapWidth (TerrainObject::getMapWidthInMeters; terrain library not linked)");
    return false;
#endif
}

bool SwgCuiTravelHost::scheduleCallback(const std::function<void()> &)
{
    unimplemented("SwgCuiTravelHost::scheduleCallback (GameScheduler::addCallback): the offline travel point answers are not scheduled");
    return false;
}

void SwgCuiTravelHost::getSpaceGroupLaunchMembers(std::vector<NetworkId> &members)
{
    members.clear();
    unimplemented("SwgCuiTravelHost::getSpaceGroupLaunchMembers (SwgCuiSpaceGroupLaunch::getAcceptedMembers): space is deferred, no group members");
}

void SwgCuiTravelHost::setHost(SwgCuiTravelHost *host) { s_host = host; }

SwgCuiTravelHost &SwgCuiTravelHost::get()
{
    static SwgCuiTravelHost defaultHost;
    return s_host ? *s_host : defaultHost;
}
