// MissionLocationMath.h -- the distance (whole metres) and the compass direction from the player to a mission location, as the mission terminal screens compute them.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_MISSIONLOCATIONMATH_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_MISSIONLOCATIONMATH_H

#include "Vector.h"
#include "X87Precision.h"

#include <cmath>

namespace MissionLocationMath
{
    // __ftol: the truncated value, low 32 bits (a NaN or an out of range value gives the integer indefinite, whose low dword is 0)
    inline int ftolTruncate(double v)
    {
        if (!(v > -9223372036854775809.0 && v < 9223372036854775808.0))
            return 0;
        return static_cast<int>(static_cast<unsigned int>(static_cast<unsigned long long>(static_cast<long long>(v)) & 0xffffffffull));
    }

    // trunc(sqrt(|player - location|^2)) as the screens print it
    inline int distanceBetween(const Vector &player, const Vector &location)
    {
        const X87::Rounder r;
        const double dx = r(static_cast<double>(player.x) - static_cast<double>(location.x));
        const double dy = r(static_cast<double>(player.y) - static_cast<double>(location.y));
        const double dz = r(static_cast<double>(player.z) - static_cast<double>(location.z));
        const double squared = r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));                 // the squares are summed z first
        const double root = r.pc24() ? X87::sqrt24(squared) : std::sqrt(squared);           // fsqrt
        return ftolTruncate(std::fabs(root));
    }

    // the compass point of `location` seen from `player`: "N" .. "NW"
    inline const char *cardinalDirection(const Vector &player, const Vector &location)
    {
        const X87::Rounder r;
        const float x = static_cast<float>(location.x - player.x);                         // Vector(location - player): rounded floats
        const float z = static_cast<float>(location.z - player.z);
        const float theta = static_cast<float>(std::atan2(static_cast<double>(x), static_cast<double>(z)));   // stored as a float
        const double pi = 3.1415927410125732;                                              // the float
        const double t = theta;
        const double n1 = r(pi * -0.125), p1 = r(pi * 0.125);
        const double p3 = r(pi * 0.375), p5 = r(pi * 0.625), p7 = r(pi * 0.875);
        const double n3 = r(pi * -0.375), n5 = r(pi * -0.625), n7 = r(pi * -0.875);
        if (!(t <= n1 || p1 <= t))
            return "N";
        if (!(t <= p1 || p3 <= t))
            return "NE";
        if (!(t <= p3 || p5 <= t))
            return "E";
        if (!(t <= p5 || p7 <= t))
            return "SE";
        if (!(n1 <= t || t <= n3))
            return "NW";
        if (!(n3 <= t || t <= n5))
            return "W";
        if (!(n5 <= t || t <= n7))
            return "SW";
        return "S";
    }
}

#endif
