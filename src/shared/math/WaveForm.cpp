// WaveForm.cpp -- see WaveForm.h.
#include "WaveForm.h"
#include "CatmullRomSpline.h"
#include "Random.h"
#include "Iff.h"
#include "X87Precision.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace
{
    const float kValueMax = 10000.0f;     // 0x461c4000
    const float kValueMin = -10000.0f;    // 0xc61c4000
    const Tag TAG_WVFM = TAG_STR("WVFM");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");

    inline float f(double v) { return static_cast<float>(v); }
    // (float)random() * 4.656613e-10 in extended precision
    inline double randomUnitDouble() { return static_cast<double>(Random::random()) * 4.656613e-10f; }
}

// ---- WaveFormControlPoint -----------------------------------------------------------------------------------
// stores the four values and clamps the value to +/-10000
WaveFormControlPoint::WaveFormControlPoint(float percent, float value, float randomMax, float randomMin)
    : m_percent(percent), m_value(value), m_randomMax(randomMax), m_randomMin(randomMin)
{
    if (m_value < kValueMin)
        m_value = kValueMin;
    else if (kValueMax < m_value)
        m_value = kValueMax;
}

// ---- WaveFormControlPointIter -------------------------------------------------------------------------------
void WaveFormControlPointIter::reset(const ControlPointList::const_iterator &iter)
{
    m_iter = iter;
    m_initialPercent = f(randomUnitDouble());
}

// ---- WaveForm -----------------------------------------------------------------------------------------------
WaveForm::WaveForm()
    : m_controlPointList(), m_interpolationType(IT_linear), m_sampleType(ST_continuous),
      m_valueMax(kValueMax), m_valueMin(kValueMin), m_singleValue(false) {}

WaveForm::WaveForm(const WaveForm &rhs)
    : m_controlPointList(rhs.m_controlPointList), m_interpolationType(rhs.m_interpolationType),
      m_sampleType(rhs.m_sampleType), m_valueMax(rhs.m_valueMax), m_valueMin(rhs.m_valueMin),
      m_singleValue(rhs.m_singleValue) {}

WaveForm &WaveForm::operator=(const WaveForm &rhs)
{
    if (this != &rhs)
    {
        m_controlPointList = rhs.m_controlPointList;
        m_valueMax = rhs.m_valueMax;
        m_valueMin = rhs.m_valueMin;
        m_singleValue = rhs.m_singleValue;
        m_interpolationType = rhs.m_interpolationType;
        m_sampleType = rhs.m_sampleType;
    }
    return *this;
}

void WaveForm::calculateMinMax(float &max, float &min)
{
    max = m_controlPointList.begin()->getValue();
    min = m_controlPointList.begin()->getValue();
    for (ControlPointList::const_iterator it = m_controlPointList.begin(); it != m_controlPointList.end(); ++it)
    {
        const float valuePlusRandom = f(static_cast<double>(it->getValue()) + it->getRandomMax());
        const float valueMinusRandom = f(static_cast<double>(it->getValue()) - it->getRandomMin());
        if (m_valueMax < valuePlusRandom)
            max = m_valueMax;
        else if (max < valuePlusRandom)
            max = valuePlusRandom;
        if (valueMinusRandom < m_valueMin)
            min = m_valueMin;
        else if (valueMinusRandom < min)
            min = valueMinusRandom;
    }
    const float epsilon = 0.1f;
    const float spread = max - min;
    float foo = 0.0f;
    if (spread <= epsilon)
        foo = (epsilon - spread) * 0.5f;
    min = min - foo;
    max = foo + max;
    if (min < m_valueMin)
    {
        min = foo + min;
        max = foo + max;
    }
    else if (m_valueMax < max)
    {
        min = min - foo;
        max = max - foo;
    }
}

void WaveForm::copyControlPoints(const WaveForm &waveForm)
{
    m_interpolationType = waveForm.m_interpolationType;
    m_sampleType = waveForm.m_sampleType;
    clear();
    for (ControlPointList::const_iterator it = waveForm.m_controlPointList.begin(); it != waveForm.m_controlPointList.end(); ++it)
        insert(*it);
}

