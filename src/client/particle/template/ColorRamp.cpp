// ColorRamp.cpp -- see ColorRamp.h.
#include "ColorRamp.h"
#include "CatmullRomSpline.h"
#include "Fatal.h"
#include "Iff.h"
#include "ParticleIff.h"
#include "Random.h"
#include "X87Precision.h"

#include <cstdlib>
#include <iterator>

namespace
{
    const Tag TAG_CLRR = TAG_STR("CLRR");

    // fild + fmul 2^-31 + fstp dword: one rounding to float
    inline float randomUnit() { return static_cast<float>(static_cast<double>(Random::random()) * 4.656612873077393e-10); }
}

void ColorRampControlPointIter::reset(ColorRamp::ControlPointList::const_iterator iter)
{
    m_iter = iter;
    m_randomSamplePercent = randomUnit();
}

ColorRamp::ColorRamp()
    : m_controlPointList(), m_interpolationType(IT_linear), m_sampleType(ST_all)
{
}

// the debug name member of the original is not copied either
ColorRamp::ColorRamp(const ColorRamp &rhs)
    : m_controlPointList(rhs.m_controlPointList), m_interpolationType(rhs.m_interpolationType), m_sampleType(rhs.m_sampleType)
{
}

ColorRamp &ColorRamp::operator=(const ColorRamp &rhs)
{
    if (this != &rhs)
    {
        m_controlPointList = rhs.m_controlPointList;
        m_interpolationType = rhs.m_interpolationType;
        m_sampleType = rhs.m_sampleType;
    }
    return *this;
}

// sorted insert by percent; equal percents go behind the existing points
ColorRamp::ControlPointList::iterator ColorRamp::insert(const ColorRampControlPoint &controlPoint)
{
    for (ControlPointList::iterator current = m_controlPointList.begin(); current != m_controlPointList.end(); ++current)
    {
        if (controlPoint.getPercent() < current->getPercent())
            return m_controlPointList.insert(current, controlPoint);
    }
    return m_controlPointList.insert(m_controlPointList.end(), controlPoint);
}

void ColorRamp::remove(ControlPointList::iterator &iter)
{
    iter = m_controlPointList.erase(iter);
}

void ColorRamp::setControlPoint(ControlPointList::const_iterator iter, const ColorRampControlPoint &controlPoint)
{
    ControlPointList::iterator current = m_controlPointList.begin();
    for (; current != m_controlPointList.end(); ++current)
        if (current == iter)
            break;
    if (current == m_controlPointList.end())
        return;

    float percent = controlPoint.getPercent();
    ControlPointList::iterator temp = current;
    if (current == m_controlPointList.begin())
    {
        percent = 0.0f;   // start control point
    }
    else if (++temp == m_controlPointList.end())
    {
        percent = 1.0f;   // end control point
    }
    else
    {
        // interior control point: clamp the percent and push the neighbours along
        ControlPointList::iterator previous = current;
        ControlPointList::iterator next = current;
        --previous;
        ++next;
        if (percent < 0.0f)
            percent = 0.0f;
        else if (percent > 1.0f)
            percent = 1.0f;

        if (percent < previous->getPercent())
        {
            while (previous != m_controlPointList.begin() && previous->getPercent() > percent)
            {
                *previous = ColorRampControlPoint(percent, previous->getRed(), previous->getGreen(), previous->getBlue());
                --previous;
            }
        }
        else if (percent > next->getPercent())
        {
            while (next != m_controlPointList.end() && next->getPercent() < percent)
            {
                *next = ColorRampControlPoint(percent, next->getRed(), next->getGreen(), next->getBlue());
                ++next;
            }
        }
    }
    *current = ColorRampControlPoint(percent, controlPoint.getRed(), controlPoint.getGreen(), controlPoint.getBlue());
}

void ColorRamp::clear()
{
    m_controlPointList.clear();
}

