// ColorRamp.h -- clientParticle ColorRamp: a list of (percent, r, g, b) control points sampled linearly or with a Catmull-Rom spline.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_COLORRAMP_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_COLORRAMP_H

#include <list>
#include <vector>
#include <cstdint>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
namespace ParticleIff { class Writer; }

class ColorRamp;

class ColorRampControlPoint
{
    friend class ColorRamp;
public:
    ColorRampControlPoint() : m_percent(0.0f), m_red(1.0f), m_green(1.0f), m_blue(1.0f) {}
    ColorRampControlPoint(float percent, float red, float green, float blue) : m_percent(percent), m_red(red), m_green(green), m_blue(blue) {}
    float getPercent() const { return m_percent; }
    float getRed() const { return m_red; }
    float getGreen() const { return m_green; }
    float getBlue() const { return m_blue; }
private:
    float m_percent, m_red, m_green, m_blue;
};

SWG_ORIGINAL_LAYOUT(sizeof(ColorRampControlPoint) == 16, "list node payload is four floats (node = next, prev, point = 0x18 bytes)");

class ColorRamp
{
public:
    typedef std::list<ColorRampControlPoint> ControlPointList;
    enum InterpolationType { IT_linear, IT_spline };
    enum SampleType { ST_all, ST_single };

    ColorRamp();
    ColorRamp(const ColorRamp &rhs);
    ~ColorRamp() {}
    ColorRamp &operator=(const ColorRamp &rhs);

    ControlPointList::iterator insert(const ColorRampControlPoint &controlPoint);
    void remove(ControlPointList::iterator &iter);
    void setControlPoint(ControlPointList::const_iterator iter, const ColorRampControlPoint &controlPoint);
    void clear();
    // Linear / Catmull-Rom sample.  The x87 expressions of the original are evaluated in double (53-bit precision control).
    void getColorAtPercent(float percent, float &red, float &green, float &blue) const;
    void randomize();
    void load(Iff &iff);
    void write(ParticleIff::Writer &writer) const;

    ControlPointList::iterator       getIteratorBegin() { return m_controlPointList.begin(); }
    ControlPointList::iterator       getIteratorEnd() { return m_controlPointList.end(); }
    ControlPointList::const_iterator getIteratorBegin() const { return m_controlPointList.begin(); }
    ControlPointList::const_iterator getIteratorEnd() const { return m_controlPointList.end(); }
    int getControlPointCount() const { return static_cast<int>(m_controlPointList.size()); }
    SampleType getSampleType() const { return m_sampleType; }
    InterpolationType getInterpolationType() const { return m_interpolationType; }
    void setInterpolationType(InterpolationType t) { m_interpolationType = t; }
    void setSampleType(SampleType t) { m_sampleType = t; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    ControlPointList  m_controlPointList;    // +0
    InterpolationType m_interpolationType;   // +4
    SampleType        m_sampleType;          // +8
};

// the per-particle sampling cursor (percent in [0,1] picked once when the ramp is sampled as ST_single)
class ColorRampControlPointIter
{
public:
    ColorRampControlPointIter() : m_iter(), m_randomSamplePercent(-1.0f) {}
    void reset(ColorRamp::ControlPointList::const_iterator iter);
    ColorRamp::ControlPointList::const_iterator m_iter;   // +0
    float m_randomSamplePercent;                           // +4
};

#endif
