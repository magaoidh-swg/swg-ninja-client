// PaletteColorCustomizationVariable.h -- ranged int whose value indexes a PaletteArgb; the range is [0, palette entry count).
//
#ifndef SWG_SHARED_CUSTOMIZATIONDATA_PALETTECOLORCUSTOMIZATIONVARIABLE_H
#define SWG_SHARED_CUSTOMIZATIONDATA_PALETTECOLORCUSTOMIZATIONVARIABLE_H

#include "RangedIntCustomizationVariable.h"
#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PaletteArgb;
class PackedArgb;

class PaletteColorCustomizationVariable : public RangedIntCustomizationVariable
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t, void *p) { return p; }
    static void operator delete(void *p);
    static void operator delete(void *, void *) {}

    PaletteColorCustomizationVariable(const PaletteArgb *palette, int selectedIndex);
    virtual ~PaletteColorCustomizationVariable();

    virtual int  getValue() const;
    virtual void setValue(int value);
    virtual void getRange(int &minRangeInclusive, int &maxRangeExclusive) const;
    virtual void writeObjectTemplateExportString(const std::string &variablePathName, ObjectTemplateCustomizationDataWriter &writer) const;

    const PackedArgb &getValueAsColor() const;
    const PaletteArgb *fetchPalette() const;
    void setClosestColor(const PackedArgb &targetColor);

private:
    const PaletteArgb *m_palette;   // +0x10
    int                m_paletteIndex;   // +0x14
};

SWG_ORIGINAL_LAYOUT(sizeof(PaletteColorCustomizationVariable) == 0x18, "PaletteColorCustomizationVariable is 0x18 bytes");

#endif
