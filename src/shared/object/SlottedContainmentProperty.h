// SlottedContainmentProperty.h -- the slot arrangements an object can occupy inside a slotted container, plus the arrangement it currently occupies.
//
#ifndef SWG_SHARED_OBJECT_SLOTTEDCONTAINMENTPROPERTY_H
#define SWG_SHARED_OBJECT_SLOTTEDCONTAINMENTPROPERTY_H

#include "Property.h"
#include "SlotId.h"

#include <vector>

class SlottedContainmentProperty : public Property
{
public:
    static PropertyId getClassPropertyId();

    enum { SCP_MaxArrangementSize = 0xFFF };

    typedef std::vector<SlotId> SlotArrangement;
    typedef std::vector<SlotArrangement> ArrangementList;

    explicit SlottedContainmentProperty(Object &owner);
    virtual ~SlottedContainmentProperty();

    void addArrangement(const SlotArrangement &arrangement);
    bool canManipulateArrangement(int arrangementIndex) const;
    int getBestArrangementForSlot(const SlotId &slotId) const;
    int getCurrentArrangement() const { return m_currentArrangement; }
    int getNumberOfArrangements() const;
    int getNumberOfSlots(int arrangementIndex) const;
    const SlotArrangement &getSlotArrangement(int arrangementIndex) const;
    SlotId getSlotId(int arrangementIndex, int slotIndex) const;
    bool isInAppearanceSlot() const;
    void setCurrentArrangement(int arrangement, bool local = true);

private:
    SlottedContainmentProperty();
    SlottedContainmentProperty(const SlottedContainmentProperty &);
    SlottedContainmentProperty &operator=(const SlottedContainmentProperty &);

    ArrangementList m_arrangementList;   // +0xc
    int m_currentArrangement;            // +0x18
};

#endif
