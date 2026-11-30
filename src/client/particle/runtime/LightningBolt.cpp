// LightningBolt.cpp -- see LightningBolt.h.  Float arithmetic follows the x87 code (24 bit precision control).
#include "LightningBolt.h"

#include "CatmullRomSpline.h"
#include "ParticleMath.h"
#include "Random.h"

#include <cmath>

LightningBolt::LightningBolt()
: m_type(0)
, m_time(0.0f)
, m_field08(0.5f)
, m_period(1.0f)
, m_loopCount(0)
, m_percent(0.0f)
, m_points()
, m_waveX()
, m_waveY()
, m_waveZ()
{
    randomize();
}

LightningBolt::~LightningBolt() {}

// a random waveform of `pointCount` control points: the two end points (percent 0 and 1) and then random percents, all values in [-1, 1)
void LightningBolt::randomizeWaveForm(WaveForm &waveForm, int pointCount)
{
    waveForm.clear();
    // fild r ; fmul 2^-30 ; fsub 1.0 : one rounding per operation
    {
        const int r = Random::random();
        const float value = static_cast<float>(static_cast<double>(r) * static_cast<double>(9.313225746154785e-10f)) - 1.0f;
        waveForm.insert(WaveFormControlPoint(0.0f, value, 0.0f, 0.0f));
    }
    {
        const int r = Random::random();
        const float value = static_cast<float>(static_cast<double>(r) * static_cast<double>(9.313225746154785e-10f)) - 1.0f;
        waveForm.insert(WaveFormControlPoint(1.0f, value, 0.0f, 0.0f));
    }
    while (waveForm.getControlPointCount() < pointCount)
    {
        const int r1 = Random::random();
        const int r2 = Random::random();
        const float percent = static_cast<float>(static_cast<double>(r1) * static_cast<double>(ParticleMath::kRandomScale));
        const float value = static_cast<float>(static_cast<double>(r2) * static_cast<double>(9.313225746154785e-10f)) - 1.0f;
        waveForm.insert(WaveFormControlPoint(percent, value, 0.0f, 0.0f));
    }
}

void LightningBolt::randomize()
{
    randomizeWaveForm(m_waveX, 0x14);
    randomizeWaveForm(m_waveY, 0x14);
    randomizeWaveForm(m_waveZ, 0x14);

    WaveFormControlPointIter iterX;
    WaveFormControlPointIter iterY;
    WaveFormControlPointIter iterZ;
    iterX.reset(static_cast<const WaveForm &>(m_waveX).getIteratorBegin());
    iterY.reset(static_cast<const WaveForm &>(m_waveY).getIteratorBegin());
    iterZ.reset(static_cast<const WaveForm &>(m_waveZ).getIteratorBegin());

    for (int i = 0; i < 100; ++i)
    {
        const float percent = static_cast<float>(static_cast<double>(i) * static_cast<double>(0.010101010091602802));
        const float x = m_waveX.getValue(iterX, percent);
        const float y = m_waveY.getValue(iterY, percent);
        const float z = m_waveZ.getValue(iterZ, percent);
        m_points[i] = Vector(x, y, z);
    }
}

// a Catmull-Rom curve from `start` to `end` whose outer control points hang below the end points by |end - start| * 4 * arc
Vector LightningBolt::getCurvePoint(const Vector &start, const Vector &end, float t, float arc)
{
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    const float dz = end.z - start.z;
    const float length = (static_cast<float>(std::sqrt(static_cast<double>((dz * dz + dy * dy) + dx * dx))) * 4.0f) * arc;

    const Vector c1(start.x, start.y - length, start.z);
    const Vector c2(start.x, start.y, start.z);
    const Vector c3(end.x, end.y, end.z);
    const Vector c4(end.x, end.y - length, end.z);

    if (0.0f <= t)
    {
        if (1.0f < t)
            t = 1.0f;
    }
    else
        t = 0.0f;

    Vector result(0.0f, 0.0f, 0.0f);
    CatmullRomSpline::getCatmullRomSplinePoint3d(c1, c2, c3, c4, t, result);
    return result;
}

const Vector &LightningBolt::getPoint(int index) const
{
    unsigned last = static_cast<unsigned>(getNumberOfPoints()) - 1u;
    unsigned i = static_cast<unsigned>(index);
    if (i > last)
        i = last;
    return m_points[i];
}

void LightningBolt::calculatePercent()
{
    if (m_period <= 0.0f)
    {
        m_percent = 0.0f;
        return;
    }
    float percent = m_time / m_period;
    if (percent < 0.0f)
    {
        m_percent = 0.0f;
        return;
    }
    if (1.0f < percent)
        percent = 1.0f;
    m_percent = percent;
}

void LightningBolt::alter(float deltaTime)
{
    if (m_period <= m_time)
    {
        ++m_loopCount;
        m_time = m_time - m_period;
    }
    float time = deltaTime + m_time;
    if (time < 0.0f)
    {
        m_time = 0.0f;
        calculatePercent();
        return;
    }
    if (m_period < time)
        time = m_period;
    m_time = time;
    calculatePercent();
}