// clamp, then insert before the first point with a strictly greater percent (ties keep insertion order)
void WaveForm::insert(const WaveFormControlPoint &controlPoint)
{
    WaveFormControlPoint cp = controlPoint;
    clampValue(cp);
    for (ControlPointList::iterator it = m_controlPointList.begin(); it != m_controlPointList.end(); ++it)
    {
        if (cp.getPercent() < it->getPercent())
        {
            m_controlPointList.insert(it, cp);
            return;
        }
    }
    m_controlPointList.push_back(cp);
}

// list erase; the iterator is advanced to the element after the erased one
void WaveForm::remove(ControlPointList::iterator &iter) { iter = m_controlPointList.erase(iter); }

void WaveForm::setControlPoint(const ControlPointList::const_iterator &iter, const WaveFormControlPoint &controlPoint)
{
    for (ControlPointList::iterator it = m_controlPointList.begin(); it != m_controlPointList.end(); ++it)
    {
        if (ControlPointList::const_iterator(it) == iter)
        {
            *it = controlPoint;
            clampValue(*it);
            clampPercent(it);
            return;
        }
    }
}

void WaveForm::clampValue(WaveFormControlPoint &cp) const
{
    const float percent = cp.getPercent();
    float value = cp.getValue();
    float randomMax = cp.getRandomMax();
    float randomMin = cp.getRandomMin();
    // "test ah,0x41 / jne": only an ordered value > max is clamped to max (a NaN value is kept as is).
    if (m_valueMax < value)
        value = m_valueMax;
    else if (value < m_valueMin)
        value = m_valueMin;
    // fld randomMax / fadd value / fcomp max: the sum (and the difference below) stays in an x87 register.
    const X87::Rounder q;
    if (static_cast<double>(m_valueMax) < q(static_cast<double>(randomMax) + value))
        randomMax = f(q(static_cast<double>(m_valueMax) - value));
    if (q(static_cast<double>(value) - randomMin) < static_cast<double>(m_valueMin))
        randomMin = f(-q(static_cast<double>(m_valueMin) - value));
    cp = WaveFormControlPoint(percent, value, randomMax, randomMin);
}

// keep the percent between its neighbours; first point is pinned to 0, last to 1
void WaveForm::clampPercent(const ControlPointList::iterator &iter)
{
    float percent = iter->getPercent();
    ControlPointList::iterator prev = m_controlPointList.begin();
    ControlPointList::iterator next = m_controlPointList.begin();
    int index = 1;
    for (ControlPointList::iterator cur = m_controlPointList.begin(); cur != m_controlPointList.end(); ++cur)
    {
        if (cur == iter)
        {
            next = cur;
            ++next;
            break;
        }
        prev = cur;
        ++index;
    }
    if (iter == m_controlPointList.begin())
        percent = 0.0f;
    else if (percent < prev->getPercent())
        percent = prev->getPercent();
    if (index == static_cast<int>(m_controlPointList.size()))
        percent = 1.0f;
    else if (next != m_controlPointList.end() && next->getPercent() < percent)
        percent = next->getPercent();
    *iter = WaveFormControlPoint(percent, iter->getValue(), iter->getRandomMax(), iter->getRandomMin());
}

void WaveForm::clear()
{
    m_singleValue = false;
    m_controlPointList.clear();
}

// uses the CRT rand for the interpolation type and the point count, the global generator for values
void WaveForm::randomize(float maxValue, float minValue)
{
    clear();
    setInterpolationType((std::rand() % 2 == 0) ? IT_spline : IT_linear);
    const int r = std::rand();
    const int count = r % 7 + 2;
    const float delta = 1.0f / static_cast<float>(r % 7 + 3);
    insert(WaveFormControlPoint(0.0f, 0.0f, 0.0f, 0.0f));
    const float difference = maxValue - minValue;
    for (int i = 0; i < count; ++i)
    {
        const int n = Random::random();
        const float value = f(static_cast<double>(n) * difference * 4.656613e-10f + minValue);
        // fild i / fadd 1.0f / fmul delta / fmul 100.0f / __ftol (truncation of the 53-bit product), then
        // fild hundredths / fmul 0.01f (float constant) / fstp.
        const int hundredths = static_cast<int>((static_cast<double>(i) + 1.0) * delta * 100.0);
        const float percent = f(static_cast<double>(hundredths) * static_cast<double>(0.01f));
        insert(WaveFormControlPoint(percent, value, 0.0f, 0.0f));
    }
    insert(WaveFormControlPoint(1.0f, 0.0f, 0.0f, 0.0f));
}

