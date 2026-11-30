// WeatherManager
// WeatherManager.h -- the wind of the planet: a normalized direction (set by the server / terrain), a scale, and the callbacks that are told about every change.
//
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_WEATHERMANAGER_H
#define SWG_CLIENT_ENVIRONMENT_SKY_WEATHERMANAGER_H

#include "Vector.h"

class WeatherManager
{
public:
    typedef void (*WeatherChangedFunction)(const Vector &velocity_w);

    static void addWeatherChangedFunction(WeatherChangedFunction function);
    static void removeWeatherChangedFunction(WeatherChangedFunction function);
    static void setWindScale(float windScale);
    static void setNormalizedWindVelocity_w(const Vector &normalizedWindVelocity_w);
    static Vector getScaledWindVelocity_w();
    static int getNumberOfFunctions();                                               // reconstruction access
    static void reset();                                                             // reconstruction support: the state of the static initialisers

private:
    WeatherManager();
    static void weatherChanged();
};

#endif