void ColorRamp::getColorAtPercent(float percent, float &red, float &green, float &blue) const
{
    red = 0.0f;
    green = 0.0f;
    blue = 0.0f;

    if (m_interpolationType == IT_linear)
    {
        ControlPointList::const_iterator previous = m_controlPointList.begin();
        if (previous == m_controlPointList.end())
            return;
        ControlPointList::const_iterator current = previous;
        ++current;
        for (; current != m_controlPointList.end(); previous = current, ++current)
        {
            const float previousPercent = previous->getPercent();
            const float currentPercent = current->getPercent();
            if (!(percent >= previousPercent && percent <= currentPercent))
                continue;

            // The x87 chain keeps the percent difference, t and the red / green differences in registers and stores only the blue
            // difference to a float temporary; every fsub / fdiv / fmul / fadd is rounded to the precision control of the process (X87Precision.h: 24 bits in
            // the retail client, where an unrounded double model is off by one ulp and PackedArgb's truncation turns that into a colour step of one).
            const X87::Rounder r;
            const double difference = r(static_cast<double>(currentPercent) - static_cast<double>(previousPercent));
            const double relative = (difference > 0.0 || difference != difference) ? r(r(static_cast<double>(percent) - static_cast<double>(previousPercent)) / difference) : 0.0;
            const double differenceRed = r(static_cast<double>(current->getRed()) - static_cast<double>(previous->getRed()));
            const double differenceGreen = r(static_cast<double>(current->getGreen()) - static_cast<double>(previous->getGreen()));
            const float differenceBlue = static_cast<float>(static_cast<double>(current->getBlue()) - static_cast<double>(previous->getBlue()));
            red = static_cast<float>(r(r(differenceRed * relative) + static_cast<double>(previous->getRed())));
            green = static_cast<float>(r(r(differenceGreen * relative) + static_cast<double>(previous->getGreen())));
            blue = static_cast<float>(r(r(static_cast<double>(differenceBlue) * relative) + static_cast<double>(previous->getBlue())));
            return;
        }
    }
    else if (m_interpolationType == IT_spline)
    {
        ControlPointList::const_iterator c1 = m_controlPointList.begin();
        ControlPointList::const_iterator c2 = m_controlPointList.begin();
        ControlPointList::const_iterator c3 = m_controlPointList.begin();
        ControlPointList::const_iterator c4 = m_controlPointList.begin();
        if (c1 == m_controlPointList.end())
            return;

        if (m_controlPointList.size() == 2)
        {
            ++c3;
            ++c4;
        }
        else
        {
            int index = 0;
            while (c3 != m_controlPointList.end())
            {
                ++c3;
                c4 = c3;
                if (c4 != m_controlPointList.end())
                    ++c4;
                if (c4 == m_controlPointList.end())
                    c4 = c3;
                // (c3 == end here only for a one element list, which the original dereferences anyway)
                if (c3 == m_controlPointList.end())
                    break;
                if (c2->getPercent() <= percent && c3->getPercent() >= percent)
                    break;
                ++c2;
                if (index > 0)
                    ++c1;
                ++index;
            }
        }
        if (c3 == m_controlPointList.end())
            return;

        // fsubp / fsubr / fdiv, each rounded to the process precision control (X87Precision.h), t stored as a float
        const X87::Rounder r;
        const double difference = r(static_cast<double>(c3->getPercent()) - static_cast<double>(c2->getPercent()));
        const float t = (difference > 0.0) ? static_cast<float>(r(r(static_cast<double>(percent) - static_cast<double>(c2->getPercent())) / difference)) : 0.0f;

        const float c1x = c1->getPercent();
        const float c2x = c2->getPercent();
        const float c3x = c3->getPercent();
        const float c4x = c4->getPercent();
        float resultX, resultY;

        CatmullRomSpline::getCatmullRomSplinePoint(c1x, c1->getRed(), c2x, c2->getRed(), c3x, c3->getRed(), c4x, c4->getRed(), t, resultX, resultY);
        red = (resultY < 0.0f) ? 0.0f : ((resultY <= 1.0f) ? resultY : ((resultY > 1.0f) ? 1.0f : resultY));
        CatmullRomSpline::getCatmullRomSplinePoint(c1x, c1->getGreen(), c2x, c2->getGreen(), c3x, c3->getGreen(), c4x, c4->getGreen(), t, resultX, resultY);
        green = (resultY < 0.0f) ? 0.0f : ((resultY <= 1.0f) ? resultY : ((resultY > 1.0f) ? 1.0f : resultY));
        CatmullRomSpline::getCatmullRomSplinePoint(c1x, c1->getBlue(), c2x, c2->getBlue(), c3x, c3->getBlue(), c4x, c4->getBlue(), t, resultX, resultY);
        blue = (resultY < 0.0f) ? 0.0f : ((resultY <= 1.0f) ? resultY : ((resultY > 1.0f) ? 1.0f : resultY));
    }
    // any other interpolation type leaves the color black (the original falls through its two compares)
}

