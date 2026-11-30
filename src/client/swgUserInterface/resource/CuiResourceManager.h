// CuiResourceManager.h -- the harvester the resource screens work on: which installation is the current harvester, the resource pool data the server sent for it, the hopper
// emptying requests (retrieve / discard) and their confirmation and waiting boxes.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_CUIRESOURCEMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_CUIRESOURCEMANAGER_H

#include "Object.h"   // Watcher<Object> (CachedNetworkId) needs the complete type
#include "CachedNetworkId.h"
#include "ControllerPayloads.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>

class ClientInstallationSynchronizedUi;
class ClientObject;
class InstallationObject;

class CuiResourceManager
{
public:
    // the transceiver identifiers (CuiResourceManager::Messages::PoolsChanged / EmptyCompleted)
    struct Messages
    {
        struct PoolsChanged { typedef int Payload; };          // emitted with 0 after the pool data was replaced
        struct EmptyCompleted { typedef bool Payload; };       // true when a request was sent, else the success of the server's answer
    };

    typedef ClientInstallationSynchronizedUi Synchronized;

    struct ResourceInfo                                         // 0x10 bytes in the original (Unicode::String name +0, uint8 efficiency +0xC)
    {
        ResourceInfo() : name(), efficiency(0) {}
        ResourceInfo(const Unicode::String &theName, uint8_t theEfficiency) : name(theName), efficiency(theEfficiency) {}
        Unicode::String name;
        uint8_t efficiency;
    };
    typedef std::map<NetworkId, ResourceInfo> ResourceInfoMap;

    static void install();
    static void remove();
    static bool isInstalled();

    static const CachedNetworkId &getHarvesterId();
    static ClientObject *getHarvester();
    static InstallationObject *getHarvesterInstallation();
    static Synchronized *getSynchronized();                                                    // the harvester's synchronized ui, dynamic_cast
    static void setHarvester(ClientObject *object);                                            // clears the pool info
    static void setHarvester(const NetworkId &id);

    static void startListening();                                                              // InstallationObject::listenToHarvester true
    static void stopListening();
    static void requestResourceData();

    // retrieve (discard = false) or discard (discard = true) `amount` of a resource from the hopper; unconfirmed discards ask first
    static void emptyHopper(const NetworkId &resourceTypeId, int amount, bool discard, bool confirmed);
    static void dumpAll();

    static const ResourceInfo *findResourceInfo(const NetworkId &resourceId);                  // null when unknown
    static ResourceInfoMap &getResourceInfoMap() { return ms_infoMap; }

    static void receiveResourcePoolData(const HarvesterResourceDataData &data);   // controller message 0xEA
    static void receiveGenericResponse(const GenericResponseData &response);       // controller message 0xEE

    // test support
    static uint8_t getEmptyHopperSequence();
    static bool hasWaitingBox();
    static bool hasConfirmBox();
    static void resetForTests();                                                               // drops the boxes, the info map, the harvester and the sequence

private:
    static ResourceInfoMap ms_infoMap;
};

#endif
