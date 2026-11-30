// SlotDescriptorList.h -- reference-counted cache of SlotDescriptors keyed by file name.
//
#ifndef SWG_SHARED_CONTAINER_SLOTDESCRIPTORLIST_H
#define SWG_SHARED_CONTAINER_SLOTDESCRIPTORLIST_H

#include "SlotDescriptor.h"
#include <cstddef>
#include <string>

class SlotDescriptorList
{
    friend class SlotDescriptor;
public:
    static void install();
    static void remove();                                          // exit-chain
    static bool isInstalled();
    static const SlotDescriptor *fetch(const CrcName &filename);
    static const SlotDescriptor *fetch(const std::string &filename);
    static size_t getCachedCount();                                // reconstruction addition (tests)
private:
    static void stopTracking(const SlotDescriptor &descriptor);
};

#endif
