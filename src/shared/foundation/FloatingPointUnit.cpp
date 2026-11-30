// FloatingPointUnit.cpp -- see FloatingPointUnit.h.
#include "FloatingPointUnit.h"
#include "ConfigSharedFoundation.h"
#include "X87ControlWordShadow.h"
#if !defined(_M_IX86)
#include "X87Precision.h"   // the software x87 control word of x64
#endif

namespace
{
    uint16_t s_controlWord = 0;
    int      s_updateCount = 0;
    bool     s_exceptionEnabled[6] = { false, false, false, false, false, false };
    int      s_roundingMode = 0;
    int      s_precisionMode = 0;
    bool     s_applyEnabled = false;

    const uint16_t kMaskBits[6] = { 0x20, 0x10, 0x08, 0x04, 0x02, 0x01 };
}

uint16_t FloatingPointUnit::getControlWord()
{
#if defined(_M_IX86)
    uint16_t cw = 0;
    __asm { fnstcw cw }
    return cw;
#else
    // x64 code has no x87 word it computes with; the calling thread's software word stands for it (X87Precision.h)
    return X87::hardwareControlWord();
#endif
}

// New code ([ClientImprovements] fastFpuControl, X87ControlWordShadow.h): an fldcw of the word already in force is left out, and the main thread's
// shadow follows every set.  Off (the original's path): the fldcw is always made.
void FloatingPointUnit::setHardwareControlWord(uint16_t controlWord)
{
#if defined(_M_IX86)
    if (X87ControlWordShadow::skipRedundantSet(controlWord))
        return;
    __asm { fldcw controlWord }
    X87ControlWordShadow::noteSet();
#else
    // x64: the software word of the calling thread, with the shadow's bookkeeping of the fldcw above (its statistics count the sets on x64 too)
    if (X87ControlWordShadow::skipRedundantSet(controlWord))
        return;
    X87::setControlWord(controlWord);
    X87ControlWordShadow::noteSet();
#endif
}

void FloatingPointUnit::setHardwareApplyEnabled(bool enabled) { s_applyEnabled = enabled; }

static void applyIfEnabled()
{
    if (s_applyEnabled)
        FloatingPointUnit::setHardwareControlWord(s_controlWord);
}

void FloatingPointUnit::install() { installFromControlWord(getControlWord()); }

void FloatingPointUnit::installFromControlWord(uint16_t current)
{
    s_precisionMode = 0;
    s_roundingMode = 0;
    for (int i = 0; i < 6; ++i)
        s_exceptionEnabled[i] = false;

    s_controlWord = static_cast<uint16_t>((current & 0xf0ff) | 0x3f);
    const bool config[6] = {
        ConfigSharedFoundation::getFpuExceptionPrecision(), ConfigSharedFoundation::getFpuExceptionUnderflow(),
        ConfigSharedFoundation::getFpuExceptionOverflow(), ConfigSharedFoundation::getFpuExceptionZeroDivide(),
        ConfigSharedFoundation::getFpuExceptionDenormal(), ConfigSharedFoundation::getFpuExceptionInvalid()
    };
    for (int i = 0; i < 6; ++i)
    {
        if (config[i])
        {
            s_controlWord = static_cast<uint16_t>(s_controlWord & ~kMaskBits[i]);
            s_exceptionEnabled[i] = true;
        }
    }
    applyIfEnabled();
}

void FloatingPointUnit::update()
{
    if (s_applyEnabled && getControlWord() != s_controlWord)
        setHardwareControlWord(s_controlWord);
    ++s_updateCount;
}

uint16_t FloatingPointUnit::getSavedControlWord() { return s_controlWord; }
int FloatingPointUnit::getUpdateCount() { return s_updateCount; }

// uses the PREVIOUS mode to pick the bits, as the original does
void FloatingPointUnit::setPrecision(int mode)
{
    uint16_t bits = 0;
    if (s_precisionMode == 1)
        bits = 0x200;
    else if (s_precisionMode == 2)
        bits = 0x300;
    s_precisionMode = mode;
    s_controlWord = static_cast<uint16_t>((s_controlWord & 0xfcff) | bits);
    applyIfEnabled();
}

void FloatingPointUnit::setRounding(int mode)
{
    uint16_t bits = 0;
    switch (mode)
    {
    case 1: bits = 0xc00; break;
    case 2: bits = 0x400; break;
    case 3: bits = 0x800; break;
    default: break;
    }
    s_roundingMode = mode;
    s_controlWord = static_cast<uint16_t>((s_controlWord & 0xf3ff) | bits);
    applyIfEnabled();
}

void FloatingPointUnit::setException(int which, bool enabled)
{
    if (which < 0 || which > 5)
        return;
    s_exceptionEnabled[which] = enabled;
    if (!enabled)
        s_controlWord = static_cast<uint16_t>(s_controlWord | kMaskBits[which]);
    else
        s_controlWord = static_cast<uint16_t>(s_controlWord & ~kMaskBits[which]);
    applyIfEnabled();
}

bool FloatingPointUnit::getExceptionEnabled(int which) { return which >= 0 && which <= 5 && s_exceptionEnabled[which]; }
int FloatingPointUnit::getPrecisionMode() { return s_precisionMode; }
int FloatingPointUnit::getRoundingMode() { return s_roundingMode; }
