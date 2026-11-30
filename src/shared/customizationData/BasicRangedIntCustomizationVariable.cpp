// BasicRangedIntCustomizationVariable.cpp -- see BasicRangedIntCustomizationVariable.h.
#include "BasicRangedIntCustomizationVariable.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
}

void BasicRangedIntCustomizationVariable::install()
{
    s_memoryBlockManager = new MemoryBlockManager("BasicRangedIntCustomizationVariable memoryBlockManager", true, memoryBlockElementSize<BasicRangedIntCustomizationVariable>(0x1c), 0, 0, 0);
    ExitChain::add(&BasicRangedIntCustomizationVariable::remove, "BasicRangedIntCustomizationVariable::remove", 0, false);
}

void BasicRangedIntCustomizationVariable::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool BasicRangedIntCustomizationVariable::isInstalled() { return s_memoryBlockManager != nullptr; }

void *BasicRangedIntCustomizationVariable::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("BasicRangedIntCustomizationVariable::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void BasicRangedIntCustomizationVariable::operator delete(void *p)
{
    if (p)
        s_memoryBlockManager->free(p);
}

// the arguments come in the order (min, value, max); stores value@+0x10, min@+0x14, max@+0x18
BasicRangedIntCustomizationVariable::BasicRangedIntCustomizationVariable(int minRangeInclusive, int value, int maxRangeExclusive)
    : RangedIntCustomizationVariable(),
      m_value(value),
      m_minRangeInclusive(minRangeInclusive),
      m_maxRangeExclusive(maxRangeExclusive)
{
}

int BasicRangedIntCustomizationVariable::getValue() const
{
    return m_value;
}

// stores and signals only inside [min, max); the dependent forwarding runs in both cases.
void BasicRangedIntCustomizationVariable::setValue(int value)
{
    if (m_minRangeInclusive <= value && value < m_maxRangeExclusive)
    {
        m_value = value;
        signalVariableModified();
    }
    RangedIntCustomizationVariable::setValue(value);
}

void BasicRangedIntCustomizationVariable::getRange(int &minRangeInclusive, int &maxRangeExclusive) const
{
    minRangeInclusive = m_minRangeInclusive;
    maxRangeExclusive = m_maxRangeExclusive;
}

// ret 8, empty in the client
void BasicRangedIntCustomizationVariable::writeObjectTemplateExportString(const std::string &, ObjectTemplateCustomizationDataWriter &) const
{
}
