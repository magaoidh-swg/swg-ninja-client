// GameScheduler.cpp -- see GameScheduler.h.
#include "GameScheduler.h"

#include "ExitChain.h"
#include "Ftol.h"
#include "X87Precision.h"

#include <cstdint>
#include <memory>

namespace
{
    Scheduler *s_scheduler = nullptr;
    bool       s_installed = false;

    void removeAtExit() { GameScheduler::remove(); }

    // The original multiplies the two floats on the x87 and calls _ftol: the product is exact in a double, but the x87 result is rounded to
    // the precision control first -- 24 bits in the retail client (FloatingPointUnit::install), so e.g. 0.28333333f * 60 is 17.0 and
    // not 16.99999988 -- then _ftol truncates toward zero into a 64-bit integer of which the caller uses the low dword (SharedMath::ftolLow32)
    int32_t ticksFor(float seconds, float ticksPerSecond)
    {
        const X87::Rounder round;
        return SharedMath::ftolLow32(round(static_cast<double>(seconds) * static_cast<double>(ticksPerSecond)));
    }
}

void GameScheduler::install()
{
    s_scheduler = new Scheduler();
    s_installed = true;
    ExitChain::add(removeAtExit, "GameScheduler", 0, false);
}

void GameScheduler::remove()
{
    delete s_scheduler;
    s_scheduler = nullptr;
    s_installed = false;
}

bool GameScheduler::isInstalled() { return s_installed; }

unsigned long GameScheduler::getCurrentCount() { return s_scheduler ? s_scheduler->getCurrentCount() : 0; }

void GameScheduler::addCallback(Callback callback, const void *context, float elapsedTime)
{
    s_scheduler->setCallback(callback, context, static_cast<unsigned long>(ticksFor(elapsedTime, 60.0f)));
}

void GameScheduler::alter(float elapsedTime)
{
    // the original subtracts the truncated (elapsedTime * -60.0f) from the count: count - (-trunc(elapsed * 60)) in 32-bit arithmetic
    const unsigned long ticks = static_cast<unsigned long>(ticksFor(elapsedTime, -60.0f));
    s_scheduler->update(s_scheduler->getCurrentCount() - ticks);
}
