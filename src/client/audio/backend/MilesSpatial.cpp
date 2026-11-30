// MilesSpatial.cpp -- see MilesSpatial.h.
#include "MilesSpatial.h"

#include <cmath>
#include <emmintrin.h>

namespace MilesBackend
{
    namespace
    {
        const double cms_pi = 3.14159265358979323846;
        const double cms_outputRate = 22050.0;           // the rate the occlusion cut-off is defined at (the client's driver rate)

        double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

        // The correctly rounded double square root (SSE2 sqrtsd) in every build.  std::sqrt is not used: the x86 Debug build calls the C runtime's
        // sqrt, which rounds to the x87 precision control, and at 24 bits (the client's control word after Direct3D's set-up) the distance and the
        // filter's Q then give other levels than x86 Release and x64 (which compute sqrtsd).
        double ieeeSqrt(double x) { return _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(x))); }

        // cos / sin of 0 <= x <= pi by their Taylor series, evaluated in a fixed order with IEEE double operations only: the same bits on x86 and
        // x64.  The C runtimes' cos / sin differ in the last bit between the two builds, and the filter's floored recursion turns such a bit into
        // a different stall (DC levels of 16383 on x64 where x86 has 16384).  15 terms: the last is below
        // 1e-17 at pi.
        double seriesCos(double x)
        {
            const double x2 = x * x;
            double term = 1.0, sum = 1.0;
            for (int n = 1; n <= 15; ++n)
            {
                term *= -x2 / ((2.0 * n - 1.0) * (2.0 * n));
                sum += term;
            }
            return sum;
        }
        double seriesSin(double x)
        {
            const double x2 = x * x;
            double term = x, sum = x;
            for (int n = 1; n <= 15; ++n)
            {
                term *= -x2 / ((2.0 * n) * (2.0 * n + 1.0));
                sum += term;
            }
            return sum;
        }
    }

    int32_t levelToGain(double level)
    {
        const double g = std::nearbyint(level * 2048.0);
        if (g > 2147483647.0) return 2147483647;
        if (g < -2147483647.0) return -2147483647;
        return static_cast<int32_t>(g);
    }

    ChannelLevels fast2dPan(const Listener3d &listener, const double d[3])
    {
        // right = up x forward (left-handed: forward +z, up +y gives +x), normalised; the lateral component of the normalised direction
        const double f[3] = { listener.forward[0], listener.forward[1], listener.forward[2] };
        const double u[3] = { listener.up[0], listener.up[1], listener.up[2] };
        const double r[3] = { u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0] };
        const double rightLength = ieeeSqrt(dot(r, r));
        const double distance = ieeeSqrt(dot(d, d));
        double s = 0.0;
        if (distance > 0.0 && rightLength > 0.0)
            s = dot(d, r) / (distance * rightLength);
        if (s > 1.0) s = 1.0;
        if (s < -1.0) s = -1.0;
        const bool front = dot(d, f) >= 0.0;
        const double t = (std::asin(std::fabs(s)) * 180.0 / cms_pi) / 90.0;
        double nearLevel, farLevel;
        if (front)
        {
            nearLevel = 0.5 + t / 2.0;
            farLevel = 0.5 - t / 2.0;
        }
        else
        {
            farLevel = 0.375 * (1.0 - t);
            nearLevel = 0.75 - farLevel;
        }
        ChannelLevels c;
        if (s >= 0.0)
        {
            c.left = farLevel;
            c.right = nearLevel;
        }
        else
        {
            c.left = nearLevel;
            c.right = farLevel;
        }
        return c;
    }

    ChannelLevels fast2dLevels(const Listener3d &listener, const Emitter3d &e)
    {
        const double d[3] = { static_cast<double>(e.position[0]) - listener.position[0], static_cast<double>(e.position[1]) - listener.position[1],
                              static_cast<double>(e.position[2]) - listener.position[2] };
        ChannelLevels c = fast2dPan(listener, d);
        double v = e.volume;
        if (!(v > 0.0)) v = 0.0;                         // (NaN too)
        if (v > 1.0) v = 1.0;
        double gain = std::pow(v, 5.0 / 3.0) * (1.0 - static_cast<double>(e.obstruction));
        const double distance = ieeeSqrt(dot(d, d));
        const double minDistance = e.minDistance, maxDistance = e.maxDistance;
        const double cutOff = maxDistance > minDistance ? maxDistance : minDistance;
        if (distance > cutOff)
            gain = 0.0;
        else if (e.rolloff != 0.0f && distance > minDistance)
            gain *= minDistance / (minDistance + static_cast<double>(e.rolloff) * (distance - minDistance));
        c.left *= gain;
        c.right *= gain;
        return c;
    }

    // ------------------------------------------------------------------------------------------------ the occlusion low-pass
    double OcclusionFilter::cutoffHz(float occlusion)
    {
        // fitted on the impulse responses of 7 amounts (0.125 .. 0.95): 110.25 Hz + half the band times (1 - o), i.e. 0.005 + (1 - o) / 2 of
        // the 22050 Hz rate; SNR of the responses 42 (o = 0.95) to 80 dB, against 34 .. 56 dB for an offset of 100 Hz
        return cms_outputRate * (0.005 + 0.5 * (1.0 - static_cast<double>(occlusion)));
    }

    void OcclusionFilter::setOcclusion(float occlusion)
    {
        double f0 = cutoffHz(occlusion);
        if (f0 < 1.0) f0 = 1.0;                         // an amount above 1.99 (the client clamps to 0 .. 1): the lowest cut-off, still a low-pass
        m_active = f0 < cms_outputRate / 2.0;
        if (!m_active)
        {
            m_b0 = 1.0;
            m_a1 = 0.0;
            m_a2 = 0.0;
            return;
        }
        const double w0 = 2.0 * cms_pi * f0 / cms_outputRate;
        const double cw = seriesCos(w0);
        const double alpha = seriesSin(w0) / (2.0 * ieeeSqrt(0.5));
        const double a0 = 1.0 + alpha;
        m_b0 = (1.0 - cw) / 2.0 / a0;
        m_a1 = -2.0 * cw / a0;
        m_a2 = (1.0 - alpha) / a0;
    }

    void OcclusionFilter::clearState()
    {
        for (int c = 0; c < 2; ++c) { m_x1[c] = m_x2[c] = m_y1[c] = m_y2[c] = 0; }
    }

    void OcclusionFilter::process(int16_t *frame, int channels)
    {
        if (!m_active)
            return;
        for (int c = 0; c < channels && c < 2; ++c)
        {
            const int32_t x0 = frame[c];
            const double v = m_b0 * (static_cast<double>(x0) + 2.0 * m_x1[c] + m_x2[c]) - m_a1 * m_y1[c] - m_a2 * m_y2[c];
            double y = std::floor(v);
            if (y > 32767.0) y = 32767.0;
            if (y < -32768.0) y = -32768.0;
            const int32_t yi = static_cast<int32_t>(y);
            m_x2[c] = m_x1[c];
            m_x1[c] = x0;
            m_y2[c] = m_y1[c];
            m_y1[c] = yi;
            frame[c] = static_cast<int16_t>(yi);
        }
    }
}
