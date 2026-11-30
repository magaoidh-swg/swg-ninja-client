// RangedIntCustomizationVariable.cpp -- see RangedIntCustomizationVariable.h.
#include "RangedIntCustomizationVariable.h"
#include "CustomizationData.h"
#include "Fatal.h"
#include "Ftol.h"

// x87 precision: the retail client runs the FPU at 24 bit precision (FloatingPointUnit::install: cw = (cw & 0xf0ff) | 0x3f, restored every
// frame by FloatingPointUnit::update), so the fmul of setNormalizedFloatValue and the fdiv of getNormalizedFloatValue round to float.  The reconstruction (SSE2 code) models
// that with one rounding to float of a product / quotient evaluated in double (exact product for |range| < 2^29; a double quotient of two
// float-representable operands rounds to the same float as the 24 bit fdiv); the original code of both functions, run at
// PC_24, gives the same results.

RangedIntCustomizationVariable::RangedIntCustomizationVariable()
    : CustomizationVariable(),
      m_dependentVariable(nullptr),
      m_isDependentVariable(false)
{
}

// mov al,1; ret
bool RangedIntCustomizationVariable::doesVariablePersist() const
{
    return true;
}

// one byte when [min, max) fits [0,254] x [1,256], else two bytes (signed 16 bit).
int RangedIntCustomizationVariable::getPersistedDataByteCount() const
{
    int minInclusive = 0;
    int maxExclusive = 0;
    getRange(minInclusive, maxExclusive);
    if (minInclusive < 0 || minInclusive > 0xfe || maxExclusive < 1 || maxExclusive > 0x100)
        return 2;
    return 1;
}

void RangedIntCustomizationVariable::saveToByteVector(ByteVector &data) const
{
    const int byteCount = getPersistedDataByteCount();
    if (byteCount == 1)
    {
        data.push_back(static_cast<uint8_t>(getValue()));
    }
    else if (byteCount == 2)
    {
        const uint32_t value = static_cast<uint16_t>(static_cast<int16_t>(getValue()));
        data.push_back(static_cast<uint8_t>(value & 0xff));          // low byte first
        data.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
    }
    else
        Fatal("saveToByteVector(): failed, unsupported byte count [%d] specified, should be 1 or 2.", byteCount);
}

bool RangedIntCustomizationVariable::restoreFromByteVector(ByteVector const &data, int startIndex, int length)
{
    if (startIndex < 0)
    {
        Warning("restoreFromByteVector(): invalid startIndex [%d]", startIndex);
        return false;
    }
    const int size = static_cast<int>(data.size());
    if (length == 1)
    {
        if (size <= startIndex)
        {
            Warning("restoreFromByteVector(): attempting to restore unsigned byte int but not enough data.");
            return false;
        }
        setValue(static_cast<int>(data[static_cast<size_t>(startIndex)]));
        return true;
    }
    if (length != 2)
    {
        Fatal("saveToByteVector(): failed, unsupported length [%d] specified, should be 1 or 2.", length);
        return true;   // the original returns 1 after Fatal
    }
    if (size <= startIndex + 1)
    {
        Warning("restoreFromByteVector(): attempting to restore short signed int but not enough data.");
        return false;
    }
    const unsigned low = data[static_cast<size_t>(startIndex)];
    const unsigned high = data[static_cast<size_t>(startIndex) + 1];
    setValue(static_cast<int>(static_cast<int16_t>(static_cast<uint16_t>((high << 8) | low))));
    return true;
}

// fild range; fst dword [rangeAsFloat]; fcomp 0.0 -- range <= 0 returns 0.0; then fild (value - low); fdiv dword [rangeAsFloat]
// (24 bit precision: rounded to float), clamped to [0, 1]; the result is returned in ST0.
float RangedIntCustomizationVariable::getNormalizedFloatValue() const
{
    int low = 0;
    int high = 0;
    getRange(low, high);
    const int range = high - low;
    if (range <= 0)
        return 0.0f;
    const float rangeAsFloat = static_cast<float>(range);
    const float normalized = static_cast<float>(static_cast<double>(getValue() - low) / static_cast<double>(rangeAsFloat));
    if (normalized < 0.0f)
        return 0.0f;
    if (1.0f < normalized)
        return 1.0f;
    return normalized;
}

// setValue(min(low + __ftol(range * value), high - 1)); fild range; fmul dword [value] (24 bit precision: rounded to float)
// __ftol (truncation, low 32 bits of the 64 bit fistp)
void RangedIntCustomizationVariable::setNormalizedFloatValue(float value)
{
    int low = 0;
    int high = 0;
    getRange(low, high);
    const int range = high - low;
    const float product = static_cast<float>(static_cast<double>(range) * static_cast<double>(value));
    const int scaled = static_cast<int>(static_cast<uint32_t>(SharedMath::ftolLow32(static_cast<double>(product))) + static_cast<uint32_t>(low));   // the 32-bit addition wraps, as in the original
    const int top = high - 1;
    setValue(top < scaled ? top : scaled);
}

int RangedIntCustomizationVariable::getRangeSize() const
{
    int low = 0;
    int high = 0;
    getRange(low, high);
    return high - low;
}

void RangedIntCustomizationVariable::setDependentVariable(const std::string &variablePathName)
{
    if (getOwner())
    {
        CustomizationVariable *const variable = getOwner()->findVariable(variablePathName);
        if (variable)
        {
            RangedIntCustomizationVariable *const dependent = static_cast<RangedIntCustomizationVariable *>(variable);
            m_dependentVariable = dependent;
            dependent->setIsDependentVariable(true);
        }
    }
}

void RangedIntCustomizationVariable::setValue(int value)
{
    if (m_dependentVariable)
        m_dependentVariable->setValue(value);
}