// The three color channels of a point are drawn with Random::random in the order green, red, blue (the compiler of the original
// evaluated the constructor arguments in that order); the middle points sit at (i + 1) * (1 / (count + 1)) with the reciprocal rounded to float.
void ColorRamp::randomize()
{
    clear();

    float g = randomUnit();
    float r = randomUnit();
    float b = randomUnit();
    insert(ColorRampControlPoint(0.0f, r, g, b));

    const int controlPoints = (std::rand() % 7) + 1;
    const float delta = static_cast<float>(1.0 / static_cast<double>(controlPoints + 1));
    for (int i = 0; i < controlPoints; ++i)
    {
        g = randomUnit();
        r = randomUnit();
        b = randomUnit();
        const float percent = static_cast<float>((static_cast<double>(i) + 1.0) * static_cast<double>(delta));
        insert(ColorRampControlPoint(percent, r, g, b));
    }

    g = randomUnit();
    r = randomUnit();
    b = randomUnit();
    insert(ColorRampControlPoint(1.0f, r, g, b));
}

void ColorRamp::load(Iff &iff)
{
    ParticleIff::requireForm(iff, TAG_CLRR, "ColorRamp::load");
    const Tag version = iff.getCurrentName();
    if (version == ParticleIff::tag0000())
        load_0000(iff);
    else if (version == ParticleIff::tag0001())
        load_0001(iff);
    else
        Fatal("ColorRamp::load() - Unsupported data version: %s", ParticleIff::tagName(version).c_str());
    ParticleIff::exitForm(iff);
}

void ColorRamp::load_0000(Iff &iff)
{
    m_controlPointList.clear();
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ColorRamp::load_0000");
    m_interpolationType = static_cast<InterpolationType>(iff.read_uint32());
    const int controlPointCount = static_cast<int>(iff.read_uint32());
    for (int i = 0; i < controlPointCount; ++i)
    {
        const float percent = iff.read_float();
        const float red = iff.read_float();
        const float green = iff.read_float();
        const float blue = iff.read_float();
        insert(ColorRampControlPoint(percent, red, green, blue));
    }
    ParticleIff::exitChunk(iff);
}

void ColorRamp::load_0001(Iff &iff)
{
    m_controlPointList.clear();
    ParticleIff::requireChunk(iff, ParticleIff::tag0001(), "ColorRamp::load_0001");
    m_interpolationType = static_cast<InterpolationType>(iff.read_uint32());
    m_sampleType = static_cast<SampleType>(iff.read_uint32());
    const int controlPointCount = static_cast<int>(iff.read_uint32());
    for (int i = 0; i < controlPointCount; ++i)
    {
        const float percent = iff.read_float();
        const float red = iff.read_float();
        const float green = iff.read_float();
        const float blue = iff.read_float();
        insert(ColorRampControlPoint(percent, red, green, blue));
    }
    ParticleIff::exitChunk(iff);
}

void ColorRamp::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_CLRR);
    writer.insertChunk(ParticleIff::tag0001());
    writer.insertChunkData(static_cast<uint32_t>(m_interpolationType));
    writer.insertChunkData(static_cast<uint32_t>(m_sampleType));
    writer.insertChunkData(static_cast<uint32_t>(m_controlPointList.size()));
    for (ControlPointList::const_iterator current = m_controlPointList.begin(); current != m_controlPointList.end(); ++current)
    {
        writer.insertChunkData(current->getPercent());
        writer.insertChunkData(current->getRed());
        writer.insertChunkData(current->getGreen());
        writer.insertChunkData(current->getBlue());
    }
    writer.exitChunk();
    writer.exitForm();
}
