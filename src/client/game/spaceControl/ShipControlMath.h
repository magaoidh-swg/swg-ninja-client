// ShipControlMath.h -- the pure floating point kernels of the ship controllers.  Every function reproduces the x87 instruction sequence of the original: each
// add / subtract / multiply / divide / square root is rounded to the precision the control word selects (the retail client runs at 24 bits; X87::Rounder models
// it), values that the original keeps in registers stay doubles here, values it stores to memory are rounded to float at the same points.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SHIPCONTROLMATH_H
#define SWG_CLIENT_GAME_SPACECONTROL_SHIPCONTROLMATH_H

#include "X87Precision.h"
#include "X87Instructions.h"   // the x87 idioms as ml64 routines on x64

#include <cmath>

namespace ShipControlMath
{
    inline double r(double v) { X87::Rounder rounder; return rounder(v); }

    // fpatan on the real FPU: atan2(y, x) of two values that sit in x87 registers (exact doubles holding 24 or 53 bit results); the result stays in the
    // extended register (returned as double).  The transcendental instruction is not affected by the precision control.
    inline double fpatan(double y, double x)
    {
        return X87::Instr::fpatan(y, x);   // fpatan itself (ml64)
    }

    // `value` is the stick position in [-1, 1], `exponent` the response exponent (1 = linear), `deadZone` the fraction of the travel that is ignored.
    inline double axisCurve(float value, float exponent, float deadZone)
    {
        // the dead zone is clamped to [0, 0.9]
        if (0.0f <= deadZone)
        {
            if (0.9f < deadZone)
                deadZone = 0.9f;
        }
        else
            deadZone = 0.0f;

        const double scale = r(1.0 / r(1.0 - deadZone));
        float shaped;
        if (value > 0.0f)
        {
            shaped = static_cast<float>(r(static_cast<double>(value) - deadZone));
            const float pick = (0.0f < shaped) ? shaped : 0.0f;
            shaped = static_cast<float>(r(scale * pick));
            if (exponent != 1.0f)
                return std::pow(static_cast<double>(shaped), static_cast<double>(exponent));
            return shaped;
        }
        shaped = static_cast<float>(r(static_cast<double>(value) + deadZone));
        const float pick = (shaped < 0.0f) ? shaped : 0.0f;
        shaped = static_cast<float>(r(scale * pick));
        if (exponent != 1.0f)
            return -std::pow(-static_cast<double>(shaped), static_cast<double>(exponent));
        return shaped;
    }

    // position = the current angle / distance, target = where to go, rate = the current rate, acceleration = the axis acceleration, maxRate = the
    // axis maximum.  Returns the stick position in [-1, 1].
    inline double axisCommand(float position, float target, float rate, float acceleration, float maxRate)
    {
        const double ratio = std::fabs(r(static_cast<double>(rate) / acceleration));
        const double sign = (rate <= 0.0f) ? -1.0 : 1.0;
        const double squared = r(ratio * ratio);
        const double signed_ = r(squared * sign);
        const double scaled = r(signed_ * acceleration);
        const double half = r(scaled * 0.5);
        const float stopPosition = static_cast<float>(r(half + position));

        double command = 0.0;
        if (stopPosition < target && position < target)
            command = maxRate;
        else if (stopPosition > target && position > target)
            command = -static_cast<double>(maxRate);

        const float proportional = static_cast<float>(r(r(static_cast<double>(target) - position) * 10.0));
        if (std::fabs(static_cast<double>(proportional)) < std::fabs(command))
            command = proportional;

        const double result = r(command / maxRate);
        if (result < -1.0)
            return -1.0;
        if (result > 1.0)
            return 1.0;
        return result;
    }

    // ShipController::getTransformSendSpeed: the magnitude of a velocity, ((y*y + x*x) + z*z) in the order of the x87 stack code
    inline float velocityMagnitude(const Vector &v)
    {
        const double ySquared = r(static_cast<double>(v.y) * v.y);
        const double xSquared = r(static_cast<double>(v.x) * v.x);
        const double sum = r(ySquared + xSquared);
        const double zSquared = r(static_cast<double>(v.z) * v.z);
        return static_cast<float>(r(std::sqrt(r(sum + zSquared))));
    }

    // ShipController::respondToCollision: the speed of the model velocity, ((y*y + z*z) + x*x)
    inline double collisionSpeed(const Vector &v)
    {
        const double ySquared = r(static_cast<double>(v.y) * v.y);
        const double zSquared = r(static_cast<double>(v.z) * v.z);
        const double sum = r(ySquared + zSquared);
        const double xSquared = r(static_cast<double>(v.x) * v.x);
        return r(std::sqrt(r(sum + xSquared)));
    }

