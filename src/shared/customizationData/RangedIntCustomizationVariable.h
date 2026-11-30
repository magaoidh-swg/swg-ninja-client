// RangedIntCustomizationVariable.h -- integer variable with a half-open range [min, max); persists as one or two bytes.
//
#ifndef SWG_SHARED_CUSTOMIZATIONDATA_RANGEDINTCUSTOMIZATIONVARIABLE_H
#define SWG_SHARED_CUSTOMIZATIONDATA_RANGEDINTCUSTOMIZATIONVARIABLE_H

#include "CustomizationVariable.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class RangedIntCustomizationVariable : public CustomizationVariable
{
public:
    virtual bool doesVariablePersist() const;
    virtual int  getPersistedDataByteCount() const;
    virtual void saveToByteVector(ByteVector &data) const;
    virtual bool restoreFromByteVector(ByteVector const &data, int startIndex, int length);

    virtual int  getValue() const = 0;                                                          // slot 7
    virtual void setValue(int value);
    virtual void getRange(int &minRangeInclusive, int &maxRangeExclusive) const = 0;            // slot 9

    float getNormalizedFloatValue() const;
    void  setNormalizedFloatValue(float value);
    int   getRangeSize() const;

    void setDependentVariable(const std::string &variablePathName);
    void setIsDependentVariable(bool isDependentVariable) { m_isDependentVariable = isDependentVariable; }
    bool getIsDependentVariable() const { return m_isDependentVariable; }

protected:
    RangedIntCustomizationVariable();

private:
    RangedIntCustomizationVariable(const RangedIntCustomizationVariable &);
    RangedIntCustomizationVariable &operator=(const RangedIntCustomizationVariable &);

    RangedIntCustomizationVariable *m_dependentVariable;   // +8
    bool                            m_isDependentVariable; // +0xc
};

SWG_ORIGINAL_LAYOUT(sizeof(RangedIntCustomizationVariable) == 0x10, "RangedIntCustomizationVariable is 0x10 bytes");

#endif