float WaveForm::getValue(WaveFormControlPointIter &iter, float percent) const
{
    if (m_singleValue && !m_controlPointList.empty())
        return m_controlPointList.begin()->getValue();

    // DEVIATION: on an empty list the original reads the STLport list's sentinel node (an undefined value); only a
    // WaveForm that was never loaded or randomized is empty (e.g. a default-constructed LightningAppearanceTemplate). The reconstruction answers 0
    // instead of incrementing end() (a Debug build stops on that iterator).
    if (m_controlPointList.empty())
        return 0.0f;

    ControlPointList::const_iterator next = iter.m_iter;
    ++next;
    if (next != m_controlPointList.end())
    {
        float nextPercent = next->getPercent();
        while (nextPercent < percent)
        {
            ++iter.m_iter;
            ++next;
            if (next == m_controlPointList.end())      // guard: the original would read past the list here
            {
                --next;
                break;
            }
            nextPercent = next->getPercent();
        }
    }
    else
        next = iter.m_iter;

    const float previousPercent = iter.m_iter->getPercent();
    const float nextPercent = next->getPercent();
    const float previousValue = iter.m_iter->getValue();
    const float nextValue = next->getValue();
    double value = previousValue;

    // every x87 operation is rounded to the precision control (24 bits in the retail client, X87Precision.h): `r` models that for the double expressions
    const X87::Rounder r;
    const float span = f(r(static_cast<double>(nextPercent) - previousPercent));   // stored to a float
    if (span > 0.0f)
    {
        if (m_interpolationType == IT_linear)
        {
            // the interpolation parameter is never stored: it stays in an extended precision register
            double t = r(r(static_cast<double>(percent) - previousPercent) / span);
            if (t >= 0.0) { if (t > 1.0) t = 1.0; } else t = 0.0;
            const float valueDifference = f(r(r(static_cast<double>(nextValue) - previousValue) * t));
            const float randomMax = f(r(r(r(static_cast<double>(next->getRandomMax()) - iter.m_iter->getRandomMax()) * t) + iter.m_iter->getRandomMax()));
            const float randomMin = f(r(r(r(static_cast<double>(next->getRandomMin()) - iter.m_iter->getRandomMin()) * t) + iter.m_iter->getRandomMin()));
            if (m_sampleType == ST_initial)
            {
                value = r(r(r(static_cast<double>(valueDifference) - randomMin) + r(r(static_cast<double>(randomMin) + randomMax) * iter.m_initialPercent)) + previousValue);
            }
            else if (m_sampleType == ST_continuous)
            {
                const int n = Random::random();
                value = r(r(r(r(r(r(static_cast<double>(randomMax) - static_cast<double>(-randomMin)) * n) * 4.656613e-10f) + static_cast<double>(-randomMin)) + valueDifference) + previousValue);
            }
        }
        else if (m_interpolationType == IT_spline)
        {
            ControlPointList::const_iterator c1 = m_controlPointList.begin();
            ControlPointList::const_iterator c2 = m_controlPointList.begin();
            ControlPointList::const_iterator c3 = m_controlPointList.begin();
            ControlPointList::const_iterator c4 = m_controlPointList.begin();
            if (m_controlPointList.size() == 2)
            {
                ++c3;
                c4 = c3;
            }
            else
            {
                int index = 0;
                for (;;)
                {
                    ++c3;
                    c4 = c3;
                    ++c4;
                    if (c4 == m_controlPointList.end())
                        c4 = c3;
                    if (c2->getPercent() <= percent && percent <= c3->getPercent())
                        break;
                    ControlPointList::const_iterator after = c3;
                    ++after;
                    if (after == m_controlPointList.end())    // guard: percent beyond the last point
                        break;
                    ++c2;
                    if (index > 0)
                        ++c1;
                    ++index;
                }
            }
            const double difference = r(static_cast<double>(c3->getPercent()) - c2->getPercent());
            const float t = (difference > 0.0) ? f(r(r(static_cast<double>(percent) - c2->getPercent()) / difference)) : 0.0f;
            float resultX, maxY, minY;
            CatmullRomSpline::getCatmullRomSplinePoint(
                c1->getPercent(), f(r(static_cast<double>(c1->getValue()) + c1->getRandomMax())),
                c2->getPercent(), f(r(static_cast<double>(c2->getValue()) + c2->getRandomMax())),
                c3->getPercent(), f(r(static_cast<double>(c3->getValue()) + c3->getRandomMax())),
                c4->getPercent(), f(r(static_cast<double>(c4->getValue()) + c4->getRandomMax())), t, resultX, maxY);
            CatmullRomSpline::getCatmullRomSplinePoint(
                c1->getPercent(), f(r(static_cast<double>(c1->getValue()) - c1->getRandomMin())),
                c2->getPercent(), f(r(static_cast<double>(c2->getValue()) - c2->getRandomMin())),
                c3->getPercent(), f(r(static_cast<double>(c3->getValue()) - c3->getRandomMin())),
                c4->getPercent(), f(r(static_cast<double>(c4->getValue()) - c4->getRandomMin())), t, resultX, minY);
            if (maxY < minY)
                std::swap(maxY, minY);
            if (m_sampleType == ST_initial)
                value = r(r(r(static_cast<double>(maxY) - minY) * iter.m_initialPercent) + minY);
            else if (m_sampleType == ST_continuous)
            {
                const int n = Random::random();
                value = r(r(r(r(static_cast<double>(maxY) - minY) * n) * 4.656613e-10f) + minY);
            }
        }
    }

    if (value < m_valueMin)
        return m_valueMin;
    if (m_valueMax < value)
        return m_valueMax;
    return f(value);
}

