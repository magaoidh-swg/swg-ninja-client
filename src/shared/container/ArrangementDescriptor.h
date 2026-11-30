// ArrangementDescriptor.h -- the alternative slot combinations an item may occupy, loaded from
// abstract/slot/arrangement/*.iff.
//
#ifndef SWG_SHARED_CONTAINER_ARRANGEMENTDESCRIPTOR_H
#define SWG_SHARED_CONTAINER_ARRANGEMENTDESCRIPTOR_H

#include "CrcName.h"
#include "Iff.h"
#include "SlotId.h"
#include <vector>

class ArrangementDescriptor
{
    friend class ArrangementDescriptorList;
public:
    typedef std::vector<SlotId> SlotIdVector;

    ArrangementDescriptor(Iff &iff, const CrcName &name);
    const CrcName &getName() const { return m_name; }
    int getReferenceCount() const { return m_referenceCount; }
    void fetch() const;
    void release() const;
    int getArrangementCount() const { return static_cast<int>(m_arrangements.size()); }
    const SlotIdVector &getArrangement(int index) const;

private:
    ~ArrangementDescriptor();
    void load_0000(Iff &iff);
    ArrangementDescriptor(const ArrangementDescriptor &);
    ArrangementDescriptor &operator=(const ArrangementDescriptor &);

    CrcName m_name;
    mutable int m_referenceCount;
    std::vector<SlotIdVector> m_arrangements;
};

#endif
