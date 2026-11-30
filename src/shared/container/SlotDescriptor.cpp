// SlotDescriptor.cpp -- see SlotDescriptor.h.
#include "SlotDescriptor.h"
#include "SlotDescriptorList.h"
#include "SlotIdManager.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_SLTD = TAG_STR("SLTD");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_DATA = TAG_STR("DATA");
}

#if defined(_M_IX86)
namespace SlotDescriptorLayoutX86
{
    // compat description of the original object (operator new(0xc))
    struct SlotDescriptor { void *name; void *slots; int referenceCount; };
    SWG_ORIGINAL_LAYOUT(sizeof(SlotDescriptor) == 12, "original SlotDescriptor is 12 bytes");
}
#endif

SlotDescriptor::SlotDescriptor(Iff &iff, const CrcName &name)
: m_name(name), m_slots(), m_referenceCount(0)
{
    if (!iff.enterForm(TAG_SLTD)) UtilityDiag::fatal("SlotDescriptor [%s]: expected FORM SLTD", name.getString());
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else
        UtilityDiag::warning("SlotDescriptor [%s]: unsupported version [%s]; the original silently produces an empty descriptor",
                             name.getString(), tagToString(version).c_str());
    iff.exitForm();
}

SlotDescriptor::~SlotDescriptor() {}

void SlotDescriptor::fetch() const { ++m_referenceCount; }

void SlotDescriptor::release() const
{
    if (--m_referenceCount < 1)
    {
        SlotDescriptorList::stopTracking(*this);
        delete this;
    }
}

void SlotDescriptor::load_0000(Iff &iff)
{
    if (!iff.enterForm(TAG_0000)) UtilityDiag::fatal("SlotDescriptor: expected FORM 0000");
    if (!iff.enterChunk(TAG_DATA)) UtilityDiag::fatal("SlotDescriptor: expected chunk DATA");
    while (iff.getChunkLengthLeft() > 0)
    {
        const std::string slotName = iff.read_string();
        const CrcName key(slotName.c_str(), true);
        const SlotId id = SlotIdManager::findSlotId(key);
        if (id == SlotId::invalid)
            UtilityDiag::warning("SlotDescriptor [%s] specified invalid slot [%s], ignoring", m_name.getString(), key.getString());
        else
            m_slots.push_back(id);
    }
    iff.exitChunk();
    iff.exitForm();
}
