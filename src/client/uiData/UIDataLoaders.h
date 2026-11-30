// UIDataLoaders.h -- registration of the loader tags of the data / list widgets with the UI loader.
#ifndef SWG_CLIENT_UIDATA_UIDATALOADERS_H
#define SWG_CLIENT_UIDATA_UIDATALOADERS_H

namespace UIDataLoaders
{
    // registers the loader tags through UILoaderSetup::registerExtension (idempotent) and installs the clock hook
    void registerAll();
}

#endif
