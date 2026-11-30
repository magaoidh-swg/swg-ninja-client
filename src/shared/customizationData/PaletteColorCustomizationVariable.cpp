// PaletteColorCustomizationVariable.cpp -- see PaletteColorCustomizationVariable.h.
#include "PaletteColorCustomizationVariable.h"
#include "Colors.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "PaletteArgb.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
}

void PaletteColorCustomizationVariable::install()
{
    s_memoryBlockManager = new MemoryBlockManager("PaletteColorCustomizationVariable memoryBlockManager", true, memoryBlockElementSize<PaletteColorCustomizationVariable>(0x18), 0, 0, 0);
    ExitChain::add(&PaletteColorCustomizationVariable::remove, "PaletteColorCustomizationVariable::remove", 0, false);
}

void PaletteColorCustomizationVariable::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool PaletteColorCustomizationVariable::isInstalled() { return s_memoryBlockManager != nullptr; }

void *PaletteColorCustomizationVariable::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("PaletteColorCustomizationVariable::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void PaletteColorCustomizationVariable::operator delete(void *p)
{
    if (p)
        s_memoryBlockManager->free(p);
}

PaletteColorCustomizationVariable::PaletteColorCustomizationVariable(const PaletteArgb *palette, int selectedIndex)
    : RangedIntCustomizationVariable(),
      m_palette(palette),
      m_paletteIndex(selectedIndex)
{
    m_palette->fetch();                                  // ++referenceCount
    const int entryCount = m_palette->getEntryCount();
    if (m_paletteIndex < 0 || entryCount <= m_paletteIndex)
        m_paletteIndex = entryCount - 1;                 // (the DEBUG_WARNING of the debug build is compiled out)
}

PaletteColorCustomizationVariable::~PaletteColorCustomizationVariable()
{
    m_palette->release();
}

int PaletteColorCustomizationVariable::getValue() const
{
    return m_paletteIndex;
}

void PaletteColorCustomizationVariable::setValue(int value)
{
    if (value >= 0 && value < m_palette->getEntryCount())
    {
        m_paletteIndex = value;
        signalVariableModified();
    }
    RangedIntCustomizationVariable::setValue(value);
}

void PaletteColorCustomizationVariable::getRange(int &minRangeInclusive, int &maxRangeExclusive) const
{
    minRangeInclusive = 0;
    maxRangeExclusive = m_palette->getEntryCount();
}

// ret 8, empty in the client
void PaletteColorCustomizationVariable::writeObjectTemplateExportString(const std::string &, ObjectTemplateCustomizationDataWriter &) const
{
}

const PackedArgb &PaletteColorCustomizationVariable::getValueAsColor() const
{
    if (!m_palette)
        return PackedArgb::solidMagenta;
    int index = m_paletteIndex;
    if (index < 0)
        return m_palette->getEntry(0);
    const int last = m_palette->getEntryCount() - 1;
    if (last < index)
        index = last;
    return m_palette->getEntry(index);
}

const PaletteArgb *PaletteColorCustomizationVariable::fetchPalette() const
{
    m_palette->fetch();
    return m_palette;
}

void PaletteColorCustomizationVariable::setClosestColor(const PackedArgb &targetColor)
{
    setValue(m_palette->findClosestMatch(targetColor));   // the closest palette entry, then the virtual setValue
}
