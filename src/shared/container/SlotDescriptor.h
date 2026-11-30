// SlotDescriptor.h -- list of slots (SlotIds) available in a slotted container, loaded from abstract/slot/descriptor/*.iff.
//
#ifndef SWG_SHARED_CONTAINER_SLOTDESCRIPTOR_H
#define SWG_SHARED_CONTAINER_SLOTDESCRIPTOR_H

#include "CrcName.h"
#include "Iff.h"
#include "SlotId.h"
#include <vector>

class SlotDescriptor
{
    friend class SlotDescriptorList;
public:
    typedef std::vector<SlotId> SlotIdVector;

    SlotDescriptor(Iff &iff, const CrcName &name);
    const CrcName &getName() const { return m_name; }
    const SlotIdVector &getSlots() const { return m_slots; }
    void fetch() const;
    void release() const;
    int getReferenceCount() const { return m_referenceCount; }

private:
    ~SlotDescriptor();
    void load_0000(Iff &iff);
    SlotDescriptor(const SlotDescriptor &);
    SlotDescriptor &operator=(const SlotDescriptor &);

    CrcName m_name;
    SlotIdVector m_slots;
    mutable int m_referenceCount;
};

#endif
