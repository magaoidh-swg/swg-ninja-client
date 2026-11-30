// SlotCustomizationVariable.h -- a RangedInt customization variable whose value (0 or 255) tells whether a SlotRule holds for the owner container.
//
#ifndef SWG_CLIENT_GAME_CUSTOMIZATION_SLOTCUSTOMIZATIONVARIABLE_H
#define SWG_CLIENT_GAME_CUSTOMIZATION_SLOTCUSTOMIZATIONVARIABLE_H

#include "RangedIntCustomizationVariable.h"
#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Object;
class SlotRule;
class SlotRuleContainer;

class SlotCustomizationVariable : public RangedIntCustomizationVariable
{
public:
    // returns the container view of the object slotted container property, or nullptr when the object has none
    typedef SlotRuleContainer const *(*ContainerProvider)(Object &object);
    static void setContainerProvider(ContainerProvider provider);

    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t, void *p) { return p; }
    static void operator delete(void *p);
    static void operator delete(void *, void *) {}

    explicit SlotCustomizationVariable(SlotRule const *slotRule);
    virtual ~SlotCustomizationVariable();

    virtual bool doesVariablePersist() const;
    virtual int  getValue() const;
    virtual void setValue(int value);
    virtual void getRange(int &minRangeInclusive, int &maxRangeExclusive) const;
    virtual void alter(CustomizationData &owner);
    virtual void writeObjectTemplateExportString(const std::string &variablePathName, ObjectTemplateCustomizationDataWriter &writer) const;

private:
    SlotCustomizationVariable(SlotCustomizationVariable const &);
    SlotCustomizationVariable &operator=(SlotCustomizationVariable const &);

    SlotRule const *m_slotRule;   // +0x10
    bool            m_ruleState;  // +0x14
};

SWG_ORIGINAL_LAYOUT(sizeof(SlotCustomizationVariable) == 0x18, "SlotCustomizationVariable is 0x18 bytes");

#endif
