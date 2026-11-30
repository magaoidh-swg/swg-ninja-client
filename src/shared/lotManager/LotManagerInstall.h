// LotManagerInstall.h -- gives World its LotManager.
//
#ifndef SWG_SHARED_LOTMANAGER_LOTMANAGERINSTALL_H
#define SWG_SHARED_LOTMANAGER_LOTMANAGERINSTALL_H

#include "LotManager.h"
#include "ObjectExternals.h"

namespace LotManagerInstall
{
    inline void *create(float mapWidthInMeters, float chunkWidthInMeters) { return new LotManager(mapWidthInMeters, chunkWidthInMeters); }
    inline void destroy(void *lotManager) { delete static_cast<LotManager *>(lotManager); }

    inline void install()
    {
        ObjectExternals::hooks().lotManagerCreate = &create;
        ObjectExternals::hooks().lotManagerDestroy = &destroy;
    }
}

#endif
