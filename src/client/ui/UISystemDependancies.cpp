// UISystemDependancies.cpp -- see UISystemDependancies.h.
#include "UISystemDependancies.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

namespace
{
    bool s_timerPeriodHeld = false;

    // the object at (one byte, no data: the constructor and the destructor are all there is)
    struct TimerPeriod
    {
        TimerPeriod()
        {
#if defined(_WIN32)
            s_timerPeriodHeld = timeBeginPeriod(UISystemDependancies::kTimerPeriodMilliseconds) == TIMERR_NOERROR;
#endif
        }
        ~TimerPeriod()                                               // registered with atexit by the initialiser: unconditional
        {
#if defined(_WIN32)
            timeEndPeriod(UISystemDependancies::kTimerPeriodMilliseconds);
#endif
            s_timerPeriodHeld = false;
        }
    };

    TimerPeriod s_timerPeriod;                                       // constructed by the static initialiser
}

bool UISystemDependancies::isTimerPeriodHeld() { return s_timerPeriodHeld; }

// UIManager.cpp asks the linker for this symbol so that the file (and the static object) is part of every program that has a UIManager, as the object is part of
// the original image
extern "C" const int swgUiSystemDependanciesLinked = 1;
