// FloatingPointUnit.h -- x87 control-word bookkeeping from the Os install path.
#ifndef SWG_FOUNDATION_FLOATINGPOINTUNIT_H
#define SWG_FOUNDATION_FLOATINGPOINTUNIT_H

#include <cstdint>

class FloatingPointUnit
{
public:
    enum Exception { E_precision = 0, E_underflow, E_overflow, E_zeroDivide, E_denormal, E_invalid };

    // `currentControlWord` is injectable for tests; install() with no argument reads the hardware word.
    static void install();
    static void installFromControlWord(uint16_t currentControlWord);
    static void update();
    static uint16_t getControlWord();
    static void setHardwareControlWord(uint16_t controlWord);
    static void setHardwareApplyEnabled(bool enabled);

    static uint16_t getSavedControlWord();
    static int  getUpdateCount();
    static void setPrecision(int mode);
    static void setRounding(int mode);
    static void setException(int which, bool enabled);
    static bool getExceptionEnabled(int which);
    static int  getPrecisionMode();
    static int  getRoundingMode();
};

#endif
