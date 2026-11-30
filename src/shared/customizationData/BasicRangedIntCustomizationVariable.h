// BasicRangedIntCustomizationVariable.h -- RangedIntCustomizationVariable that stores its own value and range.
//
#ifndef SWG_SHARED_CUSTOMIZATIONDATA_BASICRANGEDINTCUSTOMIZATIONVARIABLE_H
#define SWG_SHARED_CUSTOMIZATIONDATA_BASICRANGEDINTCUSTOMIZATIONVARIABLE_H

#include "RangedIntCustomizationVariable.h"
#include <cstddef>

class BasicRangedIntCustomizationVariable : public RangedIntCustomizationVariable
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t, void *p) { return p; }
    static void operator delete(void *p);
    static void operator delete(void *, void *) {}

    BasicRangedIntCustomizationVariable(int minRangeInclusive, int value, int maxRangeExclusive);

    virtual int  getValue() const;
    virtual void setValue(int value);
    virtual void getRange(int &minRangeInclusive, int &maxRangeExclusive) const;
    virtual void writeObjectTemplateExportString(const std::string &variablePathName, ObjectTemplateCustomizationDataWriter &writer) const;

private:
    int m_value;               // +0x10
    int m_minRangeInclusive;   // +0x14
    int m_maxRangeExclusive;   // +0x18
};

#if defined(_M_IX86)
static_assert(sizeof(BasicRangedIntCustomizationVariable) == 0x1c, "BasicRangedIntCustomizationVariable is 0x1c bytes");
#endif

#endif
