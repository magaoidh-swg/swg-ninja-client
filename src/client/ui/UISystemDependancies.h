// UISystemDependancies.h -- the Windows timer period the UI library holds for the whole process.
#ifndef SWG_UI_UISYSTEMDEPENDANCIES_H
#define SWG_UI_UISYSTEMDEPENDANCIES_H

namespace UISystemDependancies
{
    const unsigned kTimerPeriodMilliseconds = 10;              // push 0xa

    // true once the static object's constructor ran (timeBeginPeriod returned TIMERR_NOERROR) and until its destructor
    bool isTimerPeriodHeld();
}

#endif
