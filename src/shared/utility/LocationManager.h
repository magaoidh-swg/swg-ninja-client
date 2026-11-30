// LocationManager
// LocationManager.h -- the sharedUtility planet location registry; the client only runs its install step.
//
#ifndef SWG_UTILITY_LOCATIONMANAGER_H
#define SWG_UTILITY_LOCATIONMANAGER_H

class MemoryBlockManager;

class LocationManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static MemoryBlockManager *getNodeMemoryBlockManager();
};

#endif
