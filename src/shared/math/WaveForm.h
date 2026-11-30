// WaveForm.h -- animated scalar curve defined by control points (linear or Catmull-Rom), with optional random
// spread per point; used by particle systems and effect parameters.  Also WaveForm3D (three curves for a Vector).
#ifndef SWG_SHARED_MATH_WAVEFORM_H
#define SWG_SHARED_MATH_WAVEFORM_H

#include "Vector.h"
#include <list>
#include <vector>
#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
class WaveForm;

class WaveFormControlPoint
{
    friend class WaveForm;
public:
    WaveFormControlPoint() : m_percent(0), m_value(0), m_randomMax(0), m_randomMin(0) {}
    WaveFormControlPoint(float percent, float value, float randomMax = 0.0f, float randomMin = 0.0f);

    void  setValue(float v) { m_value = v; }
    void  setRandomMin(float v) { m_randomMin = v; }
    void  setRandomMax(float v) { m_randomMax = v; }
    float getPercent() const { return m_percent; }
    float getValue() const { return m_value; }
    float getRandomMin() const { return m_randomMin; }
    float getRandomMax() const { return m_randomMax; }

private:
    float m_percent, m_value, m_randomMax, m_randomMin;
};

SWG_PORTABLE_LAYOUT(sizeof(WaveFormControlPoint) == 16, "control point is four floats");

class WaveFormControlPointIter
{
public:
    typedef std::list<WaveFormControlPoint> ControlPointList;
    WaveFormControlPointIter() : m_iter(), m_initialPercent(0.0f) {}
    // m_iter = iter; m_initialPercent = random in [0,1)
    void reset(const ControlPointList::const_iterator &iter);
    ControlPointList::const_iterator m_iter;
    float m_initialPercent;
};

class WaveForm
{
public:
    typedef std::list<WaveFormControlPoint> ControlPointList;
    enum InterpolationType { IT_linear, IT_spline };
    enum SampleType { ST_initial, ST_continuous };

    WaveForm();
    WaveForm(const WaveForm &rhs);
    ~WaveForm() {}
    WaveForm &operator=(const WaveForm &rhs);

    // Advances `iter` to the segment containing `percent` (0..1, non-decreasing between calls).
    float getValue(WaveFormControlPointIter &iter, float percent) const;
    void  setValueMax(float max) { m_valueMax = max; }
    void  setValueMin(float min) { m_valueMin = min; }
    float getValueMax() const { return m_valueMax; }
    float getValueMin() const { return m_valueMin; }
    void  copyControlPoints(const WaveForm &waveForm);
    void  calculateMinMax(float &max, float &min);
    void  insert(const WaveFormControlPoint &controlPoint);
    void  remove(ControlPointList::iterator &iter);
    void  setControlPoint(const ControlPointList::const_iterator &iter, const WaveFormControlPoint &controlPoint);
    void  scaleAll(float percent);
    void  setInterpolationType(InterpolationType t) { m_interpolationType = t; }
    void  setSampleType(SampleType t) { m_sampleType = t; }
    void  clear();
    void  randomize(float maxValue = 1.0f, float minValue = 0.0f);
    // read a FORM WVFM from the stream.  Fatal ("Unsupported data version: %s") on an unknown version.
    void  load(Iff &iff);
    // serialise as FORM WVFM / chunk 0002 into a complete IFF image
    void  write(std::vector<uint8_t> &out) const;
    ControlPointList::iterator       getIteratorBegin() { return m_controlPointList.begin(); }
    ControlPointList::iterator       getIteratorEnd() { return m_controlPointList.end(); }
    ControlPointList::const_iterator getIteratorBegin() const { return m_controlPointList.begin(); }
    ControlPointList::const_iterator getIteratorEnd() const { return m_controlPointList.end(); }
    int   getControlPointCount() const { return static_cast<int>(m_controlPointList.size()); }
    InterpolationType getInterpolationType() const { return m_interpolationType; }
    SampleType        getSampleType() const { return m_sampleType; }
    void  clampAll(float min, float max);
    bool  isConstantValue(float val);
    bool  isSingleValue() const { return m_singleValue; }

private:
    void clampValue(WaveFormControlPoint &cp) const;
    void clampPercent(const ControlPointList::iterator &iter);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);

    ControlPointList  m_controlPointList;
    InterpolationType m_interpolationType;
    SampleType        m_sampleType;
    float             m_valueMax;
    float             m_valueMin;
    bool              m_singleValue;
};

// Three curves evaluated together (x,y,z); ctor, dtor.
class WaveForm3D
{
public:
    WaveForm3D();
    ~WaveForm3D() {}
    void insert(float time, const Vector &controlPoint);
    // The per-axis iterators are re-seated (with fresh random initial percents) when the curves changed
    // since the last call or `randomOrder` is true.
    void getValue(float time, Vector &point, bool randomOrder = false);

private:
    WaveForm m_xWaveForm, m_yWaveForm, m_zWaveForm;
    WaveFormControlPointIter m_xIterator, m_yIterator, m_zIterator;
    bool m_isDirty;
};

#endif
