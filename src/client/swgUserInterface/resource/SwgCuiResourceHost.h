// SwgCuiResourceHost.h -- the seams between the survey, sampling and harvester screens of this package (CuiSurveyManager, CuiResourceManager, SwgCuiSurvey,
// SwgCuiResourceExtraction and its Hopper / Quantity / SetResource pages) and the parts of the client that no package reconstructs yet.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEHOST_H

#include "CraftingHost.h"
#include "NetworkId.h"

#include <cstdint>

class Object;

// UITreeView as the survey window uses it: the draft page's face plus the two calls it does not have.
class ResourceTreeFace : public CraftTreeView
{
public:
    virtual void clearData() = 0;
    virtual void removeRowSelection(int row) = 0;
};

class SwgCuiResourceHost
{
public:
    virtual ~SwgCuiResourceHost() {}

    // CuiResourceManager::emptyHopper after the confirmation: the player's controller (Object +0x2c) must exist (the default answers from the real object), then the controller
    // message of the player is sent (see the header comment).
    virtual bool playerHasController(const Object &player);
    virtual bool sendEmptyHopper(const NetworkId &player, const NetworkId &harvester, const NetworkId &resource, int amount, bool discard, uint8_t sequence);

    static void unimplemented(const char *what);              // logs "UNIMPLEMENTED: <what>" once per distinct text (stderr) and remembers it
    static void setHost(SwgCuiResourceHost *host);            // nullptr restores the logging default
    static SwgCuiResourceHost &get();                         // the installed host, else the logging default
    static void resetUnimplementedReports();
    static bool wasReported(const char *what);
};

#endif