void WaveForm::scaleAll(float percent)
{
    for (ControlPointList::iterator it = m_controlPointList.begin(); it != m_controlPointList.end(); ++it)
    {
        const float randomMin = f(static_cast<double>(it->getRandomMin()) * percent);
        const float randomMax = f(static_cast<double>(it->getRandomMax()) * percent);
        const float value = f(static_cast<double>(it->getValue()) * percent);
        *it = WaveFormControlPoint(it->getPercent(), value, randomMax, randomMin);
    }
}

void WaveForm::clampAll(float min, float max)
{
    setValueMin(min);
    setValueMax(max);
    for (ControlPointList::iterator it = m_controlPointList.begin(); it != m_controlPointList.end(); ++it)
        clampValue(*it);
}

// only meaningful for single-valued waveforms
bool WaveForm::isConstantValue(float val)
{
    if (!m_singleValue)
        return false;
    if (m_controlPointList.empty())
        return true;
    const WaveFormControlPoint &first = *m_controlPointList.begin();
    const double eps = 1e-05;
    return first.getValue() - eps <= val && val <= first.getValue() + eps &&
           first.getRandomMin() - eps <= 0.0 && 0.0 <= first.getRandomMin() + eps &&
           first.getRandomMax() - eps <= 0.0 && 0.0 <= first.getRandomMax() + eps;
}

// version 0000: interpolation, count, then (percent, value, randomMax, randomMin)
void WaveForm::load_0000(Iff &iff)
{
    m_controlPointList.clear();
    iff.enterChunk(TAG_0000);
    m_interpolationType = static_cast<InterpolationType>(iff.read_int32());
    const int count = iff.read_int32();
    for (int i = 0; i < count; ++i)
    {
        const float percent = iff.read_float();
        const float value = iff.read_float();
        const float randomMax = iff.read_float();
        const float randomMin = iff.read_float();
        insert(WaveFormControlPoint(percent, value, randomMax, randomMin));
    }
    iff.exitChunk();
}

// version 0001: adds the sample type
void WaveForm::load_0001(Iff &iff)
{
    m_controlPointList.clear();
    iff.enterChunk(TAG_0001);
    m_interpolationType = static_cast<InterpolationType>(iff.read_int32());
    m_sampleType = static_cast<SampleType>(iff.read_int32());
    const int count = iff.read_int32();
    for (int i = 0; i < count; ++i)
    {
        const float percent = iff.read_float();
        const float value = iff.read_float();
        const float randomMax = iff.read_float();
        const float randomMin = iff.read_float();
        insert(WaveFormControlPoint(percent, value, randomMax, randomMin));
    }
    iff.exitChunk();
}

