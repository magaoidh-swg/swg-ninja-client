// Clock.h -- frame timing (QueryPerformanceCounter based).
#ifndef SWG_FOUNDATION_CLOCK_H
#define SWG_FOUNDATION_CLOCK_H

#include <cstdint>

class Clock
{
public:
    struct Platform
    {
        bool (*queryFrequency)(int64_t *frequency);
        bool (*queryCounter)(int64_t *counter);
        void (*sleepMs)(unsigned milliseconds);
    };
    static const Platform &getWin32Platform();
    static void setPlatform(const Platform *platform);   // nullptr -> Win32

    static void install(bool usesSleep, bool usesRecalibrationThread);
    static void remove();
    static void update();
    static float frameTime();
    static float invFrameTime();
    static void setFrameRateLimit(float framesPerSecond);
    static float getFrameRateLimit();
    static void setMinFrameRate(float framesPerSecond);
    static float getMaxFrameTime();
    static void limitFrameRate();
    static int64_t timeMs();
    static int64_t timeSeconds();
    static int64_t lastFrameTimeMs();
    static int getTimeZoneSeconds();
    static float getFrequency();
    static int  getStartTimeSeconds();
    static bool isInstalled();
};

#endif
