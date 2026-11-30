// ArrangementDescriptor.cpp -- see ArrangementDescriptor.h.
#include "ArrangementDescriptor.h"
#include "ArrangementDescriptorList.h"
#include "SlotIdManager.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_ARGD = TAG_STR("ARGD");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_ARG = TAG_STR("ARG ");
}

#if defined(_M_IX86)
namespace ArrangementDescriptorLayoutX86
{
    // compat description of the original object (operator new(0xc))
    struct ArrangementDescriptor { void *name; int referenceCount; void *arrangements; };
    SWG_ORIGINAL_LAYOUT(sizeof(ArrangementDescriptor) == 12, "original ArrangementDescriptor is 12 bytes");
}
#endif

ArrangementDescriptor::ArrangementDescriptor(Iff &iff, const CrcName &name)
: m_name(name), m_referenceCount(0), m_arrangements()
{
    if (!iff.enterForm(TAG_ARGD)) UtilityDiag::fatal("ArrangementDescriptor [%s]: expected FORM ARGD", name.getString());
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        UtilityDiag::fatal("unsupported ArrangementDescriptor version [%s]", tagToString(version).c_str());
    iff.exitForm();
}

ArrangementDescriptor::~ArrangementDescriptor() {}

void ArrangementDescriptor::fetch() const { ++m_referenceCount; }

void ArrangementDescriptor::release() const
{
    if (--m_referenceCount < 1)
    {
        ArrangementDescriptorList::stopTracking(*this);
        delete this;
    }
}

const ArrangementDescriptor::SlotIdVector &ArrangementDescriptor::getArrangement(int index) const
{
    if (index < 0 || index >= getArrangementCount())
        UtilityDiag::fatal("ArrangementDescriptor::getArrangement: index %d out of range [0,%d)", index, getArrangementCount());
    return m_arrangements[static_cast<size_t>(index)];
}

void ArrangementDescriptor::load_0000(Iff &iff)
{
    if (!iff.enterForm(TAG_0000)) UtilityDiag::fatal("ArrangementDescriptor: expected FORM 0000");
    while (!iff.atEndOfForm())
    {
        if (!iff.enterChunk(TAG_ARG)) UtilityDiag::fatal("ArrangementDescriptor [%s]: expected chunk \"ARG \"", m_name.getString());
        SlotIdVector arrangement;
        while (iff.getChunkLengthLeft() > 0)
        {
            const std::string slotName = iff.read_string();
            const CrcName key(slotName.c_str(), true);
            const SlotId id = SlotIdManager::findSlotId(key);
            if (id == SlotId::invalid)
                UtilityDiag::warning("ArrangementDescriptor [%s] specified invalid slot name [%s], ignoring", m_name.getString(), key.getString());
            else
                arrangement.push_back(id);
        }
        iff.exitChunk();
        m_arrangements.push_back(arrangement);
    }
    iff.exitForm();
}