// version 0002: adds valueMin/valueMax and swaps the order to randomMin, randomMax
void WaveForm::load_0002(Iff &iff)
{
    m_controlPointList.clear();
    iff.enterChunk(TAG_0002);
    m_interpolationType = static_cast<InterpolationType>(iff.read_int32());
    m_sampleType = static_cast<SampleType>(iff.read_int32());
    m_valueMin = iff.read_float();
    m_valueMax = iff.read_float();
    const int count = iff.read_int32();
    for (int i = 0; i < count; ++i)
    {
        const float percent = iff.read_float();
        const float value = iff.read_float();
        const float randomMin = iff.read_float();
        const float randomMax = iff.read_float();
        insert(WaveFormControlPoint(percent, value, randomMax, randomMin));
    }
    iff.exitChunk();
}

void WaveForm::load(Iff &iff)
{
    if (!iff.enterForm(TAG_WVFM))
        Fatal("WaveForm::load: expected FORM WVFM");
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else if (version == TAG_0002)
        load_0002(iff);
    else
        Fatal("Unsupported data version: %s", tagToString(version).c_str());
    iff.exitForm();

    // The waveform is "single valued" when every point has the same value and no random spread.
    m_singleValue = true;
    if (m_controlPointList.size() > 1)
    {
        const float first = m_controlPointList.begin()->getValue();
        ControlPointList::const_iterator it = m_controlPointList.begin();
        for (++it; it != m_controlPointList.end(); ++it)
        {
            if (it->getValue() != first || it->getRandomMin() != 0.0f || it->getRandomMax() != 0.0f)
            {
                m_singleValue = false;
                break;
            }
        }
    }
}

// The reconstruction's Iff is read-only, so the FORM is assembled directly.
void WaveForm::write(std::vector<uint8_t> &out) const
{
    std::vector<uint8_t> payload;
    auto put32 = [&payload](uint32_t v) { for (int i = 0; i < 4; ++i) payload.push_back(static_cast<uint8_t>(v >> (8 * i))); };
    auto putFloat = [&put32](float v) { uint32_t u; std::memcpy(&u, &v, 4); put32(u); };
    put32(static_cast<uint32_t>(m_interpolationType));
    put32(static_cast<uint32_t>(m_sampleType));
    putFloat(m_valueMin);
    putFloat(m_valueMax);
    put32(static_cast<uint32_t>(m_controlPointList.size()));
    for (ControlPointList::const_iterator it = m_controlPointList.begin(); it != m_controlPointList.end(); ++it)
    {
        putFloat(it->getPercent());
        putFloat(it->getValue());
        putFloat(it->getRandomMin());
        putFloat(it->getRandomMax());
    }
    auto beTag = [](std::vector<uint8_t> &v, uint32_t t) { for (int i = 3; i >= 0; --i) v.push_back(static_cast<uint8_t>(t >> (8 * i))); };
    out.clear();
    beTag(out, TAG_FORM);
    const uint32_t formSize = 4 + 8 + static_cast<uint32_t>(payload.size());   // 'WVFM' + chunk header + chunk data
    beTag(out, formSize);
    beTag(out, TAG_WVFM);
    beTag(out, TAG_0002);
    beTag(out, static_cast<uint32_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
}

// ---- WaveForm3D ---------------------------------------------------------------------------------------------
WaveForm3D::WaveForm3D() : m_xWaveForm(), m_yWaveForm(), m_zWaveForm(), m_xIterator(), m_yIterator(), m_zIterator(), m_isDirty(true) {}

void WaveForm3D::insert(float time, const Vector &p)
{
    m_xWaveForm.insert(WaveFormControlPoint(time, p.x, 0.0f, 0.0f));
    m_yWaveForm.insert(WaveFormControlPoint(time, p.y, 0.0f, 0.0f));
    m_zWaveForm.insert(WaveFormControlPoint(time, p.z, 0.0f, 0.0f));
    m_isDirty = true;
}

void WaveForm3D::getValue(float time, Vector &point, bool randomOrder)
{
    if (m_isDirty || randomOrder)
    {
        m_xIterator.reset(m_xWaveForm.getIteratorBegin());
        m_yIterator.reset(m_yWaveForm.getIteratorBegin());
        m_zIterator.reset(m_zWaveForm.getIteratorBegin());
        m_isDirty = false;
    }
    const float x = m_xWaveForm.getValue(m_xIterator, time);
    const float y = m_yWaveForm.getValue(m_yIterator, time);
    const float z = m_zWaveForm.getValue(m_zIterator, time);
    point.set(x, y, z);
}
