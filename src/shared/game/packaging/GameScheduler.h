// GameScheduler.h -- the process-wide game-time callback scheduler (60 ticks per second).
//
#ifndef SWG_SHARED_GAME_PACKAGING_GAMESCHEDULER_H
#define SWG_SHARED_GAME_PACKAGING_GAMESCHEDULER_H

#include "Scheduler.h"

class GameScheduler
{
public:
    typedef void (*Callback)(const void *context);

    static void install();
    static void addCallback(Callback callback, const void *context, float elapsedTime);
    static void alter(float elapsedTime);

    static bool isInstalled();
    static unsigned long getCurrentCount();                                         // diagnostic: the scheduler's current tick count (field +8)
    static void remove();                                                           // private in the original; the exit chain calls it
};

#endif
