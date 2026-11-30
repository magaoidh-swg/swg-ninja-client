// ArrangementDescriptorList.h -- reference-counted cache of ArrangementDescriptors keyed by file name, with a default.
//
#ifndef SWG_SHARED_CONTAINER_ARRANGEMENTDESCRIPTORLIST_H
#define SWG_SHARED_CONTAINER_ARRANGEMENTDESCRIPTORLIST_H

#include "ArrangementDescriptor.h"
#include <cstddef>
#include <string>

class ArrangementDescriptorList
{
    friend class ArrangementDescriptor;
public:
    static void install();
    static void remove();                                                   // exit-chain
    static bool isInstalled();
    static const ArrangementDescriptor *fetch(const CrcName &filename);
    static const ArrangementDescriptor *fetch(const std::string &filename);
    static const CrcName &getDefaultFilename();
    static size_t getCachedCount();                                         // reconstruction addition (tests)
private:
    static void stopTracking(const ArrangementDescriptor &descriptor);
};

#endif