    // PlayerShipController::doAutopilotRollLevel: `m` is the ship's object to world matrix (3 x 4).  The world up vector is rotated into the ship frame
    // (M^T * up, the z term first); (forward x local) gives the roll angle by fpatan.  Returns true when the ship is level (also for a degenerate vector, then
    // rollPosition is NOT written); rollPosition is the roll stick that closes the angle.
    inline bool rollLevel(const float (*m)[4], float rollRate, float rollAcceleration, float rollRateMaximum, float &rollPosition)
    {
        const double upX = 0.0;   // Vector::unitY
        const double upY = 1.0;
        const double upZ = 0.0;
        const float lz = static_cast<float>(r(r(r(upZ * m[2][2]) + r(upY * m[1][2])) + r(upX * m[0][2])));
        const float ly = static_cast<float>(r(r(r(upZ * m[2][1]) + r(upY * m[1][1])) + r(upX * m[0][1])));
        const float lx = static_cast<float>(r(r(r(upZ * m[2][0]) + r(upY * m[1][0])) + r(upX * m[0][0])));
        const double forwardX = 0.0;   // Vector::unitZ
        const double forwardY = 0.0;
        const double forwardZ = 1.0;
        const double cx = r(r(forwardZ * ly) - r(forwardY * lz));
        const double cy = r(r(forwardX * lz) - r(forwardZ * lx));
        const double cz = r(r(forwardY * lx) - r(forwardX * ly));
        const double magnitudeSquared = r(r(r(cz * cz) + r(cy * cy)) + r(cx * cx));
        const double epsilonSquared = r(static_cast<double>(1.0e-5f) * static_cast<double>(1.0e-5f));
        if (epsilonSquared >= magnitudeSquared)
            return true;
        const float rollAngle = static_cast<float>(-fpatan(cy, cx));
        rollPosition = static_cast<float>(axisCommand(rollAngle, 0.0f, rollRate, rollAcceleration, rollRateMaximum));
        return std::fabs(rollAngle) < 0.05f;
    }

    // PlayerShipController::doAutopilotTurnToHeading: the heading (world space) in the ship frame gives a yaw and a pitch error; the sticks close them.
    // Returns |yaw error| + |pitch error|.
    inline double turnToHeading(const float (*m)[4], const Vector &h, float pitchRate, float pitchAcceleration, float pitchRateMaximum, float yawRate, float yawAcceleration,
                                float yawRateMaximum, float &pitchPosition, float &yawPosition)
    {
        const float lz = static_cast<float>(r(r(r(static_cast<double>(m[1][2]) * h.y) + r(static_cast<double>(m[0][2]) * h.x)) + r(static_cast<double>(m[2][2]) * h.z)));
        const float ly = static_cast<float>(r(r(r(static_cast<double>(m[1][1]) * h.y) + r(static_cast<double>(m[0][1]) * h.x)) + r(static_cast<double>(m[2][1]) * h.z)));
        const float lx = static_cast<float>(r(r(r(static_cast<double>(m[1][0]) * h.y) + r(static_cast<double>(m[2][0]) * h.z)) + r(static_cast<double>(m[0][0]) * h.x)));
        const float yawAngle = static_cast<float>(fpatan(lx, lz));
        // fsqrt of (lz*lz + lx*lx) stays in the register for the second fpatan
        const double horizontal = r(std::sqrt(r(r(static_cast<double>(lz) * lz) + r(static_cast<double>(lx) * lx))));
        const float pitchAngle = static_cast<float>(fpatan(-static_cast<double>(ly), horizontal));
        pitchPosition = static_cast<float>(axisCommand(-pitchAngle, 0.0f, pitchRate, pitchAcceleration, pitchRateMaximum));
        yawPosition = static_cast<float>(axisCommand(-yawAngle, 0.0f, yawRate, yawAcceleration, yawRateMaximum));
        return r(static_cast<double>(std::fabs(yawAngle)) + std::fabs(pitchAngle));
    }

    // the sort: smallest, middle, largest of three non negative values with the three compare / swap passes of the compiled code, then
    // (middle * 0.34375 + smallest * 0.25) + largest   [case 3 target distance]  or  ((middle * 0.34375 + smallest * 0.25) + largest)  [follow-velocity]
    inline double approximateLength(float x, float y, float z)
    {
        float a = x;
        float b = y;
        float c = z;
        if (b < a)
        {
            const float t = a;
            a = b;
            b = t;
        }
        if (c < a)
        {
            const float t = a;
            a = c;
            c = t;
        }
        if (c < b)
        {
            const float t = b;
            b = c;
            c = t;
        }
        // a <= b <= c
        const double sum = r(r(static_cast<double>(b) * 0.34375) + r(static_cast<double>(a) * 0.25));
        return r(static_cast<double>(c) + sum);
    }
}

#endif
